#include "vm.hpp"
#include <set>
int main(){
 mountARC();set<string> seen;
 for(int side=0;side<12;side++){
  VM m;m.start(true);int branch=0,step=0;
  while(!m.menu&&step++<30000){
   auto old=m.module;int id=m.id;
   if(m.choices.empty())m.next();
   else {if(branch>=16)return 1;m.choose((side>>branch++)&1);}
   for(auto &e:m.cues)if(e.op==0x61){
    seen.insert(e.key);
    printf("route %d: %s/%d -> %s/%d %s menu=%d\n",side,old.c_str(),id,m.module.c_str(),m.id,e.key.c_str(),m.menu);
    if(side<2){for(auto &a:m.cues)printf("  %02x ms=%d key=%s bg=%s\n",a.op,a.ms,a.key.c_str(),a.bg.key.c_str());}
   }
  }
  if(!m.menu)return 2;
 }
 // Verify each original route finale and its transition into MAINMENU.
 VM::Clears c{};
 int count=0;
 for(string file:{"MY_1201","TO_1201","SI_1301","SU_1001A","MS_1001A","YU_1001A"}){
  VM m;m.load(file);
  for(int i=0;!m.menu&&i<5000;i++)m.next();
  check(m.menu,"route completion");
  auto bits=m.clears();for(int i=0;i<9;i++)c[i]|=bits[i];
  VM title;title.boot(c);
  count++;check(title.epilogue()==(count==6)&&db.count(title.music+".OGG"),"epilogue gate");
  printf("%s cleared: count=%d title=%s bgm=%s ep=%d\n",file.c_str(),count,title.titleImage.c_str(),title.music.c_str(),title.epilogue());
 }
 VM ep;ep.start(2);
 for(int i=0;i<5000&&!ep.menu;i++){
  for(auto &e:ep.cues)if(e.op==0x61){seen.insert(e.key);printf("EP_0101: %s at step %d\n",e.key.c_str(),i);}
  ep.next();
 }
 check(ep.menu&&ep.flags[1016],"epilogue completion");
 c[8]=1;VM t;t.boot(c);
 check(t.epilogue()&&db.count(t.music+".OGG")&&db.count(upper(t.titleImage)+".WIP"),"after EP");
 printf("post EP title=%s bgm=%s\n",t.titleImage.c_str(),t.music.c_str());
 return !seen.count("ED1.DAT")||!seen.count("ED2.DAT");
}
