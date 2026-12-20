from pathlib import Path
import sys,re
refs={}
for row in Path(sys.argv[2]).read_text(encoding='utf-8-sig').splitlines():
 k,n,v=row.split();refs[k,n]=bytes.fromhex(v)
log=Path(sys.argv[1]).read_text(encoding='utf-8-sig')
assert 'FATAL' not in log and 'timeout' not in log
for clip in log.split('original MPEG1 ')[1:]:
 k=clip.split()[0]
 if 'movie end ' not in clip:continue
 n,a={'OP.DAT':(3998,6397284),'ED1.DAT':(4645,7440510),'ED2.DAT':(5995,9602195),'LOGO.MPG':(101,162432)}[k]
 assert f'movie end {k} decoded={n} presented={n} audioFrames={a} skip=0' in clip
 assert f'original decode frames={n} pcm={a} broken=0' in clip
 pixels=re.findall(r'pixels (\d+) ([a-f0-9]+)',clip)
 assert len(pixels)==3
 errors=[]
 for j,s in pixels:
  actual=bytes.fromhex(s)
  assert len(actual)==96
  errors.extend(abs(x-y) for x,y in zip(actual,refs[k,j]))
 print(k,'RGB differing components',sum(x!=0 for x in errors),'of',len(errors),'max delta',max(errors))
 print(' '.join(re.search(x,clip)[0] for x in ('heldPulls=[0-9]+','gapMaxMs=[0-9]+','starvationPolls=[0-9]+','emptyPulls=[0-9]+','meanMs=.*','elapsed=[0-9]+')))


if len(sys.argv)>3:
 rounds=int(sys.argv[3])
 assert log.count('original MPEG1 ')==4*rounds and log.count('movie end ')==4*rounds
 for i in range(1,rounds+1):
  part=log.split(f'cycle {i} start')[1].split(f'cycle {i} complete')[0]
  for k in ('LOGO.MPG','OP.DAT','ED1.DAT','ED2.DAT'):
   c=(log if rounds==1 else part).split('original MPEG1 '+k)[1].split('memory released')[0]
   for marker in ('emptyPulls=0','heldPulls=0','starvationPolls=0','remaining=0','broken=0','av clock=1'):
    if marker not in c:raise ValueError((i,k,marker))
  for m in ('resume HO_0201','resume MY_1201','resume EP_0101','sound LED_1036.OGG'):
   if m not in part:raise ValueError(m)
 print('complete rounds',rounds)

