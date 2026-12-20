#pragma once
#include "assets.hpp"
struct Layer{string key;int x=0,y=0;};
struct Choice{string label,target;};
struct Cue{
 int op,arg,ms;string key;
 Layer bg,insert;array<Layer,4> sprites{};vector<Layer> moves;
};
struct VM{
 vector<Cue> cues;string chapter;array<bool,8> loop{};
 void cue(int op,int arg=0,int ms=0,string key=""){
  cues.push_back({op,arg,ms,key,{},{},{},{}});
  if(op==0x4a||op==0x4b||op==0x4d||op==0x30){
   auto &e=cues.back();e.bg=bg;e.insert=insert;e.sprites=sprites;
  }
 }
 string module,music,voice,actor,line,titleImage;
 array<string,8> se{};
 array<Layer,4> sprites{};
 Layer bg,insert;
 string wipe,film;
 int transition=0,duration=0,shake=0,flash=0;
 vector<Layer> moves;
 vector<string> clips;
 vector<string> seenArt;
 vector<Choice> choices;
 array<int,4096> flags{};
 vector<pair<string,int>> stack;Bytes code;
 int pc=0,at=0,id=-1;
 bool menu=false;
 int v(int off,int n=1)const{return rd(code,at+off,n);}
 string z(){
  int i=pc;while(pc<int(code.size())&&code[pc])++pc;
  check(pc<int(code.size()),"unterminated string");
  int len=pc-i;pc++;return string((char*)code.data()+i,len);
 }
 void load(string key){
  module=upper(key);code=readAsset(module+".WSC");pc=0;
  for(auto &x:code)x=Byte(x>>2|x<<6);
 }
 // Carry only the title progression flags between campaigns. Local script variables reset.
 using Clears=array<Byte,9>;
 Clears clears()const{
  Clears c{};for(int i=0;i<9;i++)if(i!=1)c[i]=flags.at(1008+i)==1;
  return c;
 }
 void seed(const Clears& c){for(int i=0;i<9;i++)if(i!=1)flags.at(1008+i)=c[i]==1;}
 bool epilogue()const{return flags[691]>=1;}
 void start(int direct=0){
  *this=VM();flags[0x2b4]=direct==1;load(direct==2?"EP_0101":direct?"AL_0104":"AL_0101");next();
 }
 void boot(Clears c={}){*this=VM();seed(c);load("START");next();}
 void choose(int i){auto dest=choices.at(i).target;load(dest);next();}
 void next(){
  cues.clear();clips.clear();seenArt.clear();moves.clear();wipe.clear();transition=duration=shake=flash=0;choices.clear();actor.clear();voice.clear();line.clear();menu=false;
  for(int steps=0;steps<10000;steps++){
   at=pc;auto op=v(0);auto str=[&](int off){pc=at+off;return z();};
   switch(op){
   case 1:{
    int a=flags.at(v(2,2)),b=int16_t(v(4,2));
    if(v(1)&16)b=flags.at(v(4,2));
    bool pass=false;
    switch(v(1)&15){
    case 1:pass=a>=b;break;case 2:pass=a<=b;break;case 3:pass=a==b;break;case 4:pass=a!=b;break;case 5:pass=a>b;break;case 6:pass=a<b;break;
    default:throw runtime_error("condition");}
    pc+=11;if(!pass){auto jump=v(6,4);check(jump>=0&&jump<=int(code.size())-pc,"jump");pc+=jump;}break;}
   case 2:{
    int n=v(1,2);check(n>0&&n<=24,"choice count");pc+=3;
    for(int i=0;i<n;i++){pc+=2;auto label=z();check(rd(code,pc+3,1)==7,"choice action");pc+=4;choices.push_back({label,z()});}
    return;}
   case 3:{
    auto &a=flags.at(v(2,2));int b=v(4)?flags.at(v(5,2)):int16_t(v(5,2));
    switch(v(1)){case 0:{auto c=clears();flags.fill(0);seed(c);break;}case 1:a=b;break;case 2:a+=b;break;case 3:a-=b;break;default:throw runtime_error("assignment");}pc+=8;break;}
   case 6:pc=v(1,4);break;
   case 7:{auto dest=upper(str(1));if(dest=="EVRET"){menu=true;return;}load(dest);break;}
   case 9:{auto target=upper(str(1));check(target=="MOVIE"||target=="NOTICE"||db.count(target+".WSC"),"unknown call "+target);if(target=="NOTICE"){clips.push_back("NOTICE");}else{check(stack.size()<32,"call limit");stack.emplace_back(module,pc);load(target);}break;}
   case 10:{check(!stack.empty(),"return without call");auto from=stack.back();stack.pop_back();load(from.first);pc=from.second;break;}
   case 0x61:clips.push_back(upper(str(2)));cue(op,0,0,clips.back());break;
   case 0x21:music=upper(str(5));cue(op,0,0,music);break;
   case 0x22:music.clear();cue(op,0,v(1)?v(2,2):0);pc+=5;break;
   case 0x23:voice=upper(str(8));cue(op,8,0,voice);break;
   case 0x25:se.at(v(1))=upper(str(10));loop[v(1)]=v(4)==1;cue(op,v(1),v(4),se[v(1)]);break;
   case 0x26:case 0x29:cue(op,v(1),op==0x29?v(2,2):0);if(v(1)==255)se.fill("");else se.at(v(1)).clear();pc+=op==0x26?3:5;break;
   case 0x41:case 0x42:id=v(1,2);pc+=4;if(op==0x42){pc++;actor=z();}line=z();return;
   case 0x43:{auto anim=upper(str(7));z();auto b=readAsset(anim+".ANM");check(b.size()>=9,"animation");titleImage=string((char*)b.data(),find(b.begin(),b.begin()+9,0)-b.begin());break;}
   case 0x73:{int x=int16_t(v(1,2)),y=int16_t(v(3,2));insert={upper(str(10)),x,y};seenArt.push_back(insert.key);break;}
   case 0x74:insert={};pc+=3;break;
   case 0x46:{int x=int16_t(v(1,2)),y=int16_t(v(3,2));bg={upper(str(10)),-x,-y};seenArt.push_back(bg.key);break;}
   case 0x48:{int slot=v(1),x=int16_t(v(2,2)),y=int16_t(v(4,2));sprites.at(slot)={upper(str(12)),x,y};break;}
   case 0x49:sprites.at(v(1))={};pc+=4;break;
   case 0x51:menu=true;return;
   case 0x54:wipe=upper(str(1));break;
   case 0xe0:chapter=str(1);break;
   // Timing, transition and system metadata. Keep boundaries even in instant mode.
   case 0x89:case 0x62:case 0x8e:pc+=2;break;
   case 8:case 0xb9:case 0x86:case 0x4c:case 0x85:pc+=3;break;
   case 0x8c:case 0xb8:pc+=4;break;
   case 0x55:wipe.clear();pc+=2;break;
   case 0x82:cue(op,0,v(1,2));pc+=4;break;
   case 0x4a:transition=v(1);duration=v(2,2);cue(op,transition,duration,wipe);pc+=5;break;
   case 0x4d:shake=v(2);cue(op,shake,v(3,2));pc+=6;break;
   case 0x30:flash=v(1);cue(op,flash,v(2,2));pc+=5;break;
   case 0x4e:case 0x45:case 0xb:pc+=5;break;
   case 0x28:pc+=6;break;
   case 0x64:pc+=7;break;
   case 0x68:pc+=8;break;
   case 0x4b:{int dx=int16_t(v(2,2)),dy=int16_t(v(4,2));int slot=v(1);if(slot<=4){moves.push_back({to_string(slot),dx,dy});duration=max(duration,v(6,2));}if(!slot){bg.x-=dx;bg.y-=dy;}else if(slot<=4){auto &l=sprites.at(slot-1);l.x+=dx;l.y+=dy;}if(slot<=4){
    vector<Layer> group;
    int ms=v(6,2);
    if(!cues.empty()&&cues.back().op==op&&at>=13&&code[at-13]==op){
     group=move(cues.back().moves);ms=max(ms,cues.back().ms);cues.pop_back();}
    cue(op,0,ms);group.push_back(moves.back());cues.back().moves=move(group);
   }pc+=13;break;}
   default:throw runtime_error("unsupported opcode "+to_string(op));
   }
  }
  throw runtime_error("instruction limit");
 }
};





