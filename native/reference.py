"""Compare sparse displayed RGB samples to host decoding without retaining decoded frames."""
from pathlib import Path
import sys,subprocess as sp,struct,re
root=Path(sys.argv[1])
for k in ('LOGO.MPG','OP.DAT','ED1.DAT','ED2.DAT'):
 _,w,h,num,den,n,a,size=struct.unpack('<8I',(root/'original'/(k+'.idx')).read_bytes())
 cmd=[sys.argv[2],'-nostdin','-v','error','-i',root/'game'/k,'-vf',f'select=eq(n\\,0)+eq(n\\,{n//2})+eq(n\\,{n-1})','-an','-pix_fmt','rgba','-fps_mode','passthrough','-f','rawvideo','-']
 data=sp.check_output(cmd)
 assert len(data)==w*h*12
 for i,m in enumerate((0,n//2,n-1)):
  values=''.join('%06x'%(struct.unpack_from('<I',data,4*(w*h*i+(j*7919+w*h//4)%(w*h)))[0]&0xffffff) for j in range(32))
  print(k,m,values,flush=True)
