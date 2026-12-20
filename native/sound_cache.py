"""Optional local PCM cache for large SE entries. Run with root and ffmpeg executable."""
from pathlib import Path
import struct,sys,subprocess,re
root=Path(sys.argv[1])
dst=root/'pcm'
dst.mkdir(exist_ok=True)
src=(root/'game'/'Se.arc').read_bytes()
for i in range(struct.unpack_from('<I',src)[0]):
 ext,n,pos=struct.unpack_from('<4sII',src,4+i*12)
 if ext.rstrip(b'\0').upper()!=b'OGG':continue
 for j in range(n):
  name,size,start=struct.unpack_from('<9sII',src,pos+17*j)
  if size<90000:continue
  key=name.rstrip(b'\0').decode('ascii').upper()
  if not re.fullmatch('HSE_[0-9]+',key):continue
  path=dst/f'{key}.OGG.{size}.wav'
  if path.exists():continue
  tmp=path.with_suffix('.part')
  subprocess.run([sys.argv[2],'-v','error','-y','-i','pipe:0','-ar','48000','-ac','2','-f','wav',tmp],input=src[start:start+size],check=True)
  tmp.replace(path)
print(len(list(dst.glob('*.wav'))))
