import struct,sys
from swf import load,tags
from font import Bits
def mat(r):
    a=d=1;b=c=0
    if r.u(1): n=r.u(5);a=r.i(n)/65536;d=r.i(n)/65536
    if r.u(1): n=r.u(5);b=r.i(n)/65536;c=r.i(n)/65536
    n=r.u(5);x=r.i(n)/20;y=r.i(n)/20
    r.p=(r.p+7)&~7
    return a,d,b,c,x,y
def po(t,b):
    if t==26: f=b[0];g=0;o=1
    else: f=b[0];g=b[1];o=2
    dep,=struct.unpack_from('<H',b,o);o+=2;cls=None
    if t==70 and g&8: e=b.index(0,o);cls=b[o:e];o=e+1
    cid=None
    if f&2: cid,=struct.unpack_from('<H',b,o);o+=2
    m=None
    if f&4: r=Bits(b);r.p=o*8;m=mat(r);o=r.p>>3
    if f&8:
        r=Bits(b);r.p=o*8;ha,hm=r.u(1),r.u(1);n=r.u(4);r.p+=n*4*(ha+hm);o=(r.p+7)>>3
    if f&16:o+=2
    nm=None;no=None
    if f&32:e=b.index(0,o);nm=b[o:e].decode();no=o
    return dict(move=f&1,depth=dep,id=cid,m=m,name=nm,no=no,cls=cls)
def sub(b):
    o=4
    while o<len(b):
        h,=struct.unpack_from('<H',b,o);s=o;o+=2;t,l=h>>6,h&63
        if l==63:l,=struct.unpack_from('<I',b,o);o+=4
        yield t,b[o:o+l],o;o+=l
        if t==0:break
if __name__=='__main__':
    d=load(sys.argv[1]);want=sys.argv[2:]
    cl={}
    for t,b,_ in tags(d):
        if t==76:
            o=2
            for _ in range(struct.unpack_from('<H',b)[0]): i,=struct.unpack_from('<H',b,o);e=b.index(0,o+2);cl[i]=b[o+2:e].decode();o=e+1
    print(cl)
    for t,b,_ in tags(d):
        if t==39:
            i=struct.unpack_from('<H',b)[0];fr=1
            print('sprite',i,cl.get(i,''),'frames',struct.unpack_from('<H',b,2)[0])
            for t2,b2,_ in sub(b):
                if t2==1:fr+=1
                if t2 in(26,70):
                    p=po(t2,b2)
                    if fr==1 or p['name']: print('   f%d'%fr,t2,{k:v for k,v in p.items() if v is not None})
                if t2==43: print('   f%d label'%fr,b2)
        elif t in(26,70): print('root',po(t,b))
        elif t==37: print('text',struct.unpack_from('<H',b)[0],b[-60:])
