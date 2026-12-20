#pragma once
#include "gallery.hpp"
#include "movie.hpp"
#include <deque>
struct Record{string speaker,text,voice;};
static deque<Record> logbook;
static void bar(int,int,int,int,Word);
static int song=0,eventId=0,activeTrack=-1;
static bool replay=false;
static array<int,40> eventFlags{};
static void syncEvents(){
 bool changed=false;
 for(int i=0;i<20;i++)if(vm.flags[3030+i]&&!eventFlags[i]){
  eventFlags[i]=1;eventFlags[i+20]=vm.flags[3060+i];changed=true;}
 if(changed)if(FILE*f=fopen(SAVE_FILE("/events.bin"),"wb")){fwrite(eventFlags.data(),sizeof eventFlags,1,f);fclose(f);}
}
static void extras(){
 if(mode==7){
  draw("MUSIC_GP");
  for(int i=0;i<27;i++)draw("MUSIC_GP",i+(i==song?1:i==activeTrack?55:28));
 }else if(mode==8){
  draw("EV_P1G");
  for(int i=0;i<20;i++){
   int x=39+(i%5)*148+(i%5?1:0)+(i%5==4),y=51+(i/5)*118;
   if(!eventFlags[i])bar(x,y,128,94,0xffe6eaef);
   else draw("EV_P1G",1+i);
   if(i==eventId){bar(x,y,128,3,0xff3037bd);bar(x,y+91,128,3,0xff3037bd);}
  }
 }else draw("SHORTCUT");
}
static int logIndex=0,tool=-1,runMode=0,reveal=0,configRow=0;
static uint64_t deadline=0,typedAt=0;
static bool animate=false,allowFilm=false,fresh=false,autoTick=false;
static set<Word> readLines;
static const array<int,15> defaults={0,0,1,1,5,0,0,0,0,0,0,6,10,10,10};
static auto opt=defaults;
static int maxVal(int i){return i==2?3:i==4?8:i>10?10:1;}
static void apply(){
 wide=opt[0];appletSetFocusHandlingMode(opt[10]?AppletFocusHandlingMode_SuspendHomeSleep:AppletFocusHandlingMode_NoSuspend);if(!audio.on)return;
 Mix_VolumeMusic(opt[5]?0:opt[11]*12);
 for(int i=0;i<10;i++)if(i!=8)Mix_Volume(i,opt[6]?0:opt[12]*12);
 static set<string> maleIDs={"DAN","TUH","F07","F02","F09","T01","T02","E02","E07","E15"};
 bool male=maleIDs.count(vm.voice.substr(0,vm.voice.find('_')));
 Mix_Volume(8,opt[male?7:8]?0:opt[male?13:14]*12);
}
static void options(bool write){
 if(FILE*f=fopen(SAVE_FILE("/settings-v1.bin"),write?"wb":"rb")){
  if(write)fwrite(opt.data(),sizeof opt,1,f);
  else if(fread(opt.data(),sizeof opt,1,f)!=1)opt=defaults;
  fclose(f);
 }
 for(int i=0;i<15;i++)opt[i]=clamp(opt[i],0,maxVal(i));apply();
 trace("settings write=%d wide=%d effects=%d speed=%d bgm=%d",write,wide,!opt[1],opt[2],opt[11]);
}
static void bar(int x,int y,int w,int h,Word c){
 for(int j=0;j<h;j++)for(int i=0;i<w;i++)blend(x+i,y+j,c);
}
static void config(){
 draw("CFGBG");draw("CFGBG",1);draw("CFGBG",2);
 for(int i:{9,11,13,15,17})if(i!=13||inStory)draw("CFGBG",i);
 int rows[]={43,76,128,161,201,303,333,363,393,451,484,303,333,363,393};
 for(int i=0;i<15;i++){
  int y=rows[i],value=opt[i];
  if(i==4||i>=11){
   int x=i==4?265:376;y=i==4?192:y-2;
   int k=i==configRow?7:5;auto &base=pic("CFGBG",k);auto &fill=pic("CFGBG",k+1);
   for(int j=y;j<y+28;j++)for(int a=x;a<x+384;a++){
    auto &p=a<x+10+360*value/maxVal(i)?fill:base;
    blend(a,j,p.rgba.at((j-p.y)*p.w+a-p.x));}
  }else{
   int x=i<4?267:i<9?169:378,step=i==2?98:i>=5&&i<=8?96:127;
   int width=i==2?86:step==96?90:119;
   int left=x+step*value;auto &p=pic("CFGBG",4);
   for(int j=y;j<y+24;j++)for(int a=left;a<left+width;a++)
    if(a>=p.x&&j>=p.y&&a<p.x+p.w&&j<p.y+p.h)blend(a,j,p.rgba[(j-p.y)*p.w+a-p.x]);
   if(i==configRow)bar(left,y+24,width,3,0xff28349a);
  }
 }
}
static void gallery(){
 if(album.variant>=0){
  auto art=album.opened(album.cell).at(album.variant);draw(art.base);
  draw(art.overlay,0,art.x,art.y);return;
 }
 string key="CG_P"+to_string(album.page+1)+"G";
 draw(key);
 for(int i=0;i<album.count();i++){
  int x=39+(i%5)*148+(i%5?1:0)+(i%5==4),y=51+(i/5)*118;
  if(album.opened(i).empty())bar(x,y,128,94,0xffe6eaef);
  else draw(key,(i==album.cell?21:1)+i);
  if(i==album.cell){
   bar(x-2,y-2,132,3,0xff3146ac);bar(x-2,y+94,132,3,0xff3146ac);
   bar(x-2,y,3,94,0xff3146ac);bar(x+127,y,3,94,0xff3146ac);
  }
 }
 draw(key,43+album.page);
}
static void history(){
 draw("BLOG");
 for(int j=logIndex;j>=0&&j>logIndex-3;j--){
  auto &e=logbook[j];dialog(e.speaker,e.text,-165*(logIndex-j));
 }
 for(int i=1;i<=4;i++)draw("BLOG",i);
}
static void recordPage(){
 if(mode!=1||vm.line.empty())return;
 Word h=2166136261u;for(auto c:vm.module+":"+to_string(vm.at))h=(h^Byte(c))*16777619;
 fresh=readLines.insert(h).second;
 if(fresh)if(auto f=fopen(SAVE_FILE("/read-v1.bin"),"ab")){fwrite(&h,4,1,f);fclose(f);}
 if(runMode==2&&fresh&&opt[3])runMode=0;
 if(logbook.empty()||logbook.back().text!=vm.line){
  logbook.push_back({vm.actor,vm.line,vm.voice});if(logbook.size()>160)logbook.pop_front();
 }
}
static bool skipping=false;
static list<pair<string,Picture>> masks;
static const Picture& getMask(const string &key){
 static const Picture empty{};
 if(key.empty()||!db.count(key+".MSK"))return empty;
 for(auto it=masks.begin();it!=masks.end();++it)if(it->first==key){
  masks.splice(masks.begin(),masks,it);return masks.front().second;
 }
 masks.emplace_front(key,frame(key+".MSK",0,true));if(masks.size()>6)masks.pop_back();
 return masks.front().second;
}
// Warm one resource per idle tick. Never execute speculative audio or save operations.
static deque<pair<string,bool>> pending;
static bool lookAhead=false;
static void warm(){
 if(lookAhead){
  lookAhead=false;
  try{
   VM next=vm;next.next();audio.anticipate(next.voice);
   for(auto &e:next.cues)if(e.op==0x4a||e.op==0x4b){
    if(!e.key.empty())pending.emplace_back(e.key,true);
    auto add=[](const Layer &l){if(!l.key.empty())pending.emplace_back(l.key,false);};
    add(e.bg);for(auto &l:e.sprites)add(l);add(e.insert);
    if(pending.size()>16)break;
   }
  }catch(...){pending.clear();}
 }
 if(pending.empty())return;
 auto item=pending.front();pending.pop_front();
 try{if(item.second)getMask(item.first);else pic(item.first);}catch(...){pending.clear();}
}
static void transition(const Cue &e,uint64_t &cursor){
 auto entered=nowMs();
 VM vm;vm.bg=e.bg;vm.insert=e.insert;vm.sprites=e.sprites;vm.moves=e.moves;
 vm.wipe=e.key;vm.transition=e.op==0x4a?e.arg:0;vm.duration=e.ms;
 vm.shake=e.op==0x4d?e.arg:0;vm.flash=e.op==0x30?e.arg:0;
 static Word old[600][800],target[600][800],out[600][800];
 memcpy(old,clean,sizeof old);
 scene(vm,sel,true);memcpy(target,canvas,sizeof target);
 const auto &mask=getMask(vm.wipe);
 bool use=mask.w==800&&mask.h==600;
 int ms=clamp(vm.duration?vm.duration:vm.flash||vm.shake?240:1,1,30000);
 trace("effect type=%d ms=%d mask=%s move=%d",vm.transition,ms,vm.wipe.c_str(),int(vm.moves.size()));
 vector<unsigned> checks;
 auto start=nowMs();int count=0;
 if(!cursor)cursor=entered;
 // Bound catch-up for cold resources so a short effect remains visible.
 cursor=max(cursor,start-min<uint64_t>(start,ms/4));
 auto origin=cursor;cursor+=ms;
 for(;;){
  padUpdate(controller);if(padGetButtonsDown(controller)&(HidNpadButton_A|HidNpadButton_B)){skipping=true;break;}
  auto now=nowMs();if(now+16>=cursor)break;
  int t=int(now-origin)*256/ms;
  if(!vm.moves.empty()){
   auto layers=vm.sprites;auto bg=vm.bg;
   for(auto &move:vm.moves){int i=move.key[0]-'0';auto &l=i?vm.sprites[i-1]:vm.bg;
    l.x-=(i?1:-1)*move.x*(256-t)/256;l.y-=(i?1:-1)*move.y*(256-t)/256;}
   scene(vm,sel,true);memcpy(target,canvas,sizeof target);vm.bg=bg;vm.sprites=layers;
  }
  int dx=vm.shake?((t/16)%2?1:-1)*min(9,vm.shake):0;
  for(int y=0;y<600;y++)for(int x=0;x<800;x++){
   unsigned a=use?clamp(2*t-int(mask.rgba[y*800+x]),0,256):vm.moves.empty()?t:256;
   if(!use&&vm.moves.empty()){
    int kind=vm.transition;
    if(kind==5||kind==6||kind==11||kind==12){
     int edge=kind==5?x*256/800:kind==6?(799-x)*256/800:kind==11?y*256/600:(599-y)*256/600;
     a=clamp(4*t-3*edge,0,256);
    }else if(kind==13||kind==14){int edge=((kind==13?x:y)%40)*256/40;a=clamp(4*t-3*edge,0,256);}
    else if(kind==21||kind==23||kind==34){int edge=((x/12*719+y/12*373)^((x/12)*(y/12)))&255;a=clamp(5*t-4*edge,0,256);}
    else if(kind==29||kind==30||kind==31){int edge=max(abs(x-400)*256/400,abs(y-300)*256/300);if(kind==30)edge=256-edge;a=clamp(4*t-3*edge,0,256);}
   }
   Word l=vm.flash?0xffffff:old[y][x],r=target[y][clamp(x+dx,0,799)];
   if(vm.transition==26&&!use){if(t<128){a=t*2;r=0;}else{a=(t-128)*2;l=0;}}
   Word rb=(((l&0xff00ff)*(256-a)+(r&0xff00ff)*a)>>8)&0xff00ff;
   Word g=(((l&0xff00)*(256-a)+(r&0xff00)*a)>>8)&0xff00;
   out[y][x]=rb|g;
  }
  if(frameAudit&&use&&!dx&&!vm.flash){
   checks.push_back(t);
   for(int j=0;j<32;j++){
    int pos=(j*7919+120000)%480000,y=pos/800,x=pos%800;
    checks.insert(checks.end(),{unsigned(mask.rgba[pos]),old[y][x],target[y][x],out[y][x]});
   }
  }
  display(&out[0][0]);count++;
 }

 if(vm.moves.empty()){memcpy(clean,target,sizeof clean);display(&target[0][0]);}
 else{scene(vm,sel,true);display(&canvas[0][0]);}
 trace("effect actual=%llu skipped=%d prep=%d frames=%d",(unsigned long long)(nowMs()-entered),skipping,int(start-entered),count);
 if(!checks.empty()){
  static int seq=0;
  string path=string(ROOT)+"mask72-"+to_string(++seq)+"-"+vm.wipe+".bin";
  if(auto file=fopen(path.c_str(),"wb")){fwrite(checks.data(),4,checks.size(),file);fclose(file);}
 }
}
static void timeline(){
 skipping=false;allowFilm=false;audio.effect(8,"");
 auto start=nowMs();uint64_t cursor=0;
 for(auto &e:vm.cues){
  if(skipping){audio.sync(vm);return;}
  if(e.op!=0x82&&e.op!=0x4a&&e.op!=0x4b&&e.op!=0x4d&&e.op!=0x30)cursor=0;
  switch(e.op){
   case 0x82:{
    if(opt[1])break;
    if(!cursor)cursor=nowMs();cursor+=e.ms;auto until=cursor;
    while(nowMs()<until){padUpdate(controller);
     if(padGetButtonsDown(controller)&(HidNpadButton_A|HidNpadButton_B)){skipping=true;break;}
     svcSleepThread(4000000);}
    trace("wait %d",e.ms);break;}
   case 0x21:audio.bgm(e.key);break;
   case 0x22:if(audio.on&&e.ms){Mix_FadeOutMusic(e.ms);audio.track.clear();}else audio.bgm("");break;
   case 0x23:audio.effect(8,e.key);break;
   case 0x25:audio.se[e.arg]=e.key;audio.effect(e.arg,e.key,e.ms==1);break;
   case 0x26:case 0x29:
    for(int i=0;i<8;i++)if(e.arg==255||e.arg==i){
     audio.se[i].clear();if(audio.on&&e.ms)Mix_FadeOutChannel(i,e.ms);else audio.effect(i,"");}
    break;
   case 0x61:Cinema::play(e.key);break;
   default:if(!opt[1])transition(e,cursor);
  }
 }
 if(!vm.cues.empty())trace("sequence line=%d ms=%llu buffers=%u",vm.id,(unsigned long long)(nowMs()-start),mixed.exchange(0));
}
static void films(){
 if(!allowFilm)return;
 for(auto &key:vm.clips){
  if(key=="NOTICE"){memset(canvas,0,sizeof canvas);draw("NOTICE");display(&canvas[0][0]);auto until=nowMs()+2200;
   while(nowMs()<until){padUpdate(controller);if(padGetButtonsDown(controller)&(HidNpadButton_A|HidNpadButton_B))break;svcSleepThread(10000000);}
  }else Cinema::play(key);
 }
 allowFilm=false;
}
static void toolbar(){
 if(tool>=0){auto &r=pic("WINBASE0",17+tool);bar(r.x,414+r.y-4,r.w,3,0xff6895ff);}
 if(runMode)draw("WINBASE0",21+runMode,0,414);
 if(!runMode&&tool<0&&vm.choices.empty()&&reveal>=int(vm.line.size())){
  auto &w=pic("CLKWAIT");int x=25*((nowMs()/70)%30);
  for(int j=0;j<20;j++)for(int i=0;i<24;i++){
   Word v=w.rgba[j*w.w+x+i];int a=max({v&255,(v>>8)&255,(v>>16)&255});
   if(a)blend(703+i,551+j,(Word(a)<<24)|0xfffafa);}}
}
static void timer(){
 pending.clear();lookAhead=!opt[1]&&runMode!=2&&vm.choices.empty();
 typedAt=nowMs();reveal=runMode==2||opt[2]==3?vm.line.size():0;
 deadline=typedAt+(runMode==2?100:700+(8-opt[4])*450);
}
static bool tick(){
 if(mode!=1||hidden||tool>=0||!vm.choices.empty())return false;
 if(reveal<(int)vm.line.size()){
  int delay=opt[2]==0?100:opt[2]==1?45:21;
  if(nowMs()<typedAt+delay)return false;
  int n=min(32,int(nowMs()-typedAt)/delay);typedAt+=n*delay;
  while(n--&&reveal<(int)vm.line.size()){int c=Byte(vm.line[reveal++]);if((c>=128||c==92)&&reveal<(int)vm.line.size())reveal++;}
  return true;
 }
 if(lookAhead||!pending.empty())warm();
 static uint64_t last=0;
 if(!runMode&&nowMs()-last>=70){last=nowMs();return true;}
 return false;
}
