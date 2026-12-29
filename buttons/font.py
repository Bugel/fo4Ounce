import struct,sys
from swf import load,tags
class Bits:
    def __init__(s,b): s.b=b; s.p=0
    def u(s,n):
        v=0
        for _ in range(n): v=v<<1|(s.b[s.p>>3]>>(7-(s.p&7))&1); s.p+=1
        return v
    def i(s,n):
        v=s.u(n); return v-(1<<n) if n and v>>(n-1) else v
def font(b):
    fid,=struct.unpack_from('<H',b); fl=b[2]; n=b[4]; name=b[5:5+n]; o=5+n; ng,=struct.unpack_from('<H',b,o); o+=2; w=4 if fl&8 else 2; f='<I' if fl&8 else '<H'; base=o
    off=[struct.unpack_from(f,b,o+i*w)[0] for i in range(ng+1)]; cs=base+off[ng]
    codes=struct.unpack_from('<%dH'%ng,b,cs) ; o=cs+2*ng; lay=None
    if fl&0x80:
        a,d,l=struct.unpack_from('<HHh',b,o); adv=struct.unpack_from('<%dh'%ng,b,o+6); lay=(a,d,l,adv,b[o+6+2*ng:])
    return dict(id=fid,flags=fl,lang=b[3],name=name,shapes=[b[base+off[i]:base+off[i+1]] for i in range(ng)],codes=codes,layout=lay)
def paths(s):
    r=Bits(s); nf,nl=r.u(4),r.u(4); x=y=0; out=[]; cur=None
    while 1:
        if r.u(1)==0:
            fl=r.u(5)
            if fl==0: break
            if fl&1: n=r.u(5); x=r.i(n); y=r.i(n); cur=[(x,y)]; out.append(cur)
            if fl&2: r.u(nf)
            if fl&4: r.u(nf)
            if fl&8: r.u(nl)
        elif r.u(1):
            n=r.u(4)+2
            if r.u(1): x+=r.i(n); y+=r.i(n)
            elif r.u(1): y+=r.i(n)
            else: x+=r.i(n)
            cur.append((x,y))
        else:
            n=r.u(4)+2; cx=x+r.i(n); cy=y+r.i(n); ax=cx+r.i(n); ay=cy+r.i(n)
            for k in range(1,9): t=k/8; cur.append(((1-t)**2*x+2*t*(1-t)*cx+t*t*ax,(1-t)**2*y+2*t*(1-t)*cy+t*t*ay))
            x,y=ax,ay
    return out
def draw(s,size,ox=0,oy=0,k=None,W=None,H=None):
    from PIL import Image,ImageDraw,ImageChops
    a=Image.new('1',(W,H))
    for p in paths(s):
        if len(p)<3: continue
        m=Image.new('1',(W,H)); ImageDraw.Draw(m).polygon([(ox+x*k,oy+y*k) for x,y in p],fill=1); a=ImageChops.logical_xor(a,m)
    return a
if __name__=='__main__':
    from PIL import Image,ImageDraw
    d=load(sys.argv[1])
    for t,b,_ in tags(d):
        if t==75:
            f=font(b)
            if b'Controller' not in f['name']: continue
            print(f['id'],f['name'],hex(f['flags']),f['layout'][:3]); C=9; cw,ch=190,170; im=Image.new('RGB',(C*cw,((len(f['codes'])+C-1)//C)*ch),'#224')
            dr=ImageDraw.Draw(im)
            for i,(c,s) in enumerate(zip(f['codes'],f['shapes'])):
                P=[q for p in paths(s) for q in p]; bb=[int(v) for v in(min(q[0] for q in P),min(q[1] for q in P),max(q[0] for q in P),max(q[1] for q in P))] if P else None
                print(i,hex(c),repr(chr(c)),'adv',f['layout'][3][i],bb)
                if P:
                    g=draw(s,0,20,115,100/20480,cw,ch); im.paste('white',(i%C*cw,i//C*ch),g.convert('L'))
                dr.text((i%C*cw+4,i//C*ch+4),'%d %r %x'%(i,chr(c),c),fill='yellow')
            im.save('font%d.png'%f['id'])
