#pragma once
// Bounds measured from both LOAD and SAVE WIP masks. Ignore transparent gutters.
static constexpr int pageLeft[]={51,122,193,265,336,407,478,550,621,692};
static constexpr int slotTop[]={73,164,255,345,436};
static int pageHit(int x,int y){
 if(y>=35&&y<59)for(int i=0;i<10;i++)if(x>=pageLeft[i]&&x<pageLeft[i]+58)return i;
 return -1;
}
static int slotHit(int x,int y){
 int col=x>=40&&x<390?0:x>=410&&x<760?5:-1;
 if(col>=0)for(int i=0;i<5;i++)if(y>=slotTop[i]&&y<slotTop[i]+80)return col+i;
 return -1;
}
// Use the original WIP selection sprites for the horizontal and vertical bounds.
template<class Lookup>
static int titleAt(Lookup lookup,bool ep,int x,int y){
 for(int j=0;j<(ep?7:6);j++){
  const auto &r=lookup(j==6?8:j+1);
  if(x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h)return j;
 }
 return -1;
}
template<class Lookup>
static int toolAt(Lookup lookup,int x){
 for(int j=0;j<8;j++){
  const auto &r=lookup(9+j);
  if(x>=r.x&&x<r.x+r.w)return j;
 }
 return -1;
}
