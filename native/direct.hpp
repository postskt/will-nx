#pragma once
extern "C" {
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
}
#include <arm_neon.h>
namespace Cinema{
// Limited-range BT.601, 4:2:0. Decode two rows at once, retaining full source resolution.
static inline int16x8_t signedChroma(const uint8_t *p){
 return vreinterpretq_s16_u16(vsubl_u8(vld1_u8(p),vdup_n_u8(128)));
}
static inline void storeRow(uint8_t *dst,uint8x16_t y,int16x8_t r,int16x8_t g,int16x8_t b){
 auto yy=[](uint8x8_t a){return vqdmulhq_n_s16(vreinterpretq_s16_u16(vsubq_u16(vshll_n_u8(a,2),vdupq_n_u16(64))),9539);};
 auto l=yy(vget_low_u8(y)),h=yy(vget_high_u8(y));
 auto c=[&](int16x8_t x){
  return vqmovun_high_s16(vqmovun_s16(vaddq_s16(l,vzip1q_s16(x,x))),vaddq_s16(h,vzip2q_s16(x,x)));
 };
 auto red=c(r),green=c(g),blue=c(b),alpha=vdupq_n_u8(255);
 auto rg0=vreinterpretq_u16_u8(vzip1q_u8(red,green)),rg1=vreinterpretq_u16_u8(vzip2q_u8(red,green));
 auto ba0=vreinterpretq_u16_u8(vzip1q_u8(blue,alpha)),ba1=vreinterpretq_u16_u8(vzip2q_u8(blue,alpha));
 vst1q_u8(dst,vreinterpretq_u8_u16(vzip1q_u16(rg0,ba0)));
 vst1q_u8(dst+16,vreinterpretq_u8_u16(vzip2q_u16(rg0,ba0)));
 vst1q_u8(dst+32,vreinterpretq_u8_u16(vzip1q_u16(rg1,ba1)));
 vst1q_u8(dst+48,vreinterpretq_u8_u16(vzip2q_u16(rg1,ba1)));
}
static void convertFrame(Word *dst,const AVFrame *f){
 for(int y=0;y<f->height;y+=2)for(int x=0;x<f->width;x+=16){
  auto u=signedChroma(f->data[1]+y/2*f->linesize[1]+x/2);
  auto v=signedChroma(f->data[2]+y/2*f->linesize[2]+x/2);
  u=vshlq_n_s16(u,2);v=vshlq_n_s16(v,2);
  auto r=vqdmulhq_n_s16(v,13075),b=vqdmulhq_n_s16(u,16525);
  auto g=vaddq_s16(vqdmulhq_n_s16(u,-3209),vqdmulhq_n_s16(v,-6660));
  for(int j=0;j<2;j++)
   storeRow((uint8_t*)(dst+(y+j)*f->width+x),vld1q_u8(f->data[0]+(y+j)*f->linesize[0]+x),r,g,b);
 }
}
// Single producer transfers reference ownership to the presenter. No decoded RGB queue.
static bool deferRGB=false;
static AVFrame* pictures[capacity]{};
static unsigned rgbMs=0,rgbMax=0;
static void releasePictures(){
 for(auto &p:pictures)if(p)av_frame_free(&p);
}
static bool allocatePictures(){
 rgbMs=rgbMax=0;
 for(unsigned n=0;n<slots;n++){
  pictures[n]=av_frame_alloc();
  if(!pictures[n]){releasePictures();return false;}
 }
 return true;
}
static void paint(unsigned n,vector<Word>&image,AVFrame *frame){
  auto t=nowMs();
  convertFrame(image.data(),frame);
  if(n==0||n==spec.count/2||n+1==spec.count){
   char hex[193]={};
   for(unsigned j=0;j<32;j++){
    Word rgb=image[(j*7919+spec.w*spec.h/4)%image.size()];
    snprintf(hex+j*6,7,"%06x",unsigned(rgb&0xffffff));
   }
   trace("pixels %u %s",n,hex);
  }
  unsigned ms=nowMs()-t;rgbMs+=ms;rgbMax=max(rgbMax,ms);
}
struct Channel {
 AVCodecContext *ctx=nullptr;AVCodecParserContext *parser=nullptr;
 AVFrame *frame=nullptr;AVPacket *packet=nullptr;SwrContext *resample=nullptr;
 bool video=false;
 int16_t samples[4096*2];
 ~Channel(){
  if(parser)av_parser_close(parser);
  avcodec_free_context(&ctx);av_frame_free(&frame);av_packet_free(&packet);swr_free(&resample);
 }
 bool open(bool picture){
  video=picture;auto id=picture?AV_CODEC_ID_MPEG1VIDEO:AV_CODEC_ID_MP2;
  auto codec=picture?avcodec_find_decoder(id):avcodec_find_decoder_by_name("mp2float");
  if(!codec)codec=avcodec_find_decoder(id);
  if(!codec)return false;
  ctx=avcodec_alloc_context3(codec);parser=av_parser_init(id);frame=av_frame_alloc();packet=av_packet_alloc();
  if(!ctx||!parser||!frame||!packet)return false;
  
  ctx->thread_count=1;ctx->max_pixels=1280*736;
  return avcodec_open2(ctx,codec,nullptr)>=0;
 }
 bool emitAudio(bool flush){
  if(!resample){
   if(flush)return false;
   AVChannelLayout stereo=AV_CHANNEL_LAYOUT_STEREO;
   if(swr_alloc_set_opts2(&resample,&stereo,AV_SAMPLE_FMT_S16,48000,&frame->ch_layout,(AVSampleFormat)frame->format,frame->sample_rate,0,nullptr)<0||swr_init(resample)<0)return false;
  }
  uint8_t* dest=(uint8_t*)samples;
  int count=swr_convert(resample,&dest,4096,flush?nullptr:(const uint8_t**)frame->extended_data,flush?0:frame->nb_samples);
  if(count<0)return false;
  unsigned w=supplied.load();
  if(w+count>spec.audio)return false;
  if(!audio.on){supplied.store(w+count);rdpos.store(w+count);return true;}
  if(w+count-rdpos.load()>ringFrames)return false;
  unsigned at=w%ringFrames,n=min(unsigned(count),ringFrames-at);
  memcpy(track.data()+at*2,samples,n*4);
  if(n<unsigned(count))memcpy(track.data(),samples+2*n,(count-n)*4);
  supplied.store(w+count);refills++;return true;
 }
 bool emitVideo(){
  if(frame->width!=int(spec.w)||frame->height!=int(spec.h)||frame->format!=AV_PIX_FMT_YUV420P||unsigned(frames)>=spec.count)return false;
  unsigned n=tail.load();
  while(n-head.load()>=slots&&!cancel.load())svcSleepThread(4000000);
  if(cancel.load())return true;
  auto &q=queue[n%slots];
  if(deferRGB){
   auto dst=pictures[n%slots];av_frame_unref(dst);av_frame_move_ref(dst,frame);
  }else paint(n,q.data,frame);
  q.pts=n*1000.*spec.den/spec.num;
  frames++;tail.store(n+1);return true;
 }
 bool submit(uint8_t *data,int len){
  packet->data=data;packet->size=len;
  int result=avcodec_send_packet(ctx,len?packet:nullptr);
  if(result<0)return false;
  while(!cancel.load()){
   int status=avcodec_receive_frame(ctx,frame);
   if(status==AVERROR(EAGAIN)||status==AVERROR_EOF)return true;
   if(status<0||!(video?emitVideo():emitAudio(false)))return false;
  }
  return true;
 }
 bool feed(uint8_t *p,int n){
  do{
   uint8_t* data=nullptr;int len=0;
   int used=av_parser_parse2(parser,ctx,&data,&len,p,n,AV_NOPTS_VALUE,AV_NOPTS_VALUE,0);
   if(used<0||used>n||(!used&&!len&&n))return false;
   if(len&&!submit(data,len))return false;
   if(!n)break;
   p+=used;n-=used;
  }while(n&&!cancel.load());
  return true;
 }
 bool finish(){return feed(nullptr,0)&&submit(nullptr,0)&&(video||emitAudio(true));}
};
// Read the program stream only once. Hold compressed video while the audio producer
// fills the PCM ring, before video decoding starts.
struct PacketRing {
 static constexpr unsigned limit=1024;
 struct Block {vector<uint8_t> data;unsigned length=0;};
 vector<Block> blocks=vector<Block>(limit);
 unsigned put=0,get=0;
};
static bool streamOriginal(const string& path){
 av_log_set_level(AV_LOG_QUIET);
 Channel audioTrack;
 if(!audioTrack.open(false))return false;
 auto buffer=plm_buffer_create_with_filename(path.c_str());if(!buffer)return false;
 auto demux=plm_demux_create(buffer,1);
 vector<uint8_t> data(65536+AV_INPUT_BUFFER_PADDING_SIZE);
 PacketRing fifo;
 Channel images;
 bool ok=images.open(true);
 auto drain=[&](){
  unsigned n=fifo.get;
  if(n==fifo.put)return true;
  auto &b=fifo.blocks[n%fifo.limit];
  if(!images.feed(b.data.data(),b.length))return false;
  fifo.get=n+1;return true;
 };
 while(ok&&!cancel.load()&&!broken.load()){
  if(fifo.get!=fifo.put&&(!audio.on||supplied.load()-rdpos.load()>=36000||fifo.put-fifo.get>=fifo.limit)){
   ok=drain();continue;
  }
  auto p=plm_demux_decode(demux);if(!p)break;
  if(p->type!=0xe0&&p->type!=0xc0)continue;
  if(!p->length)continue;
  if(p->length>65536){ok=false;break;}
  requests++;diskBytes+=p->length;
  if(p->type==0xe0){
   auto n=fifo.put;
   if(n-fifo.get>=fifo.limit){ok=false;break;}
   if(cancel.load()||broken.load())break;
   auto &b=fifo.blocks[n%fifo.limit];b.length=p->length;
   b.data.resize(p->length+AV_INPUT_BUFFER_PADDING_SIZE);
   memcpy(b.data.data(),p->data,p->length);memset(b.data.data()+p->length,0,AV_INPUT_BUFFER_PADDING_SIZE);
   fifo.put=n+1;
  }else{
   while(supplied.load()-rdpos.load()>218000&&!cancel.load()&&!broken.load())svcSleepThread(12000000);
   if(cancel.load()||broken.load())break;
   memcpy(data.data(),p->data,p->length);memset(data.data()+p->length,0,AV_INPUT_BUFFER_PADDING_SIZE);
   ok=audioTrack.feed(data.data(),p->length);
  }
 }
 plm_demux_destroy(demux);
 if(!cancel.load()&&(!ok||!audioTrack.finish()||supplied.load()!=spec.audio))broken=true;
 while(!cancel.load()&&!broken.load()&&fifo.get!=fifo.put)if(!drain())broken=true;
 if(!cancel.load()&&!broken.load()&&(!images.finish()||unsigned(frames)!=spec.count))broken=true;
 return !broken.load();
}
static string originalFile;
static int decodeOriginal(void*){
 requests=readTime=bypassed=refills=worstRead=0;diskBytes=0;
 if(!streamOriginal(originalFile))broken=true;
 trace("original decode frames=%d pcm=%u broken=%d",frames,supplied.load(),int(broken.load()));
 done=true;return 0;
}
static bool original(const string& key){
 originalFile=GAME+key;
 auto f=fopen((string(MEDIA)+"original/"+key+".idx").c_str(),"rb");if(!f)return false;
 NativeClip s{};bool ok=fread(&s,sizeof s,1,f)==1;fclose(f);
 if(!ok||s.magic!=0x39444857||!sizeIs(originalFile,s.source)||!s.w||s.w%16||s.w>1280||!s.h||s.h%2||s.h>720||!s.count||s.count>30000||!s.den||double(s.num)/s.den<20||double(s.num)/s.den>60||!s.audio||s.audio>24000000||abs(s.count*double(s.den)/s.num-s.audio/48000.)>.16)return false;
 spec=s;fineMode=true;trace("original MPEG1 %s %u/%u",key.c_str(),s.num,s.den);return true;
}
}

