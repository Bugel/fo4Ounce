import struct,zlib,sys,os
def rd(p):
    f=open(p,'rb');m,v,t,n,o=struct.unpack('<4sI4sIQ',f.read(24));assert t==b'GNRL'
    e=[struct.unpack('<I4sIIQIII',f.read(36)) for _ in range(n)];f.seek(o);r={}
    for x in e:
        l,=struct.unpack('<H',f.read(2));r[f.read(l).decode('latin1').replace('\\','/')]=x
    return f,r
def get(f,x):
    f.seek(x[4]);d=f.read(x[5] or x[6]);return zlib.decompress(d) if x[5] else d
if __name__=='__main__':
    f,r=rd(sys.argv[1])
    if len(sys.argv)==2: [print(x[6],n) for n,x in sorted(r.items())]
    else:
        for n in r:
            if n.lower().endswith(tuple(a.lower() for a in sys.argv[3:])):
                p=os.path.join(sys.argv[2],n);os.makedirs(os.path.dirname(p),exist_ok=True);open(p,'wb').write(get(f,r[n]));print(p)
