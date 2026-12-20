#pragma once
#include "pl_mpeg.h"
static uint64_t nowMs(){return armTicksToNs(armGetSystemTick())/1000000;}
static Framebuffer* screen;
static PadState* controller;
static bool wide=false;
static void display(const Word* src,int width=800,int height=600){
 u32 stride;auto p=(u32*)framebufferBegin(screen,&stride);stride/=4;
 int w=wide?1280:960,left=(1280-w)/2;
 static int xs[1280];for(int x=0;x<w;x++)xs[x]=x*width/w;
 for(int y=0;y<720;y++){
  if(width==640&&height==480&&!wide){
   auto dst=p+y*stride;
   if(y%3==1){memcpy(dst,dst-stride,5120);continue;}
   fill(dst,dst+160,0xff000000);fill(dst+1120,dst+1280,0xff000000);
   auto srcrow=src+(y*2/3)*640;
   for(int x=0;x<320;x++){
    auto to=dst+160+x*3;auto from=srcrow+x*2;
    to[0]=to[1]=from[0]|0xff000000;to[2]=from[1]|0xff000000;
   }
   continue;
  }
  if(width==800&&height==600&&!wide){
   auto dst=p+y*stride;
   if(y%6==1){memcpy(dst,dst-stride,5120);continue;}
   fill(dst,dst+160,0xff000000);fill(dst+1120,dst+1280,0xff000000);
   auto srcrow=src+(y*5/6)*800;
   for(int x=0;x<160;x++){
    auto to=dst+160+x*6;auto from=srcrow+x*5;
    to[0]=to[1]=from[0]|0xff000000;to[2]=from[1]|0xff000000;
    to[3]=from[2]|0xff000000;to[4]=from[3]|0xff000000;to[5]=from[4]|0xff000000;
   }
   continue;
  }
  if(width==480&&height==360&&!wide){
    auto dst=p+y*stride;auto line=src+(y/2)*480;
    if(y&1){memcpy(dst,dst-stride,5120);continue;}
    fill(dst,dst+160,0xff000000);fill(dst+1120,dst+1280,0xff000000);
    for(int x=0;x<480;x++)dst[160+2*x]=dst[161+2*x]=line[x]|0xff000000;
    continue;
  }
  auto row=p+y*stride;auto line=src+(y*height/720)*width;
  fill(row,row+left,0xff000000);fill(row+w+left,row+1280,0xff000000);
  for(int x=0;x<w;x++)row[left+x]=line[xs[x]]|0xff000000;
 }
 framebufferEnd(screen);
}
static bool frameAudit=false;
static int auditPass=0;
namespace Cinema{
static constexpr unsigned cap=65536;
static int16_t pcm[cap*2];
static atomic<unsigned> rdpos{0},wrpos{0};
// Producer owns PL_MPEG. The main thread owns HID and the framebuffer.
static constexpr unsigned capacity=56;
static unsigned slots=12;
struct Surface{vector<Word> data;double pts;unsigned first=0,last=0;};
static array<Surface,capacity> queue;
static atomic<unsigned> head{0},tail{0};
static atomic<bool> cancel{false},done{false};
static int frames=0,shown=0,rate=0;
static double fraction;
static atomic<unsigned> shortReads{0};
static void music(void*,Uint8* stream,int bytes){
 auto out=(int16_t*)stream;
 unsigned r=rdpos.load(),w=wrpos.load();memset(stream,0,bytes);
 for(int i=0;i<bytes/4&&r!=w;i++,r++){
  out[2*i]=pcm[2*(r%cap)];out[2*i+1]=pcm[2*(r%cap)+1];
 }
 if(w-r==0)shortReads++;
 rdpos.store(r);
}
static void samples(plm_t*,plm_samples_t* s,void*){
 unsigned r=rdpos.load(),w=wrpos.load();
 while(fraction<s->count){
  int i=(int)fraction;
  if(w-r<cap-1){
   for(int c=0;c<2;c++)pcm[(w%cap)*2+c]=int16_t(clamp(s->interleaved[i*2+c],-1.f,1.f)*24000);
   w++;
  }
  fraction+=rate/48000.;
 }
 fraction-=s->count;wrpos.store(w);
}
static void video(plm_t*,plm_frame_t* frame,void*){
 frames++;
 unsigned n=tail.load();
 while(n-head.load()>=slots&&!cancel.load())svcSleepThread(1500000);
 if(cancel.load())return;
 auto &slot=queue[n%slots];
 if(frame->width*frame->height!=slot.data.size())return;
 plm_frame_to_rgba(frame,(uint8_t*)slot.data.data(),frame->width*4);
 slot.pts=frame->time*1000.;
 tail.store(n+1);
}
static int decode(void* arg){
 auto pl=static_cast<plm_t*>(arg);
 double fps=plm_get_framerate(pl);if(!(fps>=10&&fps<=60))fps=24;
 while(!cancel.load()&&!plm_has_ended(pl)){
  if(tail.load()-head.load()>=slots){svcSleepThread(1500000);continue;}
  plm_decode(pl,1./fps);
 }
 done=true;return 0;
}
}
#include "hd.hpp"
#include "direct.hpp"
#include <malloc.h>


