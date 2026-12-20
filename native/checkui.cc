#include "vm.hpp"
#include "hit.hpp"
int main(){
 mountARC();
 for(string k:{"MAIN1GP","MAIN2GP","WINBASE0"}){
  vector<Picture> frames;
  for(int i=0;i<=(k=="WINBASE0"?24:8);i++){
   auto p=frame(k+".WIP",i,true);
   printf("%s %d %d %d %d %d\n",k.c_str(),i,p.x,p.y,p.w,p.h);
   frames.push_back(move(p));
  }
  auto lookup=[&](int i)->const Picture&{return frames.at(i);};
  if(k=="WINBASE0"){
   for(int x=0;x<800;x++){
    int expected=-1;
    for(int i=0;i<8;i++){
     auto &p=frames[17+i];
     if(x>=p.x&&x<p.x+p.w)expected=i;
    }
    check(toolAt(lookup,x)==expected,"toolbar");
   }
  }else for(int y=0;y<600;y++)for(int x=0;x<800;x++){
   int expected=x>=276&&x<524&&y>=277&&y<532&&(y-277)%44<35?(y-277)/44:-1;
   check(titleAt(lookup,false,x,y)==expected,"title gap");
   if(x>=276&&x<524&&y>=233&&y<268)expected=6;
   check(titleAt(lookup,true,x,y)==expected,"epilogue");
  }
 }
 puts("PASS title 2 x 2 x 800 x 600, toolbar 800 columns");
}
