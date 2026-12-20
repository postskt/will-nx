#pragma once
#include "vm.hpp"
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_mixer.h>
#include <list>
#include <cstdarg>
void trace(const char* fmt,...){
 va_list a;va_start(a,fmt);if(auto f=fopen(ROOT "native.log","a")){
 vfprintf(f,fmt,a);fputc('\n',f);fclose(f);}va_end(a);
}
TTF_Font *font,*tiny;
static Word canvas[600][800],clean[600][800];
static list<pair<string,Picture>> cache;
Picture& pic(string name,int i=0){
 string k=upper(name)+":"+to_string(i);
 for(auto it=cache.begin();it!=cache.end();it++)if(it->first==k){
  cache.splice(cache.begin(),cache,it);return cache.front().second;}
 cache.emplace_front(k,picture(name,i));if(cache.size()>42)cache.pop_back();
 return cache.front().second;
}
void blend(int x,int y,Word c){
 if(unsigned(x)>=800||unsigned(y)>=600)return;
 Word a=c>>24;if(!a)return;
 auto &d=canvas[y][x];if(a==255){d=c;return;}
 Word v=0xff000000;
 for(int i=0;i<24;i+=8)v|=((((c>>i)&255)*a+((d>>i)&255)*(255-a)+127)/255)<<i;
 d=v;
}
void draw(string k,int index=0,int x=0,int y=0){
 if(k.empty())return;
 auto &p=pic(k,index);x+=p.x;y+=p.y;
 for(int j=max(0,-y);j<min(p.h,600-y);j++)
 for(int i=max(0,-x);i<min(p.w,800-x);i++)blend(x+i,y+j,p.rgba[j*p.w+i]);
}
void label(int x,int y,const string& text,int width=698,Word color=0xffffff,bool edge=false,bool small=false){
 static const uint16_t cp[]={
 #include "cp950.inc"
 };
 int left=x;
 for(size_t i=0;i<text.size();i++){
  unsigned c=(Byte)text[i];
  if(c=='\\'&&i+1<text.size()&&text[i+1]=='n'){x=left;y+=33;i++;continue;}
  if(c>=128&&i+1<text.size())c=cp[(c-128)*256+(Byte)text[++i]];
  int adv=(c<128?1:2)*(small?7:12);if(x+adv>left+width){x=left;y+=33;}
  SDL_Surface *g=TTF_RenderGlyph_Blended(small?tiny:font,c,{255,255,255,255});
  if(g){
   for(int pass=small?0:edge?8:1;pass>=0;pass--)for(int j=0;j<g->h;j++){
    auto row=(Word*)((Byte*)g->pixels+j*g->pitch);
    for(int q=0;q<g->w;q++)if(row[q]>>24){
     static int dx[]={0,1,-1,0,0,-1,1,-1,1},dy[]={0,1,0,-1,1,-1,-1,1,0};
     blend(x+q+dx[pass],y+j+dy[pass],(row[q]&0xff000000u)|(pass?(edge?0x4541ce:0x120c11):color));}}
   SDL_FreeSurface(g);
  }
  x+=adv;
 }
}
void dialog(const string &name,const string &text,int offset=0){
 if(!name.empty()){draw("WINBASE0",28,0,414+offset);label(232-int(name.size())*6,429+offset,name,340,0xeefaff,true);}
 label(94,479+offset,text,624,0xeefaff,true);
}
void scene(const VM &m,int sel,bool hide,int bytes=-1,int focus=-1){
 memset(canvas,0,sizeof(canvas));
 draw(m.bg.key,0,m.bg.x,m.bg.y);
 for(auto &l:m.sprites)draw(l.key,0,l.x,l.y);
 draw(m.insert.key,0,m.insert.x,m.insert.y);
 memcpy(clean,canvas,sizeof clean);if(hide)return;
 if(!m.choices.empty()){
  int y=300-int(m.choices.size())*32;
  for(int i=0;i<int(m.choices.size());i++,y+=64){
   draw(i==sel?"SELWND1":"SELWND0",0,14,y);
   label(400-m.choices[i].label.size()*11/2,y+14,m.choices[i].label);
  }
  return;
 }
 draw("WINBASE0",0,0,414);
 for(int i=9;i<=16;i++)draw("WINBASE0",i,0,414);
 if(focus>=0)draw("WINBASE0",17+focus,0,414);
 dialog(m.actor,m.line.substr(0,bytes));
}
#include <atomic>
static atomic<unsigned> mixed{0};
static void postmix(void*,Uint8* data,int len){
 auto p=(int16_t*)data;for(int j=0;j<len/2;j++)if(p[j]>48||p[j]<-48){mixed.fetch_add(1,memory_order_relaxed);break;}
}
struct Audio {
 bool on=false;string track;Bytes stream;
 Mix_Music *music=nullptr;
 Mix_Chunk* chunks[10]={};
 array<string,8> se{};
 void init(){
  on=SDL_Init(SDL_INIT_AUDIO)==0&&Mix_OpenAudio(48000,AUDIO_S16SYS,2,2048)==0;
  if(on){Mix_SetPostMix(postmix,nullptr);Mix_AllocateChannels(10);Mix_VolumeMusic(44);Mix_Volume(-1,70);Mix_Volume(8,108);}
  trace("audio=%d %s",on,SDL_GetError());
 }
 void bgm(string key){
  if(!on||(key==track&&(!music||!key.empty())))return;
  Mix_HaltMusic();if(music)Mix_FreeMusic(music);music=nullptr;track.clear();stream.clear();
  if(key.empty())return;
  stream=readAsset(key+".OGG");music=Mix_LoadMUS_RW(SDL_RWFromConstMem(stream.data(),stream.size()),1);
  if(music&&Mix_PlayMusic(music,-1)==0){track=key;trace("BGM %s playing=%d",key.c_str(),Mix_PlayingMusic());}
  else trace("BGM failed %s",Mix_GetError());
 }
 // Only decode the next spoken line. Ownership transfers after the thread joins.
 SDL_Thread *reader=nullptr;
 atomic<bool> ready{false};
 string ahead;
 Mix_Chunk *prepared=nullptr;
 void joinVoice(){
  if(reader){SDL_WaitThread(reader,nullptr);reader=nullptr;}
 }
 void discardVoice(){
  joinVoice();
  if(prepared)Mix_FreeChunk(prepared);
  prepared=nullptr;ahead.clear();
 }
 void anticipate(string key){
  if(!on||key.empty())return;
  if(key.find('.')==string::npos)key+=".OGG";
  if(key==ahead||!db.count(key)||(reader&&!ready.load()))return;
  discardVoice();ahead=key;ready=false;
  reader=SDL_CreateThread([](void* ctx)->int{
   auto &self=*static_cast<Audio*>(ctx);
   try{
    auto b=readAsset(self.ahead);
    self.prepared=Mix_LoadWAV_RW(SDL_RWFromConstMem(b.data(),b.size()),1);
   }catch(...){self.prepared=nullptr;}
   self.ready=true;return 0;
  },"voice",this);
  if(!reader)ahead.clear();
 }
 void effect(int ch,string key,bool loop=false){
  if(!on)return;
  Mix_HaltChannel(ch);if(chunks[ch])Mix_FreeChunk(chunks[ch]);chunks[ch]=nullptr;
  if(key.empty())return;
  if(key.find('.')==string::npos)key+=".OGG";
  if(!db.count(key)){trace("missing audio %s",key.c_str());return;}
  Mix_Chunk *c=nullptr;
  if(ch==8&&key==ahead){
   bool hit=ready.load();joinVoice();c=prepared;prepared=nullptr;ahead.clear();
   trace("prefetched %s ready=%d valid=%d",key.c_str(),hit,c!=nullptr);
  }
  if(ch<8&&key.rfind("HSE_",0)==0&&key.find_first_not_of("HSE_0123456789.OG")==string::npos&&db.at(key).len>=90000){
   auto file=MEDIA "pcm/"+key+"."+to_string(db.at(key).len)+".wav";
   c=Mix_LoadWAV(file.c_str());if(c)trace("pcm hit %s",key.c_str());}
  if(!c){auto b=readAsset(key);c=Mix_LoadWAV_RW(SDL_RWFromConstMem(b.data(),b.size()),1);}
  chunks[ch]=c;
  if(c&&Mix_PlayChannel(ch,c,loop?-1:0)>=0)trace("sound %s ch=%d bytes=%u playing=%d",key.c_str(),ch,c->alen,Mix_Playing(ch));
  else trace("sound failed %s %s",key.c_str(),Mix_GetError());
 }
 void sync(const VM &m){
  trace("non-silent buffers before input=%u",mixed.exchange(0));bgm(m.music);effect(8,m.voice);
  for(int i=0;i<8;i++)if(se[i]!=m.se[i]){
   se[i]=m.se[i];effect(i,se[i],m.loop[i]);
  }
 }
 void close(){discardVoice();if(on){bgm("");for(int i=0;i<10;i++)effect(i,"");Mix_CloseAudio();}SDL_Quit();}
} audio;


