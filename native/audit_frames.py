"""Read mode 7 traces. Compare original movies at 32 RGB positions on every frame."""
from pathlib import Path
import struct,sys,subprocess as sp,statistics
sd,root=map(Path,sys.argv[1:3])
for key in ['LOGO.MPG','OP.DAT','ED1.DAT','ED2.DAT']:
 _,w,h,num,den,count,a,size=struct.unpack('<8I',(sd/'original'/(key+'.idx')).read_bytes())
 paths=sorted(root.glob('audit72-*-'+key+'.bin'))
 assert len(paths)==(3 if key in ['OP.DAT','LOGO.MPG'] else 1)
 runs=[list(struct.iter_unpack('<36I',p.read_bytes())) for p in paths]
 for p,rows in zip(paths,runs):
  assert len(rows)==count and all(row[0]==i for i,row in enumerate(rows))
  gaps=sorted(b[1]-a[1] for a,b in zip(rows,rows[1:]))
  print(p.name,count,'interval p99/max',gaps[len(gaps)*99//100],max(gaps),'over50',sum(x>50 for x in gaps),'submitMax',max(r[3]-r[1] for r in rows),flush=True)
 cmd=[sys.argv[3],'-nostdin','-v','error','-i',sd/'game'/key,'-an','-pix_fmt','rgba','-fps_mode','passthrough','-f','rawvideo','-']
 pos=[4*((j*7919+w*h//4)%(w*h)) for j in range(32)]
 hist=[0]*256
 with sp.Popen(cmd,stdout=sp.PIPE) as proc:
  for i in range(count):
   buf=proc.stdout.read(w*h*4)
   assert len(buf)==w*h*4
   rgb=runs[0][i][4:]
   assert all(run[i][4:]==rgb for run in runs)
   for offset,col in zip(pos,rgb):
    for c in range(3):hist[abs(buf[offset+c]-((col>>(8*c))&255))]+=1
  assert not proc.stdout.read(1) and proc.wait()==0
 print(key,'RGB delta histogram',[(i,n) for i,n in enumerate(hist) if n],flush=True)
refs={l.split()[0]:list(map(int,l.split()[1:])) for l in (root.parent/"will-072-maskref.log").read_text(encoding="utf-8-sig").splitlines() if l.startswith("EFMSK_")}
files=list(root.glob('mask72-*.bin'))
assert len(files)==12
for path in sorted(files):
 data=list(struct.iter_unpack('<129I',path.read_bytes()))
 assert data and [r[0] for r in data]==sorted(r[0] for r in data)
 for row in data:
  for j in range(1,129,4):
   mask,old,new,res=row[j:j+4]
   assert mask==refs[path.stem.split("-")[-1]][j//4]
   a=max(0,min(256,2*row[0]-mask))
   for shift in (0,8,16):
    assert ((res>>shift)&255)==(((old>>shift)&255)*(256-a)+((new>>shift)&255)*a)//256
 print(path.name,len(data),'frames blend OK')

