#pragma once
static void runControls(Framebuffer &fb){
 trace("CONTROLS BEGIN");
 #define PRESS(key) press(HidNpadButton_##key,#key)
 auto press=[&](u64 key,const char *name){
  autoTick=false;check(input(key),"unexpected exit");redraw(fb);
  trace("key %s mode=%d prompt=%d run=%d step=%u choices=%d",name,mode,int(prompt),runMode,progress.step,int(vm.choices.size()));
 };
 Progress previous;
 if(readSlot(10,previous)&&previous.n==1){
  PRESS(Down);PRESS(Down);PRESS(A);check(mode==2,"title load");
  page=9;slot=9;PRESS(A);check(mode==1&&progress.step==0,"restart manual");
  PRESS(Y);PRESS(A);check(progress.n==1&&progress.path[0]==1,"restart quick");
  trace("PERSIST PASS %s pc=%d",vm.module.c_str(),vm.at);title();
 }
 opt=defaults;apply();page=slot=0;
 PRESS(A);check(mode==1,"start");
 auto first=vm.at;
 PRESS(B);check(hidden,"hide");PRESS(A);check(!hidden&&vm.at==first,"unhide");
 PRESS(Plus);check(mode==4,"settings");PRESS(Right);PRESS(Plus);
 check(mode==1&&opt[0]==1,"settings return");opt=defaults;options(false);check(opt[0]==1,"settings persist");opt=defaults;apply();
 PRESS(Up);PRESS(L);PRESS(Left);PRESS(Up);
 check(mode==5&&page==9&&slot==9&&fileIndex(9)==100&&fileIndex(10)==10,"last slot");
 PRESS(A);if(prompt!=Prompt::None){PRESS(A);}
 check(mode==1&&note=="SAVED","manual save");
 PRESS(Up);PRESS(A);check(prompt==Prompt::Save,"confirm overwrite");PRESS(B);PRESS(B);
 PRESS(X);check(note=="QUICK SAVED","quick save");
 PRESS(R);check(runMode==1,"auto");PRESS(R);check(!runMode,"stop auto");
 PRESS(ZR);check(runMode==2,"skip");PRESS(B);check(!runMode&&!hidden,"cancel skip");
 PRESS(A);check(progress.step==1,"advance");
 PRESS(ZL);check(mode==6,"history");PRESS(Up);PRESS(A);PRESS(ZL);
 PRESS(L);check(tool>=0,"toolbar");PRESS(Right);PRESS(L);check(tool<0,"toolbar return");
 PRESS(Y);PRESS(B);check(progress.step==1,"cancel load");PRESS(Y);PRESS(A);check(vm.at==first&&progress.step==0,"quick load");
 PRESS(Minus);PRESS(B);check(mode==1,"cancel title");
 for(int i=0;vm.choices.empty()&&!vm.menu&&i<5000;i++){vm.next();progress.step++;}
 check(vm.choices.size()==2,"first choice");show();redraw(fb);
 PRESS(R);PRESS(ZR);check(!runMode,"choice stop");
 PRESS(Down);check(sel==1,"select");PRESS(A);check(progress.n==1&&progress.path[0]==1,"branch");
 auto at=vm.at;auto name=vm.module;auto line=vm.line;
 PRESS(X);PRESS(Left);check(vm.choices.size()==2&&!progress.n,"rewind");
 PRESS(Down);PRESS(A);check(progress.n==1&&progress.path[0]==1,"reselect");
 PRESS(Down);PRESS(A);check(prompt==Prompt::Load,"manual confirm");PRESS(A);check(vm.at==first&&!progress.step,"manual load");
 PRESS(Y);PRESS(A);check(vm.at==at&&vm.module==name&&vm.line==line&&progress.n==1,"branch restore");
 trace("BRANCH PASS %s pc=%d",name.c_str(),at);
 int n=0;
 while(!vm.menu&&n++<30000){
  if(vm.choices.empty())vm.next();else vm.choose(0);
 }
 check(vm.menu,"route finish");trace("ROUTE PASS steps=%d title=%s",n,vm.titleImage.c_str());
 title();PRESS(Down);PRESS(Down);PRESS(Down);PRESS(A);check(mode==3,"gallery");PRESS(Y);check(mode==7,"music");PRESS(B);PRESS(ZR);check(mode==8,"events");PRESS(B);PRESS(B);
 PRESS(Minus);check(prompt==Prompt::Exit,"exit guard");PRESS(B);check(!mode,"title return");
 #undef PRESS
}
