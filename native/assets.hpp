#pragma once
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <map>
#include <stdexcept>
#include <dirent.h>
#include <cctype>
using namespace std;
using Byte=uint8_t;
using Bytes=vector<Byte>;
using Word=uint32_t;
#ifdef __SWITCH__
#ifdef WILL_ROMFS
#define ROOT "sdmc:/switch/will-nx-haruuru/"
#define MEDIA "romfs:/"
#else
#define ROOT "sdmc:/switch/will-nx/"
#endif
#else
#define ROOT ""
#endif
static bool controlsTest=false;
#define SAVE_FILE(name) (controlsTest ? ROOT "test-controls73" name : ROOT "saves" name)
#ifndef MEDIA
#define MEDIA ROOT
#endif
#define GAME MEDIA "game/"
void check(bool v,const string &msg){if(!v)throw runtime_error(msg);}
string upper(string s){for(char &x:s)x=toupper((unsigned char)x);return s;}
Word rd(const Bytes &b,size_t i,int n=4){
 check(i<=b.size()&&b.size()-i>=size_t(n),"truncated data");
 Word v=0;for(int j=0;j<n;j++)v|=Word(b[i+j])<<(8*j);return v;
}
struct Entry{string path;long offset,len;};
map<string,Entry> db;
void mountARC(){
 auto dir=opendir(GAME);check(dir,"missing game directory");
 while(auto it=readdir(dir)){
  string name=it->d_name,path=GAME+name,cap=upper(name);
  auto ext=cap.substr(cap.rfind('.')==string::npos?cap.size():cap.rfind('.'));
  if(ext!=".ARC"&&ext!=".WSC"&&ext!=".TTF")continue;
  FILE *f=fopen(path.c_str(),"rb");check(f,path);
  fseek(f,0,SEEK_END);long end=ftell(f);rewind(f);
  if(ext!=".ARC"){db[cap]={path,0,end};fclose(f);continue;}
  auto number=[&](){Word v;check(fread(&v,4,1,f)==1,path);return v;};
  auto text=[&](int n){char a[10]={};check(fread(a,1,n,f)==size_t(n),path);return upper(a);};
  auto groups=number();check(groups<256,path);
  for(Word i=0;i<groups;i++){
   fseek(f,4+12*i,SEEK_SET);auto suffix=text(4);auto count=number(),idx=number();
   check(count<100000&&idx+17ull*count<=uint64_t(end),path);fseek(f,idx,SEEK_SET);
   while(count--){auto key=text(9)+"."+suffix;long size=number(),pos=number();
    check(pos<=end&&size<=end-pos,path);db.emplace(key,Entry{path,pos,size});}
  }
  fclose(f);
 }
 closedir(dir);
}
Bytes readAsset(string name){
 auto it=db.find(upper(name));check(it!=db.end(),"missing "+name);auto e=it->second;
 check(e.len>0&&e.len<=64000000,name);Bytes b(e.len);FILE *f=fopen(e.path.c_str(),"rb");check(f,e.path);
 bool ok=!fseek(f,e.offset,SEEK_SET)&&fread(b.data(),1,b.size(),f)==b.size();fclose(f);check(ok,name);return b;
}
struct Picture{int w,h,x,y;vector<Word> rgba;};
Bytes unpack(const Bytes &src,size_t p,size_t end,size_t count){
 Bytes raw(count);Byte ring[4096]={};unsigned head=1;size_t out=0;
 while(out<count){
  check(p<end,"short WIP");unsigned flags=src[p++];
  for(int bit=1;bit<256&&out<count;bit*=2){
   bool literal=flags&bit;check(p+(literal?1:2)<=end,"WIP bounds");
   int n=1,s=0;
   if(!literal){s=src[p]*16+(src[p+1]>>4);n=2+(src[p+1]&15);p+=2;}
   check(out+n<=count,"WIP overflow");
   while(n--){Byte c=literal?src[p++]:ring[s++&4095];raw[out++]=ring[head++&4095]=c;}
  }
 }
 return raw;
}
Picture frame(string key,int index,bool mask){
 auto b=readAsset(key);int count=rd(b,4,2),depth=rd(b,6,2);
 check(rd(b,0)==0x46504957&&index>=0&&index<count&&(depth==8||depth==24),key);
 size_t p=8+24*count;
 for(int i=0;i<index;i++)p+=size_t(rd(b,28+24*i))+(depth==8?1024:0);
 int j=8+24*index,w=rd(b,j),h=rd(b,j+4);auto size=rd(b,j+20);
 size_t palette=p;if(depth==8)p+=1024;
 check(w>0&&w<=4096&&h>0&&h<=4096&&p+size<=b.size(),key);
 int n=w*h;auto a=unpack(b,p,p+size,n*(depth/8));
 Picture pic{w,h,int(rd(b,j+8)),int(rd(b,j+12)),vector<Word>(n)};
 for(int i=0;i<n;i++){
  int q=palette+4*a[i];auto r=depth==8?b[q+2]:a[i+2*n],g=depth==8?b[q+1]:a[i+n],bl=depth==8?b[q]:a[i];
  pic.rgba[i]=mask?(int(r)+g+bl)/3:0xff000000u|(Word(bl)<<16)|(g<<8)|r;
 }
 return pic;
}
Picture picture(string name,int i=0){
 name=upper(name);auto pic=frame(name+".WIP",i,false);
 if(db.count(name+".MSK")){
  auto m=frame(name+".MSK",i,true);
  check(pic.w==m.w&&pic.h==m.h,name+" mask");
  for(size_t j=0;j<pic.rgba.size();j++)pic.rgba[j]=(pic.rgba[j]&0xffffff)|(m.rgba[j]<<24);
 }
 return pic;
}
