#include <switch.h>
#include <ctime>
#include <sys/stat.h>
#include "render.hpp"
#include "hit.hpp"
struct Progress{
 Word magic=0x314e5357,step=0,direct=0,n=0;
 Byte path[48]={};
 Word hash=0;
 Word sum()const{
  Word h=2166136261u;for(size_t i=0;i<offsetof(Progress,hash);i++)h=(h^((const Byte*)this)[i])*16777619u;
  return h;
 }
};
static VM vm;
static VM::Clears clears{};
static void readClears(){
 if(auto f=fopen(SAVE_FILE("/routes-v1.bin"),"rb")){
  if(fread(clears.data(),1,clears.size(),f)!=clears.size()||
    any_of(clears.begin(),clears.end(),[](Byte a){return a>1;}))clears.fill(0);
  fclose(f);
 }
}
static void mergeClears(){
 auto next=vm.clears();
 for(size_t i=0;i<next.size();i++)next[i]|=clears[i];
 if(next==clears)return;
 auto tmp=SAVE_FILE("/routes-v1.tmp"),path=SAVE_FILE("/routes-v1.bin");
 bool ok=false;
 if(auto f=fopen(tmp,"wb")){
  ok=fwrite(next.data(),1,next.size(),f)==next.size();ok=!fclose(f)&&ok;
  if(ok){
   auto backup=SAVE_FILE("/routes-v1.bak");remove(backup);
   bool existed=rename(path,backup)==0;
   ok=rename(tmp,path)==0;
   if(!ok&&existed)rename(backup,path);
   if(ok&&existed)remove(backup);
  }
 }
 if(ok)clears=next;else trace("route flags write failed");
}
static Progress progress;
static bool hidden=false;static bool inStory=false;
static int page=0,slot=0,mode=0,sel=0,titleSel=0,volume=44;
static string note;
#include "ui.hpp"
static int fileIndex(int i){
 int n=page*10+i;return i==10?10:n<10?n:n+1;
}
static string slotPath(int i){return SAVE_FILE("/slot")+to_string(fileIndex(i))+".bin";}
static bool readSlot(int i,Progress& p){
 auto f=fopen(slotPath(i).c_str(),"rb");if(!f)return false;
 bool ok=fread(&p,sizeof p,1,f)==1;fclose(f);
 return ok&&p.magic==0x314e5357&&p.hash==p.sum()&&p.n<=48&&p.step<100000&&p.direct<=2;
}
static void save(){
 progress.hash=progress.sum();auto path=slotPath(slot);
 scene(vm,sel,false);array<Word,94*70> thumb{};
 for(int j=0;j<70;j++)for(int x=0;x<94;x++)thumb[j*94+x]=canvas[j*600/70][x*800/94];
 auto f=fopen((path+".new").c_str(),"wb");if(!f){note="SAVE ERROR";return;}
 bool ok=fwrite(&progress,sizeof progress,1,f)==1;if(ok)ok=fwrite(thumb.data(),sizeof(thumb),1,f)==1;auto now=time(nullptr);char date[64]={};
 if(auto t=localtime(&now))strftime(date,sizeof date,"%Y\xa6\x7e%m\xa4\xeb%d\xa4\xe9  %H:%M",t);
 if(ok)ok=fwrite(date,1,sizeof date,f)==sizeof date&&fwrite(vm.chapter.data(),1,vm.chapter.size(),f)==vm.chapter.size();
 ok=!fclose(f)&&ok;
 if(ok){
  auto backup=path+".old";remove(backup.c_str());
  bool existed=rename(path.c_str(),backup.c_str())==0;
  ok=rename((path+".new").c_str(),path.c_str())==0;
  if(!ok&&existed)rename(backup.c_str(),path.c_str());
  if(ok&&existed)remove(backup.c_str());
 }
 note=ok?"SAVED":"SAVE ERROR";trace("%s %d step %d",note.c_str(),slot,progress.step);
}
static void restore(Progress p){
 VM m;m.start(p.direct);Word j=0;
 for(Word i=0;i<p.step;i++){
  if(m.choices.empty())m.next();
  else{check(j<p.n,"choice history");m.choose(p.path[j++]);}
 }
 p.n=j;vm=move(m);progress=p;sel=0;mode=1;hidden=false;
}
enum class Prompt{None,Title,Exit,Save,Load,Quick};
static Prompt prompt=Prompt::None;
static void redraw(Framebuffer &fb){
 memset(canvas,0,sizeof canvas);
 if(!mode){
  draw(vm.titleImage);if(vm.epilogue())draw(vm.titleImage,7);memcpy(clean,canvas,sizeof clean);draw(vm.titleImage,titleSel==6?8:titleSel+1);if(!vm.flags[1008]&&titleSel!=1&&upper(vm.titleImage)=="MAIN1GP")draw(vm.titleImage,9);
 }else if(mode==1){scene(vm,sel,hidden,reveal,tool);if(!hidden){if(tool>=0&&!vm.choices.empty()){for(int i=9;i<=16;i++)draw("WINBASE0",i,0,414);draw("WINBASE0",17+tool,0,414);}toolbar();}}
 else if(mode==2||mode==5){
  string art=mode==2?"LOAD":"SAVE";draw(art);draw(art,9+page);draw(art,29);
  auto &tab=pic(art,30);
  for(int j=0;j<24;j++)for(int x=pageLeft[page]-51;x<pageLeft[page]-51+58;x++)blend(51+x,35+j,tab.rgba[j*700+x]);
  for(int i:{1,3,5,7})if(i>=5||inStory)draw(art,i);
  for(int i=0;i<10;i++){
   int x=40+i/5*370,y=slotTop[i%5];
   string date="----\xa6\x7e--\xa4\xeb--\xa4\xe9  --:--";
   Progress p;
   if(readSlot(i,p)){
    for(int j=5;j<76;j++)for(int a=16;a<111;a++)blend(x+a,y+j,0xff483326);
    array<Word,94*70> thumb{};
    FILE *f=fopen(slotPath(i).c_str(),"rb");
    bool ok=f&&!fseek(f,sizeof(Progress),SEEK_SET)&&fread(thumb.data(),sizeof thumb,1,f)==1;
    char stamp[64]={},chapter[256]={};
    if(ok&&fread(stamp,1,sizeof stamp,f)==sizeof stamp){
     stamp[63]=0;date=stamp;size_t n=fread(chapter,1,255,f);chapter[n]=0;}
    if(f)fclose(f);
    if(ok){for(int j=0;j<70;j++)for(int a=0;a<94;a++)blend(x+16+a,y+5+j,thumb[j*94+a]);}
    label(x+115,y+16,*chapter?string(chapter):to_string(p.step+1),230,0x36221c,false,true);}
   label(x+115,y+59,date,225,0x36221c,false,true);
   if(slot==i)for(int j=0;j<80;j++)for(int a=0;a<349;a++)blend(x+a,y+j,0x383749c4);
  }
 }else if(mode==3)gallery();
 else if(mode==4)config();
 else if(mode==6)history();else if(mode>=7)extras();
 if(prompt!=Prompt::None){
  bar(140,225,520,150,0xff382b28);
  label(185,247,prompt==Prompt::Exit?"Exit game?":prompt==Prompt::Title?"Return to title?":prompt==Prompt::Save?"Overwrite save?":prompt==Prompt::Quick?"Load quick save?":"Load save?");
  label(185,315,"A   OK");label(440,315,"B   Cancel");
 }else if(!note.empty())label(14,8,note);
 display(&canvas[0][0]);
}
static void show(){
 trace("mode=%d %s pc=%d line=%d bg=%s layers=%s/%s/%s/%s voice=%s music=%s choices=%d",mode,vm.module.c_str(),vm.at,vm.id,vm.bg.key.c_str(),vm.sprites[0].key.c_str(),vm.sprites[1].key.c_str(),vm.sprites[2].key.c_str(),vm.sprites[3].key.c_str(),vm.voice.c_str(),vm.music.c_str(),int(vm.choices.size()));
 apply();if(mode==1&&animate&&runMode!=2)timeline();else{films();audio.sync(vm);}
 if(mode==1){album.mark(vm.seenArt);recordPage();timer();}
 animate=false;
}
static int lastTool=0;
static void title(){replay=false;activeTrack=-1;runMode=0;tool=-1;animate=false;allowFilm=false;inStory=false;vm.boot(clears);mode=sel=titleSel=0;hidden=false;show();}
static void loadGame(int i){
 Progress p;if(!readSlot(i,p)){note="NO DATA";return;}
 try{restore(p);}catch(const exception&){note="BAD DATA";return;}
 logbook.clear();tool=-1;inStory=true;animate=allowFilm=false;show();note="LOADED";
}
static void quickSave(){
 int old=slot;slot=10;save();slot=old;if(note=="SAVED")note="QUICK SAVED";
}
static void requestLoad(int i){
 Progress p;if(!readSlot(i,p)){note="NO DATA";return;}
 if(inStory||mode==1)prompt=i==10?Prompt::Quick:Prompt::Load;else loadGame(i);
}
static bool input(u64 k){
 note.clear();
 int dir=(k&HidNpadButton_Down)?1:(k&HidNpadButton_Up)?-1:0;
 bool a=k&HidNpadButton_A,b=k&HidNpadButton_B;
 int dx=!!(k&HidNpadButton_Right)-!!(k&HidNpadButton_Left);
 if(prompt!=Prompt::None){
  if(b){prompt=Prompt::None;return true;}
  if(!a)return true;
  auto action=prompt;prompt=Prompt::None;
  if(action==Prompt::Exit)return false;
  if(action==Prompt::Title){if(mode==4)options(true);title();}
  else if(action==Prompt::Save){save();if(note=="SAVED")mode=1;}
  else loadGame(action==Prompt::Quick?10:slot);
  return true;
 }
 if(!autoTick&&runMode){
  int was=runMode;runMode=0;reveal=vm.line.size();
  if(((a||b)&&tool<0)||(was==1&&(k&HidNpadButton_R))||(was==2&&(k&HidNpadButton_ZR)))return true;
 }
 if(k&HidNpadButton_Minus){
  if(!mode)prompt=Prompt::Exit;
  else if(inStory||mode==1)prompt=Prompt::Title;
  else{if(mode==4)options(true);title();}
  return true;
 }
 if(mode==1&&hidden){hidden=false;return true;}
 if(mode==4&&(k&HidNpadButton_Plus))b=true;
 if(mode==6&&(k&HidNpadButton_ZL))b=true;
 if(mode==1&&!replay){
  if(k&HidNpadButton_Plus){inStory=true;tool=-1;mode=4;return true;}
  if(k&HidNpadButton_ZL){tool=-1;mode=6;logIndex=max(0,int(logbook.size())-1);return true;}
  if(k&HidNpadButton_X){tool=-1;quickSave();return true;}
  if(k&HidNpadButton_Y){tool=-1;requestLoad(10);return true;}
  if(k&HidNpadButton_L){tool=tool>=0?-1:opt[9]?lastTool:0;reveal=vm.line.size();return true;}
  if(k&(HidNpadButton_R|HidNpadButton_ZR)){
   if(vm.choices.empty()){tool=-1;runMode=(k&HidNpadButton_R)?1:2;deadline=nowMs()+(runMode==1?1200:100);if(runMode==2)reveal=vm.line.size();}
   return true;
  }
 }
 if(mode==9){if(b||a)mode=4;return true;}
 if(mode==7||mode==8){
  if(b){mode=3;audio.bgm(vm.music);activeTrack=-1;return true;}
  if(mode==7){
   song=(song+27+dir+dx*14)%27;
   if(a){char key[16];snprintf(key,sizeof key,"MUSIC_%02d",song+1);audio.bgm(key);activeTrack=song;}
   if(k&HidNpadButton_X){audio.bgm("");activeTrack=-1;}
  }else{
   eventId=(eventId+20+dir*5+dx)%20;
   if(a){if(!eventFlags[eventId])note="LOCKED";
    else{audio.bgm("");vm=VM();vm.flags[995]=1;vm.flags[765]=eventId+1;vm.flags[3060+eventId]=eventFlags[20+eventId];
     vm.load("EVEXEC");vm.next();mode=1;replay=true;logbook.clear();show();}}
  }
  return true;
 }
 if(mode==3){
  if(album.variant<0&&(k&HidNpadButton_Y)){mode=7;return true;}
  if(album.variant<0&&(k&HidNpadButton_ZR)){mode=8;return true;}
  auto available=album.opened(album.cell);
  if(album.variant>=0){
   if(b)album.variant=-1;
   else {int n=available.size();album.variant=(album.variant+dx+dir+int(a)+n)%n;}
  }else if(b)title();
  else if(k&(HidNpadButton_L|HidNpadButton_R)){
   album.page=(album.page+(k&HidNpadButton_R?1:4))%5;album.cell=0;
  }else if(a){if(!available.empty())album.variant=0;else note="LOCKED";}
  else if(k&HidNpadButton_X){
   for(int i=1;i<=83;i++){int idx=(album.page*20+album.cell+1)%83;album.page=idx/20;album.cell=idx%20;if(!album.opened(album.cell).empty())break;}
  }else album.cell=(album.cell+dx+dir*5+album.count()*2)%album.count();
  trace("gallery page=%d cell=%d variant=%d unlocked=%d",album.page+1,album.cell+1,album.variant,int(album.unlocked.size()));
  return true;
 }
 if(mode==4){
  if(k&HidNpadButton_ZR){mode=9;return true;}
  if(b){options(true);if(inStory)mode=1;else title();return true;}
  if(k&HidNpadButton_X)opt=defaults;
  configRow=(configRow+15+dir)%15;
  auto &v=opt[configRow];int n=maxVal(configRow)+1;
  if(dx||a)v=(v+dx+int(a)+n)%n;apply();
  return true;
 }
 if(mode==6){
  if(b){mode=1;return true;}
  logIndex=clamp(logIndex-dir+4*dx,0,max(0,int(logbook.size())-1));
  if(a&&!logbook.empty())audio.effect(8,logbook[logIndex].voice);
  return true;
 }
 if(mode==1&&replay){
  if(b){title();mode=8;}
  else if(a||dx>0){if(reveal<int(vm.line.size()))reveal=vm.line.size();else{vm.next();if(vm.menu){title();mode=8;}else{animate=true;show();}}}
  return true;
 }
 if(mode==1&&tool>=0){
  if(b){tool=-1;return true;}
  tool=(tool+8+dir+dx)%8;if(!a)return true;
  int action=tool;lastTool=tool;tool=-1;inStory=true;
  trace("toolbar %d",action);
  if(action==0)requestLoad(10);
  if(action==1)quickSave();
  if(action==2||action==3)mode=action==2?2:5;
  if(action==4){mode=6;logIndex=max(0,int(logbook.size())-1);}
  if(action==5||action==6){if(!vm.choices.empty())return true;runMode=action-4;deadline=nowMs()+(runMode==1?1200:100);}
  if(action==7)mode=4;
  return true;
 }

 if(mode==1&&vm.choices.empty()&&(a||dx>0)&&reveal<(int)vm.line.size()){reveal=vm.line.size();return true;}
 if(!mode){
  if(k&HidNpadButton_Y){loadGame(10);return true;} if(k&HidNpadButton_X){Cinema::play("OP.DAT");audio.sync(vm);return true;}
  if(dir){int items=vm.epilogue()?7:6;titleSel=(titleSel+dir+items)%items;audio.effect(9,"CLICK1");}
  if(a){
   if(titleSel==5){prompt=Prompt::Exit;return true;}
   if(titleSel<2||titleSel==6){logbook.clear();animate=true;progress={};inStory=true;progress.direct=titleSel==6?2:titleSel;audio.bgm("");vm.start(progress.direct);mode=1;sel=0;show();}
   else {mode=titleSel;inStory=false;album.variant=-1;trace("menu %d",mode);}
  }
 }else if(mode==1&&dir&&vm.choices.empty()){inStory=true;mode=dir<0?5:2;}
 else if(mode==2||mode==5){
  if(mode!=1&&b){if(inStory)mode=1;else title();return true;}
  if(k&(HidNpadButton_L|HidNpadButton_R))page=(page+((k&HidNpadButton_R)?1:9))%10;
  slot=((slot/5+int(dx!=0))%2)*5+(slot%5+5+dir)%5;
  if(a&&mode==5){
   auto f=fopen(slotPath(slot).c_str(),"rb");
   if(f){fclose(f);prompt=Prompt::Save;}
   else{save();if(note=="SAVED")mode=1;}
  }else if(a)requestLoad(slot);
 }
 else if(b)hidden=!hidden;
 else if(k&HidNpadButton_Left){if(progress.step){progress.step--;restore(progress);if(!logbook.empty())logbook.pop_back();show();}}
 else if(!vm.choices.empty()){
  int n=vm.choices.size();sel=(sel+n+dir)%n;
  if(a){check(progress.n<48,"route limit");animate=allowFilm=true;vm.choose(sel);mergeClears();progress.path[progress.n++]=sel;progress.step++;sel=0;show();}
 }else if(a||dx>0){
  animate=allowFilm=runMode!=2;
  vm.next();progress.step++;mergeClears();syncEvents();album.mark(vm.seenArt);
  if(vm.menu){films();title();return true;}
  if(!vm.choices.empty())runMode=0;
  show();
 }
 return true;
}
#include "controls_test.hpp"
int main(){
 fsdevMountSdmc();mkdir("sdmc:/switch",0777);mkdir(ROOT,0777);
 if(auto f=fopen(ROOT "controls.once","rb")){fclose(f);remove(ROOT "controls.once");controlsTest=true;}
 mkdir(SAVE_FILE(""),0777);
 trace("BOOT 0.7.3");
#ifdef WILL_ROMFS
 if(R_FAILED(romfsInit())){trace("FATAL romfs mount");return 1;}
 trace("ROMFS mounted");
#endif
 Framebuffer fb{};
 if(R_FAILED(framebufferCreate(&fb,nwindowGetDefault(),1280,720,PIXEL_FORMAT_RGBA_8888,2))||R_FAILED(framebufferMakeLinear(&fb)))return 1;
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);PadState pad;padInitializeDefault(&pad);
 try{
  mountARC();trace("assets %d",int(db.size()));
  check(TTF_Init()==0,"ttf init");font=TTF_OpenFont(db.at("DFHEI.TTF").path.c_str(),24);tiny=TTF_OpenFont(db.at("DFHEI.TTF").path.c_str(),14);check(font&&tiny,"font");
  hidInitializeTouchScreen();hidInitializeMouse();screen=&fb;controller=&pad;audio.init();options(false);
  trace("gallery steps=%d",album.parse());album.load();
  if(auto f=fopen(SAVE_FILE("/read-v1.bin"),"rb")){Word h;while(fread(&h,4,1,f)==1)readLines.insert(h);fclose(f);}
  if(FILE*f=fopen(SAVE_FILE("/events.bin"),"rb")){if(fread(eventFlags.data(),sizeof eventFlags,1,f)!=1)eventFlags.fill(0);fclose(f);}
  readClears();vm.boot(clears);
  if(controlsTest){runControls(fb);trace("CONTROLS PASS");}
  // One-shot local playback test; leaves route and gallery state alone.
  if(auto f=fopen(ROOT "check-ed.once","rb")){
   int first=fgetc(f);fclose(f);remove(ROOT "check-ed.once");
   frameAudit=first=='7';
   int rounds=frameAudit?3:first=='6'?3:1;
   if(frameAudit)first='5';
   if(first=='6')first='5';
   if(first=='3'||first=='4'||first=='5'){
    if(first=='5'&&rounds==1)Cinema::play("LOGO.MPG");
    if(first=='4'){Cinema::play("LOGO.MPG");Cinema::play("OP.DAT");}
    for(int pass=1;pass<=rounds;pass++){
    auditPass=pass;trace("cycle %d start",pass);
    if(rounds>1)Cinema::play("LOGO.MPG");
    // Exercise original script boundaries without recording saves, unlocks or read flags.
    for(string name:{"HO_0101","MY_1106","EP_0101"}){
     if(frameAudit&&pass<3&&name!="HO_0101")continue;
     if(name=="HO_0101"&&first!='5')continue;
     vm=VM();vm.load(name);
     string expected=name=="HO_0101"?"OP.DAT":name=="EP_0101"?"ED2.DAT":"ED1.DAT";
     for(int i=0;i<5000&&!vm.menu&&vm.choices.empty();i++){
      VM before;before.bg=vm.bg;before.sprites=vm.sprites;before.insert=vm.insert;
      before.music=vm.music;
      vm.next();
      if(find(vm.clips.begin(),vm.clips.end(),expected)==vm.clips.end())continue;
      trace("script-boundary %s step=%d video=%s",name.c_str(),i,expected.c_str());
      scene(before,0,true);display(&canvas[0][0]);audio.bgm(before.music);
      apply();audio.anticipate(vm.voice);timeline();
      scene(vm,0,false);display(&canvas[0][0]);
      trace("resume %s line=%d bg=%s voice=%s",vm.module.c_str(),vm.id,vm.bg.key.c_str(),vm.voice.c_str());
      svcSleepThread(2500000000LL);
      auto deadlineMs=nowMs()+30000;
      while(audio.on&&Mix_Playing(8)&&nowMs()<deadlineMs)svcSleepThread(20000000);
      if(audio.on&&Mix_Playing(8)){trace("voice timeout");Mix_HaltChannel(8);}
      break;
     }
    }
    vm.boot(clears);vm.clips.clear();
    Cinema::memory("cycle-end");trace("cycle %d complete",pass);
    }

   }else if(first=='1'||first=='2'){
    vm.clips.clear();if(first=='1')vm.clips.push_back("ED1.DAT");
    vm.clips.push_back("ED2.DAT");trace("ending playback check %c",first);
   }
  }
  allowFilm=true;show();redraw(fb);Cinema::memory("title");
  while(appletMainLoop()){
   padUpdate(&pad);auto k=padGetButtonsDown(&pad);
   if(k&HidNpadButton_StickLUp)k|=HidNpadButton_Up;
   if(k&HidNpadButton_StickLDown)k|=HidNpadButton_Down;
   if(k&HidNpadButton_StickLLeft)k|=HidNpadButton_Left;
   if(k&HidNpadButton_StickLRight)k|=HidNpadButton_Right;
   {
    HidTouchScreenState t{};static bool held=false;
    bool touch=hidGetTouchScreenStates(&t,1)&&t.count;
    HidMouseState mouse[17]{};static u64 mouseStamp=0;
    size_t mc=hidGetMouseStates(mouse,17);
    for(size_t m=0;!touch&&m<mc&&mouse[m].sampling_number>mouseStamp;m++){
     if(mouse[m].buttons&HidMouseButton_Left){touch=true;t.touches[0].x=mouse[m].x;t.touches[0].y=mouse[m].y;}
     else if(mouse[m].buttons&HidMouseButton_Right)k=HidNpadButton_B;
    }
    if(mc)mouseStamp=mouse[0].sampling_number;
    if(touch&&!held){int x=(int(t.touches[0].x)-(wide?0:160))*800/(wide?1280:960);
     int y=t.touches[0].y*600/720;trace("pointer %d %d mode %d",x,y,mode);
     if(x<0||x>=800||y<0||y>=600){}else if(prompt!=Prompt::None){if(y>=300&&y<375&&x>=140&&x<660)k=x<400?HidNpadButton_A:HidNpadButton_B;}
     else if(hidden)k=HidNpadButton_B;
     else if(mode==0){
      int j=titleAt([](int id)->const Picture&{return pic(vm.titleImage,id);},vm.epilogue(),x,y);
      if(j>=0){titleSel=j;k=HidNpadButton_A;}
     }
     else if(mode==3){
      if(album.variant>=0)k=y>530?HidNpadButton_B:HidNpadButton_A;
      else if(y>530){if(x>650)k=HidNpadButton_B;else if(x<110)k=HidNpadButton_Y;else if(x<206)k=HidNpadButton_ZR;else if(x>=309&&x<494){album.page=(x-309)/37;album.cell=0;k=HidNpadButton_Y;}}
      else if(x>=39&&y>=51&&x<766&&y<500){int c=(x-39)/148+5*((y-51)/118);if(c<album.count()){album.cell=c;k=HidNpadButton_A;}}
     }else if(mode==7||mode==8){
      if(y>=530){
       if(x>=669)k=HidNpadButton_B;
       else if(x<110&&mode==8){mode=7;k=HidNpadButton_Y;}
       else if(x>=110&&x<205&&mode==7){mode=8;k=HidNpadButton_Y;}
       else if(x>=300&&x<430&&mode==7){
        if(x>=345&&x<380)k=HidNpadButton_X;
        else{song=(song+(x<345?26:1))%27;k=HidNpadButton_A;}
       }else k=HidNpadButton_B;
      }
      else if(mode==7){song=clamp((y-32)/35+(x>=410?14:0),0,26);k=HidNpadButton_A;}
      else{eventId=clamp((y-51)/118*5+(x-39)/148,0,19);k=HidNpadButton_A;}
     }else if(mode==9)k=HidNpadButton_B;
     else if(mode==4){
      if(y>=539){if(x>=670){k=HidNpadButton_B;}else if(x<133)k=HidNpadButton_X;else if(x<250)k=HidNpadButton_ZR;else if(x>=555&&x<670)k=HidNpadButton_Minus;else k=HidNpadButton_B;}
      else{
       int rows[]={43,76,128,161,192,303,333,363,393,451,484};
       for(int i=0;i<=10;i++)if(y>=rows[i]&&y<rows[i]+29){
        int j=(i>=5&&i<=8&&x>=370)?i+6:i;configRow=j;
        int left=i==4?253:j>=11?368:i<4?267:i<9?169:378;
        int step=i==4?45:j>=11?36:i==2?98:i>=5&&i<=8?96:127;
        opt[j]=clamp((x-left)/step,0,maxVal(j));k=HidNpadButton_Y;
       }
      }
     }else if(mode==2||mode==5){
      if(y>=545&&y<576){if(x>=670&&x<782)k=HidNpadButton_B;else if(x>=555&&x<667)k=HidNpadButton_Minus;else if(x>=292&&x<404&&inStory){mode=mode==2?5:2;k=HidNpadButton_Y;}else if(x>=440&&x<552&&inStory)k=HidNpadButton_B;}
      else if(pageHit(x,y)>=0){page=pageHit(x,y);k=HidNpadButton_Y;}
      else if(slotHit(x,y)>=0){slot=slotHit(x,y);k=HidNpadButton_A;}
     }else if(mode==6){
      if(x>=729&&x<766&&y>=191&&y<=411){
       int arrow=(y-191)/56;
       k=arrow==0?HidNpadButton_Left:arrow==1?HidNpadButton_Down:arrow==2?HidNpadButton_Up:HidNpadButton_Right;
      }else if(x>=45&&x<715&&y>=46&&y<558){
       logIndex=max(0,logIndex-clamp((581-y)/165,0,2));k=HidNpadButton_A;
      }else k=HidNpadButton_B;
     }
     else if(!vm.choices.empty()){int c=y-300+int(vm.choices.size())*32;if(x>=14&&x<786&&c>=0&&c<int(vm.choices.size())*64){sel=c/64;k=HidNpadButton_A;}}
     else if(t.touches[0].y>=690){
      int j=toolAt([](int id)->const Picture&{return pic("WINBASE0",id);},x);
      if(j>=0){tool=j;k=HidNpadButton_A;}
     }
     else k=HidNpadButton_A;
    }held=touch;
   }
   autoTick=false;
   if(!k){
    if(prompt==Prompt::None&&tick()){redraw(fb);continue;}
    if(mode==1&&runMode&&vm.choices.empty()&&nowMs()>=deadline&&reveal>=int(vm.line.size())&&(runMode==2||!Mix_Playing(8))){autoTick=true;k=HidNpadButton_A;}
    else{svcSleepThread(4000000);continue;}
   }
   try{if(!input(k))break;redraw(fb);}
   catch(exception &e){trace("STOP %s @%d %s",vm.module.c_str(),vm.at,e.what());title();note="SCRIPT STOP";redraw(fb);}
  }
 }catch(exception &e){trace("FATAL %s @%d %s %s",vm.module.c_str(),vm.at,e.what(),SDL_GetError());}
 if(tiny)TTF_CloseFont(tiny);if(font){TTF_CloseFont(font);}TTF_Quit();audio.close();framebufferClose(&fb);
#ifdef WILL_ROMFS
 romfsExit();
#endif
 return 0;
}



