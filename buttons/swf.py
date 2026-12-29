import struct,zlib,sys
def load(p):
    d=open(p,'rb').read()
    if d[:3] in(b'CWS',b'CFX'): d=d[:8]+zlib.decompress(d[8:])
    return d
def tags(d):
    n=d[8]>>3; o=8+(5+4*n+7)//8+4
    while o<len(d):
        h,=struct.unpack_from('<H',d,o); s=o; o+=2; t,l=h>>6,h&63
        if l==63: l,=struct.unpack_from('<I',d,o); o+=4
        yield t,d[o:o+l],s; o+=l
        if t==0: break
if __name__=='__main__':
    import collections,re
    for p in sys.argv[1:]:
        d=load(p); c=collections.Counter(t for t,_,_ in tags(d)); print(p.split('/')[-1],d[:4],len(d),dict(c))
        for t,b,_ in tags(d):
            if t==75: n=b[4]; print('   font3 id',struct.unpack_from('<H',b)[0],'flags',hex(b[2]),b[5:5+n],'glyphs',struct.unpack_from('<H',b,5+n)[0])
            if t in(1000,1001,1002,1003,1004,1005,1009): print('   gfx',t,len(b),b[:60])
            if t==56: print('   exports',b[:200])
