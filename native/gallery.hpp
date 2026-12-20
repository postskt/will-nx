#pragma once
#include "assets.hpp"
#include <set>
struct Art{string base,overlay;int x=0,y=0;string key()const{return overlay.empty()?base:overlay;}};
struct Album{
 array<vector<Art>,100> cells;
 set<string> keys,unlocked;
 int page=0,cell=0,variant=-1;
 int count()const{return page==4?3:20;}
 int parse(){
  auto t=readAsset("CGDISP.WSC");for(auto &c:t)c=Byte(c>>2|c<<6);
  int total=0;
  for(int p=0;p<5;p++){
   size_t pos=rd(t,33+17*p);
   for(int i=0;i<(p==4?3:20);i++){
    check(rd(t,pos)==0x02fd0301&&rd(t,pos+4,2)==Word(i+1),"CG group");
    size_t end=pos+11+rd(t,pos+6);check(end<=t.size(),"CG end");
    auto name=[&](size_t off){string s;while(off<end&&t[off])s+=char(t[off++]);return upper(s);};
    for(size_t a=pos+11;a+10<end;a++)if(t[a]==0x46&&rd(t,a+1)==0&&rd(t,a+5)==0&&t[a+9]==0){
     Art art;art.base=name(a+10);size_t b=a+11+art.base.size();
     if(b<end&&t[b]==0x73){art.overlay=name(b+10);art.x=int16_t(rd(t,b+1,2));art.y=int16_t(rd(t,b+3,2));}
     check(db.count(art.base+".WIP")&&db.count(art.key()+".WIP"),"CG asset "+art.key());
     cells[p*20+i].push_back(art);keys.insert(art.key());total++;
    }
    pos=end;
   }
  }
  return total;
 }
 void load(){
  if(FILE*f=fopen(SAVE_FILE("/gallery.txt"),"r")){char s[32];while(fscanf(f,"%31s",s)==1)if(keys.count(s))unlocked.insert(s);fclose(f);}
 }
 void mark(const vector<string>& names){
  for(auto &k:names)if(keys.count(k)&&unlocked.insert(k).second){
   if(FILE*f=fopen(SAVE_FILE("/gallery.txt"),"a")){fprintf(f,"%s\n",k.c_str());fclose(f);}
  }
 }
 vector<Art> opened(int i)const{
  vector<Art> v;for(auto &a:cells[page*20+i])if(unlocked.count(a.key()))v.push_back(a);return v;
 }
} album;
