#include "vm.hpp"
#include <set>
int main(){
 mountARC();VM m;m.start();
 map<int,int> kinds;set<string> masks;int chains=0,voices=0,steps=0;
 while(m.choices.empty()&&!m.menu&&steps<5000){
  int effects=0,duration=0;
  for(auto&e:m.cues){
   if(steps<120&&(e.op==0x4a||e.op==0x82||e.op==0x23||e.op==0x25))printf("%s %d opcode=%02x arg=%d ms=%d key=%s bg=%s\n",m.module.c_str(),m.id,e.op,e.arg,e.ms,e.key.c_str(),e.bg.key.c_str());
   if(e.op==0x23){voices++;check(db.count(e.key+".OGG")||db.count(e.key),"missing voice");}
   if(e.op==0x82)duration+=e.ms;
   if(e.op==0x4a||e.op==0x4b||e.op==0x30||e.op==0x4d){
    effects++;duration+=e.ms;kinds[e.op]++;
    if(e.op==0x4a&&!e.key.empty())masks.insert(e.key);
   }
  }
  if(effects>1)chains++;
  if(steps>=11&&steps<=13){
   check(effects==2&&duration==3800&&m.cues.size()==3&&m.cues[1].op==0x82,"opening timeline");
   printf("line %d duration %d wipe %s\n",steps,duration,m.cues.back().key.c_str());
  }
  steps++;m.next();
 }
 for(auto &s:masks){
  auto mask=frame(s+".MSK",0,true);check(mask.w==800&&mask.h==600,s);
 }
 for(auto &p:kinds)printf("opcode %02x count %d\n",p.first,p.second);
 printf("steps=%d chains=%d masks=%zu voices=%d choices=%zu\n",steps,chains,masks.size(),voices,m.choices.size());
 return steps!=1787||m.choices.size()!=2;
}
