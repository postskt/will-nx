#include "vm.hpp"
#include "hit.hpp"
int main(){
 mountARC();
 int errors=0;
 for(string k:{"LOAD","SAVE"})for(int i=9;i<=31;i++){
  auto p=picture(k,i);
  vector<bool> rows(600),cols(800);
  for(int y=0;y<p.h;y++)for(int x=0;x<p.w;x++)
   if(p.rgba[y*p.w+x]>>24)rows.at(p.y+y)=cols.at(p.x+x)=true;
  int bad=0;
  for(int y=0;y<600;y++)for(int x=0;x<800;x++){
   bool hit=(i>=29?pageHit(x,y):slotHit(x,y))>=0;
   bad+=hit!=(rows[y]&&cols[x]);
  }
  printf("%s %d bounds mismatches %d\n",k.c_str(),i,bad);
  errors+=bad;
 }
 for(int i=0;i<10;i++){
  errors+=pageHit(pageLeft[i]+57,58)!=i;
  errors+=slotHit((i>=5?410:40)+349,slotTop[i%5]+79)!=i;
 }
 return errors!=0;
}
