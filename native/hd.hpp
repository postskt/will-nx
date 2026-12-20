#pragma once
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "unpack.hpp"
#include "palette.hpp"
#include "lz4.h"
namespace Cinema {
struct NativeClip {
 Word magic,w,h,num,den,count,audio,source;
};
static NativeClip spec{};
static constexpr unsigned ringFrames=262144;
static vector<int16_t> track;
static atomic<unsigned> supplied{0};
static unsigned refills=0,lowWater=ringFrames;
static uint64_t diskBytes=0;
static unsigned worstRead=0;
static bool refill(FILE *f){
 unsigned r=rdpos.load(),w=supplied.load();
 if(w>spec.audio||r>w||w-r>ringFrames)return false;
 if(w==spec.audio||w-r>ringFrames-65536)return true;
 unsigned at=w%ringFrames,take=min({ringFrames-at,ringFrames-(w-r),spec.audio-w});
 if(fread(track.data()+2*at,4,take,f)!=take)return false;
 supplied.store(w+take);refills++;diskBytes+=4ull*take;return true;
}
static string prefix;
static atomic<bool> broken{false};
static atomic<unsigned> pulls{0};
static bool sizeIs(const string& file,uint64_t bytes){
 struct stat st{};return !stat(file.c_str(),&st)&&uint64_t(st.st_size)==bytes;
}
struct Rows {uint16_t top,end;};
static vector<Rows> rows;
static vector<Word> offsets;
static vector<Word> lengths;
static bool delta=false,packed=false,indexed=false,fineMode=false;
static vector<Word> stored;
static bool loadClip(const string& key,bool compact,bool changes=false,bool compressed=false,bool palette=false,bool fine=false){
 fineMode=fine;
 indexed=palette;
 packed=compressed;
 delta=changes;

 prefix=string(ROOT)+(fineMode?"fine/":indexed?"palette/":packed?"packed/":changes?"rgb/":compact?"compact/":"rgba/")+key+".";
 auto f=fopen((prefix+"idx").c_str(),"rb");if(!f)return false;
 bool ok=fread(&spec,sizeof spec,1,f)==1;fclose(f);
 auto &s=spec;
 if(!ok||s.magic!=(fineMode?0x38444857u:indexed?0x37444857u:packed?0x36444857u:changes?0x35444857u:compact?0x33444857u:0x32444857u)||!s.w||s.w>1280||s.w%16||!s.h||s.h>720||s.h%2||
    !s.den||double(s.num)/s.den<20||double(s.num)/s.den>60||!s.count||s.count>30000||
    !s.audio||s.audio>24000000||abs(s.count*double(s.den)/s.num-s.audio/48000.)>0.16||
    !sizeIs(GAME+key,s.source)||!sizeIs(prefix+"pcm",4ull*s.audio))return false;
 rows.assign(s.count,Rows{0,uint16_t(s.h)});offsets.resize(s.count);
 if(changes){
  if(s.w!=800||s.h!=600||!sizeIs(prefix+"idx",sizeof spec+(packed?8:4)*s.count))return false;
  lengths.resize(s.count);
  f=fopen((prefix+"idx").c_str(),"rb");if(!f)return false;
  stored.resize(s.count);
  ok=!fseek(f,sizeof spec,SEEK_SET);
  for(unsigned i=0;ok&&i<s.count;i++){
   if(packed)ok=fread(&stored[i],4,1,f)==1;
   ok=ok&&fread(&lengths[i],4,1,f)==1;
   if(!packed)stored[i]=4*lengths[i];
  }
  fclose(f);if(!ok)return false;
 }else if(compact){
  f=fopen((prefix+"idx").c_str(),"rb");if(!f)return false;
  ok=!fseek(f,sizeof spec,SEEK_SET)&&fread(rows.data(),sizeof(Rows),s.count,f)==s.count;
  fclose(f);if(!ok)return false;
 }
 uint64_t pos=0;
 for(Word n=0;n<s.count;n++){
  if(n%512==0)pos=0;
  if(rows[n].top>rows[n].end||rows[n].end>s.h)return false;
  offsets[n]=pos;
  if(changes){
   if(lengths[n]>390000||(!indexed&&!(n%512)&&!lengths[n])||(indexed&&stored[n]!=4*lengths[n]))return false;
   if(stored[n]>4*lengths[n]||(!stored[n]&&lengths[n]))return false;
   pos+=stored[n];
  }else pos+=uint64_t(s.w)*(rows[n].end-rows[n].top)*4;
  if((n%512==511||n+1==s.count)&&!sizeIs(prefix+to_string(n/512),pos))return false;
 }
 f=fopen((prefix+"pcm").c_str(),"rb");if(!f)return false;
 fclose(f);
 return ok;
}
static bool prepare(const string &key){
 if(loadClip(key,false,true,true,true,true)){trace("fine runs %s %u/%u",key.c_str(),spec.num,spec.den);return true;}
 if(loadClip(key,false,true,true,true)){trace("palette runs %s %u/%u",key.c_str(),spec.num,spec.den);return true;}
 if(loadClip(key,false,true,true)){trace("lz4 runs %s %u/%u",key.c_str(),spec.num,spec.den);return true;}
 if(loadClip(key,false,true)){trace("rgb runs %s %u/%u",key.c_str(),spec.num,spec.den);return true;}
 if(loadClip(key,true)){trace("compact %s",key.c_str());return true;}
 return loadClip(key,false);
}
static unsigned heldPulls=0;
static atomic<uint64_t> holdUntil{0};
static uint64_t lastPull=0,gapMax=0,longGaps=0;
static void directMusic(void*,Uint8* stream,int bytes){
 auto stamp=nowMs();
 if(stamp<holdUntil.load()){memset(stream,0,bytes);return;}
 if(lastPull&&rdpos.load()<spec.audio){auto gap=stamp-lastPull;gapMax=max(gapMax,gap);longGaps+=gap>85;}
 lastPull=stamp;
 unsigned r=rdpos.load(),w=supplied.load(),take=min(unsigned(bytes/4),w-r);
 // Keep the mixer from racing ahead of the next frame during a host or I/O stall.
 // Do not consume or discard samples while waiting. The final audio tail is exempt.
 if(fineMode&&r<spec.audio&&!cancel.load()){
  unsigned n=head.load();
  if(n<spec.count&&uint64_t(r)*spec.num>(uint64_t(n)*48000*spec.den+2112ull*spec.num)){
   memset(stream,0,bytes);heldPulls++;return;
  }
 }
 if(w<spec.audio)lowWater=min(lowWater,w-r);
 if(take<min(unsigned(bytes/4),spec.audio-r))shortReads++;
 unsigned at=r%ringFrames,first=min(take,ringFrames-at);
 if(first)memcpy(stream,&track[2*at],first*4);
 if(first<take)memcpy(stream+first*4,track.data(),(take-first)*4);
 if(take*4<unsigned(bytes))memset(stream+take*4,0,bytes-take*4);
 rdpos.store(r+take);pulls++;
}
static atomic<unsigned> want{0};
static unsigned requests=0;
static unsigned readTime=0, bypassed=0;
static int decodeNative(void*){
 int file=-1;unsigned part=~0u;

 vector<Word> buffer;
 vector<Byte> encoded;
 unsigned batchEnd=0,batchOffset=0;
 if(fineMode)buffer.resize(524288);
 else if(delta)buffer.reserve(390000);
 vector<Word> scratch;
 if(indexed)scratch.resize(spec.w*spec.h);
 if(packed&&!indexed)encoded.resize(1560000);
 requests=readTime=bypassed=refills=worstRead=0;diskBytes=0;
 FILE* song=fopen((prefix+"pcm").c_str(),"rb");
 if(!song){broken=true;done=true;return 0;}
 for(unsigned i=0,n=0;i<spec.count&&!cancel.load();i++){
  while(n-head.load()>=slots&&!cancel.load())svcSleepThread(6000000);
  if(cancel.load())break;
  if(!refill(song)){broken=true;break;}
  unsigned next=min(want.load(),spec.count-1);
  bool seek=!delta&&next>i;if(seek){bypassed+=next-i;i=next;}
  if(i/512!=part){
   if(file>=0)::close(file);
   part=i/512;file=::open((prefix+to_string(part)).c_str(),O_RDONLY);
   if(file<0){broken=true;break;}
  }
  if(seek&&lseek(file,offsets[i],SEEK_SET)<0){broken=true;break;}
  auto &q=queue[n%slots];
  auto start=nowMs();
  size_t pos=0,bytes=0;Byte *out=nullptr;
  const Word *packet=nullptr;
  if(delta){
   if(fineMode){
    // Read adjacent packets together, never crossing a 512-frame chunk.
    if(i==batchEnd){
     out=(Byte*)buffer.data();
     do{bytes+=stored[batchEnd++];}while(batchEnd<spec.count&&batchEnd%512&&bytes+stored[batchEnd]<=buffer.size()*4);
     packet=buffer.data();
    }else{
     // Offset relative to the current read, even for empty packets.
     packet=buffer.data()+(offsets[i]-batchOffset)/4;
    }
    if(out)batchOffset=offsets[i];
   }else{
   buffer.resize(lengths[i]);bytes=stored[i];out=bytes<4*lengths[i]?encoded.data():(Byte*)buffer.data();
   packet=buffer.data();
   }
   if(i%512)memcpy(q.data.data(),queue[(n-1)%slots].data.data(),spec.w*spec.h*4);
   else fill(q.data.begin(),q.data.end(),0xff000000u);
  }else{
   auto &r=rows[i];
   if(q.first<r.top)fill(q.data.begin()+q.first*spec.w,q.data.begin()+r.top*spec.w,0xff000000u);
   if(q.last>r.end)fill(q.data.begin()+r.end*spec.w,q.data.begin()+q.last*spec.w,0xff000000u);
   q.first=r.top;q.last=r.end;
   pos=r.top*spec.w*4;bytes=r.end*spec.w*4;out=(Byte*)q.data.data();
  }
  diskBytes+=bytes-pos;
  while(pos<bytes){
   requests++;
   auto got=::read(file,out+pos,bytes-pos);
   if(got<=0){broken=true;break;}pos+=got;
  }
  if(broken.load())break;
  if(delta&&!fineMode&&bytes<4*lengths[i]&&LZ4_decompress_safe((char*)out,(char*)buffer.data(),bytes,4*lengths[i])!=int(4*lengths[i])){broken=true;break;}
  if(indexed&&!applyPalette(q.data.data(),q.data.size(),packet,lengths[i],scratch.data(),fineMode)){broken=true;break;}
  if(delta&&!indexed&&!applyRuns(q.data.data(),q.data.size(),buffer.data(),buffer.size())){broken=true;break;}
  unsigned cost=nowMs()-start;readTime+=cost;worstRead=max(worstRead,cost);
  q.pts=i*1000.*spec.den/spec.num;
  frames++;tail.store(++n);
 }
 // Finish streaming any tail even if picture decoding got ahead of the mixer.
 while(!cancel.load()&&!broken.load()&&audio.on&&supplied.load()<spec.audio){
  if(!refill(song)){broken=true;break;}
  svcSleepThread(2000000);
 }
 fclose(song);
 if(file>=0)::close(file);done=true;return 0;
}
}
