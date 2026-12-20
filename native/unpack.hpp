#pragma once
// Runs are expressed in blocks of sixteen pixels. Every chunk begins with a key frame.
static bool applyRuns(Word *frame,size_t pixels,const Word *data,size_t words){
 for(size_t p=0;p<words;){
  Word code=data[p++],len=((code>>16)&32767)*16,pos=(code&65535)*16;
  if(!len||pos+len>pixels)return false;
  auto d=frame+pos;
  if(code>>31){if(p>=words)return false;fill_n(d,len,data[p++]);continue;}
  if(p+len*3/4>words)return false;
  const Word *s=data+p;
  for(Word j=0;j<len;j+=4,s+=3,d+=4){
   Word x=s[0],y=s[1],z=s[2];
   d[0]=x|0xff000000u;d[1]=(x>>24)|(y<<8)|0xff000000u;
   d[2]=(y>>16)|(z<<16)|0xff000000u;d[3]=(z>>8)|0xff000000u;
  }
  p+=len*3/4;
 }
 return true;
}