namespace Cinema{
static unsigned heapPeak=0,clipPeak=0;
static void memory(const char* stage=nullptr){
 unsigned heap=mallinfo().uordblks;
 heapPeak=max(heapPeak,heap);clipPeak=max(clipPeak,heap);
 if(stage){
  u64 used=0,total=0;
  Result a=svcGetInfo(&used,InfoType_UsedMemorySize,CUR_PROCESS_HANDLE,0);
  Result b=svcGetInfo(&total,InfoType_TotalMemorySize,CUR_PROCESS_HANDLE,0);
  trace("memory %s heapKiB=%u clipPeakKiB=%u sampledPeakKiB=%u processKiB=%llu limitKiB=%llu",
   stage,heap/1024,clipPeak/1024,heapPeak/1024,(unsigned long long)(a?0:used/1024),(unsigned long long)(b?0:total/1024));
 }
}
static void play(string k){
 if(k!="LOGO.MPG"&&k!="OP.DAT"&&k!="ED1.DAT"&&k!="ED2.DAT")return;
 clipPeak=0;memory("before");
 auto prep=nowMs();bool realtime=original(k);bool native=realtime||prepare(k);broken=false;pulls=0;want=0;heldPulls=0;holdUntil.store(0);lastPull=gapMax=longGaps=0;
 auto path=ROOT "video/"+k;
 auto pl=native?nullptr:plm_create_with_filename(path.c_str());
 if(!native&&!pl)pl=plm_create_with_filename((GAME+k).c_str());
 if(!native&&!pl){trace("missing film %s",k.c_str());return;}
 int w=native?spec.w:plm_get_width(pl),h=native?spec.h:plm_get_height(pl);rate=native?48000:plm_get_samplerate(pl);
 if(w<=0||h<=0||w>1280||h>720||rate<8000){trace("invalid film %s",k.c_str());if(pl)plm_destroy(pl);return;}
 if(native){w=spec.w;h=spec.h;rate=48000;}
 trace("movie %s %dx%d %dHz",k.c_str(),w,h,rate);
 audio.bgm("");if(audio.on)Mix_HaltChannel(-1);
 shortReads=0;frames=shown=0;fraction=0;wrpos=0;rdpos=0;head=tail=0;cancel=done=false;slots=native&&spec.count>500&&w*h<=480000?(realtime?(spec.num/spec.den>=30?capacity:20):16):12;
 deferRGB=realtime&&slots>12;
 if(realtime&&!allocatePictures()){trace("frame allocation failed");return;}
 unsigned painted=~0u;
 if(native){track.resize(ringFrames*2);supplied=0;lowWater=ringFrames;}
 for(unsigned i=0;i<slots;i++){
  auto &q=queue[i];if(!deferRGB||!i)q.data.resize(w*h);q.first=0;q.last=h;
 }
 if(pl){plm_set_video_decode_callback(pl,video,nullptr);plm_set_audio_decode_callback(pl,samples,nullptr);
 plm_set_audio_lead_time(pl,0.20);}
 auto allocated=nowMs();
 auto worker=SDL_CreateThread(realtime?decodeOriginal:native?decodeNative:decode,"mpeg",pl);
 if(!worker){releasePictures();vector<int16_t>().swap(track);for(auto &q:queue)vector<Word>().swap(q.data);trace("movie thread failed %s",SDL_GetError());if(pl)plm_destroy(pl);return;}
 if(native&&k=="LOGO.MPG"){
  // Prime the emulator's presentation pipeline before starting the PCM clock.
  vector<Word> blank(w*h,0xff000000);
  int stable=0;auto started=nowMs();
  // Use the actual logo scaler until presentation settles, up to two seconds on cold starts.
  while(stable<6&&nowMs()-started<2000){
   auto before=nowMs();display(blank.data(),w,h);
   stable=nowMs()-before<=30?stable+1:0;
   svcSleepThread(3000000);
  }
  trace("screen warm ms=%u stable=%d",unsigned(nowMs()-started),stable);
 }
 const unsigned target=realtime?(slots>32?12u:8u):(slots>12?12u:8u);
 while((tail.load()<target||(realtime&&supplied.load()<min(spec.audio,24000u)))&&!done.load()&&!broken.load()){
  if(nowMs()-prep>10000){cancel=true;broken=true;break;}
  svcSleepThread(2000000);
 }
 trace("startup allocationMs=%u readyFrames=%u initialPCM=%u",unsigned(allocated-prep),tail.load(),supplied.load());
 memory("ready");
 if(native)wrpos.store(spec.audio);
 trace("native=%d prepMs=%d count=%u",native,int(nowMs()-prep),native?spec.count:0);
 // Cold-start HID/applet initialization can consume two audio periods.
 // For direct playback, arm the PCM clock inside the first presentation iteration.
 struct Sample{unsigned n,ms,r,finish,rgb[32];};
 vector<Sample> audit;
 if(frameAudit&&realtime)audit.reserve(spec.count);
 bool armLogo=realtime&&audio.on;
 if(audio.on&&!armLogo)Mix_HookMusic(native?directMusic:music,nullptr);
 auto begin=nowMs(),change=begin;
 unsigned consumed=0;int late=0;double phase=0;
 unsigned starves=0;int over42=0,over80=0;double error=0,peak=0;int samplesShown=0;bool locked=audio.on,skip=false;
 bool clockFault=false,waiting=false;
 bool simulate=false;
 if(realtime&&k=="LOGO.MPG"){if(auto f=fopen(ROOT "stall.once","rb")){fclose(f);remove(ROOT "stall.once");simulate=true;}}
 uint64_t stalledAt=0;
 // Interpolate the quantized mixer clock between pulls, preserving the 2048-frame buffer.
 auto playhead=[&](){
  auto now=nowMs();unsigned r=rdpos.load();double wall=double(now-begin);
  if(simulate&&consumed>=40960){
   // Test only. Stop consuming for a bounded interval without blocking the audio callback.
   holdUntil.store(now+170);simulate=false;trace("test: 170 ms audio stall");
  }
  if(r!=consumed){
   consumed=r;change=now;
   if(waiting){
    trace("pcm resumed after %u ms",unsigned(now-stalledAt));
    phase=r/48.-wall-7.;waiting=false;
   }
   double delta=r/48.-wall-phase;
   if(native&&abs(delta-7.)>48.)phase+=delta-7.;
   else phase+=clamp(delta-7.,-6.,6.);
  }
  if(native&&locked&&r<spec.audio&&now-change>110){
   if(!waiting){waiting=true;stalledAt=change;trace("waiting for audio at %u",r);}
   if(now-change>=3000){clockFault=true;locked=false;}
   return r/48.-7.;
  }
  if(now-change>500)locked=false;
  // Never extrapolate more than one mixer period beyond the last observed sample.
  if(native&&locked&&r<spec.audio)return min(wall+phase,r/48.+36.);
  return wall+phase;
 };
 HidNpadFullKeyState history[17]={};u64 stamp=0;
 if(hidGetNpadStatesFullKey(HidNpadIdType_No1,history,1))stamp=history[0].sampling_number;
 while(appletMainLoop()&&(!done.load()||head.load()!=tail.load())){
  if(broken.load())break;
  
  padUpdate(controller);auto press=padGetButtonsDown(controller);
  auto count=hidGetNpadStatesFullKey(HidNpadIdType_No1,history,17);
  for(size_t i=0;i<count;i++)if(history[i].sampling_number>stamp)press|=history[i].buttons;
  if(count)stamp=history[0].sampling_number;
  if(press&(HidNpadButton_A|HidNpadButton_B|HidNpadButton_Plus)){skip=true;break;}
  unsigned n=head.load();
  if(n==tail.load()){if(clockFault||broken.load())break;starves++;if(native)want=unsigned(max(0.,playhead()*spec.num/(1000.*spec.den)));svcSleepThread(1000000);continue;}
  auto &pic=queue[n%slots];double pts=pic.pts;
  if(deferRGB&&painted!=n){paint(n,queue[0].data,pictures[n%slots]);painted=n;}
  if(armLogo){
   Mix_HookMusic(directMusic,nullptr);
   begin=change=nowMs();armLogo=false;
  }
  if(!(native&&fineMode)&&playhead()-pts>58&&!waiting&&!clockFault&&(native?n+1<spec.count:tail.load()>n+1)){late++;head.store(n+1);continue;}
  // Coarse sleep well before presentation. Recheck the mixer near the deadline.
  while(!clockFault){
   double left=pts-playhead();
   if(left<=2||waiting||clockFault)break;
   svcSleepThread(int64_t(clamp(left-4.,1.,12.)*1000000.));
  }
  if(clockFault){trace("audio timeout %s",k.c_str());broken=true;break;}
  if(waiting&&pts>rdpos.load()/48.-7.){svcSleepThread(4000000);continue;}
  unsigned r=rdpos.load();
  if(locked){double diff=abs(pts-r/48.);over42+=diff>42;over80+=diff>80;peak=max(diff,peak);error+=diff;samplesShown++;}
  const Word *pixels=deferRGB?queue[0].data.data():pic.data.data();
  // RGB scratch is independent of the AVFrame ring. Release the consumed YUV
  // reference at its PTS before framebuffer backpressure can stall the mixer.
  if(deferRGB)head.store(n+1);
  if(frameAudit&&realtime){
   Sample s{n,unsigned(nowMs()-begin),r,0,{}};
   for(unsigned j=0;j<32;j++)s.rgb[j]=pixels[(j*7919+w*h/4)%(w*h)];
   audit.push_back(s);
  }
  display(pixels,w,h);
  if(!deferRGB)head.store(n+1);
  if(!audit.empty())audit.back().finish=unsigned(nowMs()-begin);
  shown++;if(shown%60==0)memory();
 }
 cancel=true;SDL_WaitThread(worker,nullptr);
 if(realtime){releasePictures();readTime=rgbMs;worstRead=rgbMax;}
 for(auto &q:queue)vector<Word>().swap(q.data);
 if(audio.on&&!skip&&!broken.load()){auto end=nowMs()+450;while(rdpos.load()!=wrpos.load()&&nowMs()<end)svcSleepThread(4000000);}
 if(audio.on)Mix_HookMusic(nullptr,nullptr);
 if(native){
  trace("mixer heldPulls=%u",heldPulls);
  trace("pcm gapMaxMs=%u gapsOver85=%u",unsigned(gapMax),unsigned(longGaps));
  trace("queueSlots=%u starvationPolls=%u",slots,starves);
  trace("readMs=%u bypassed=%u videoReads=%u",readTime,bypassed,requests);
  trace("pcm requested=%u read=%u callbacks=%u broken=%d over42=%d over80=%d",spec.audio,rdpos.load(),pulls.load(),broken.load(),over42,over80);
  trace("stream ringKiB=%u supplied=%u refills=%u lowFrames=%u ioBytes=%llu worstFrameMs=%u",ringFrames/256,supplied.load(),refills,lowWater,(unsigned long long)diskBytes,worstRead);
  vector<int16_t>().swap(track);
 }
 trace("scheduler late=%d emptyPulls=%u",late,shortReads.load());
 trace("av clock=%d samples=%d meanMs=%d peakMs=%d remaining=%u",locked,samplesShown,int(error/max(1,samplesShown)),int(peak),wrpos.load()-rdpos.load());
 trace("movie end %s decoded=%d presented=%d audioFrames=%u skip=%d",k.c_str(),frames,shown,rdpos.load(),skip);
 trace("movie elapsed=%llu ms",static_cast<unsigned long long>(nowMs()-begin));if(pl)plm_destroy(pl);
 if(!audit.empty()){
  auto path=string(ROOT)+"audit72-"+to_string(auditPass)+"-"+k+".bin";
  if(auto file=fopen(path.c_str(),"wb")){fwrite(audit.data(),sizeof(Sample),audit.size(),file);fclose(file);}
  vector<Sample>().swap(audit);
 }
 memory("released");
}
}

