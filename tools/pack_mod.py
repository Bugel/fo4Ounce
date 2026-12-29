# pack.py <folder with Data's loose files> <out.ba2>: loose files of a mod as "<plugin name> - Main.ba2", stored uncompressed. The game (sResourceDataDirsFinal=STRINGS\) does not look at loose files, but opens this with the plugin.
import struct,sys,os,zlib
def crc(b):
    c=0
    for x in b: c=(c>>8)^T[(c^x)&255]
    return c
T=[]
for i in range(256):
    c=i
    for _ in range(8): c=(c>>1)^(0xEDB88320 if c&1 else 0)
    T.append(c)
def pack(files,out):
    n=len(files); off=24+36*n; ent=b''; dat=[]; 
    for name,path in files:
        d=open(path,'rb').read(); s=name.replace('/','\\'); dr,base=s.lower().rsplit('\\',1); stem,ext=base.rsplit('.',1)
        ent+=struct.pack('<I4sIIQIII',crc(stem.encode()),ext.encode()[:4].ljust(4,b'\0'),crc(dr.encode()),0x100100,off,0,len(d),0xBAADF00D); dat.append(d); off+=len(d)
    with open(out,'wb') as f:
        f.write(struct.pack('<4sI4sIQ',b'BTDX',1,b'GNRL',n,off)+ent)
        for d in dat: f.write(d)
        for name,_ in files: b=name.replace('/','\\').encode(); f.write(struct.pack('<H',len(b))+b)
if __name__=='__main__':
    root,out=sys.argv[1:3]; fs=[]
    for r,_,x in os.walk(root):
        for k in x:
            if not k.lower().endswith(('.esp','.esm','.esl','.ba2','.txt')): p=os.path.join(r,k); fs.append((os.path.relpath(p,root),p))
    fs.sort(key=lambda a:a[0].lower()); assert fs; pack(fs,out); print(out,len(fs),os.path.getsize(out))
