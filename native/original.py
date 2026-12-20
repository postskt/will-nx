"""Generate tiny source descriptors from original video and audio, or verified old cache headers."""
import sys,struct,pathlib,subprocess
root=pathlib.Path(sys.argv[1]);dest=root/'original';dest.mkdir(exist_ok=True)
for name in ('OP.DAT','ED1.DAT','ED2.DAT','LOGO.MPG'):
 path=root/'game'/name
 if len(sys.argv)==2:
  old=root/('compact' if name=='LOGO.MPG' else 'fine')/(name+'.idx')
  magic,w,h,num,den,n,a,size=struct.unpack('<8I',old.read_bytes()[:32])
  assert size==path.stat().st_size
 else:
  size=path.stat().st_size
  w,h=(640,480) if name=='LOGO.MPG' else (800,600)
  num,den=(30,1) if name=='OP.DAT' else (30000,1001)
  cmd=[sys.argv[2],'-nostdin','-v','error','-i',path]
  n=sum(1 for line in subprocess.check_output(cmd+['-an','-c:v','copy','-f','framecrc','-']).splitlines() if not line.startswith(b'#'))
  a=len(subprocess.check_output(cmd+['-vn','-ar','48000','-ac','2','-f','s16le','-']))//4
 assert abs(n*den/num-a/48000)<.16
 print(name,n,a,size)
 (dest/(name+'.idx')).write_bytes(struct.pack('<8I',0x39444857,w,h,num,den,n,a,size))
