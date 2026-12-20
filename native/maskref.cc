#include "vm.hpp"
int main(){
 mountARC();
 for(string key:{"EFMSK_13","EFMSK_11","EFMSK_03","EFMSK_09"}){
  auto p=frame(key+".MSK",0,true);
  check(p.w==800&&p.h==600,"mask size");
  printf("%s",key.c_str());
  for(int j=0;j<32;j++)printf(" %u",unsigned(p.rgba[(j*7919+120000)%480000]));
  puts("");
 }
}
