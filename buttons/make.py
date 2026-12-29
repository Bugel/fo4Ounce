# make.py <Fallout4 - Interface.ba2> <out.ba2> [folder for the loose files]: the menus' button pictures for the Switch, as a small archive that goes after the game's own.
#  fonts_en.swf: the two fonts "Controller  Buttons (inverted)" draw every button in the game. View is -, Menu is +, LB RB LT RT are L R ZL ZR, the sticks LS RS are L R.
#  DialogueMenu.swf, MultiActivateMenu.swf: the four answers stand where their buttons are on the Switch (X above, A right, B below, Y left). What a button does stays:
#  only the names of the four placed clips change places (Positive <-> Negative, Question <-> Neutral), so text, colour and answer go along.
import struct,sys,os,zlib
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from swf import load,tags
from ba2 import rd,get
from font import Bits,font
from place import po,sub
class W:
    def __init__(s): s.v=[]
    def u(s,v,n): s.v+=[(v>>i)&1 for i in range(n-1,-1,-1)]
    def out(s): b=s.v+[0]*(-len(s.v)%8); return bytes(int(''.join(map(str,b[i:i+8])),2) for i in range(0,len(b),8))
def parse(s):   # contours: [start, edges], an edge is (x,y) or (cx,cy,x,y)
    r=Bits(s); nf,nl=r.u(4),r.u(4); x=y=0; out=[]; st=[0,0]
    while 1:
        if r.u(1)==0:
            fl=r.u(5)
            if not fl: break
            if fl&1: n=r.u(5); x=r.i(n); y=r.i(n)
            if fl&2: st[0]=r.u(nf)
            if fl&4: st[1]=r.u(nf)
            if fl&8: r.u(nl)
            assert not fl&16
            if fl&1: out.append([(x,y),[],None])
            out[-1][2]=tuple(st)
        elif r.u(1):
            n=r.u(4)+2
            if r.u(1): x+=r.i(n); y+=r.i(n)
            elif r.u(1): y+=r.i(n)
            else: x+=r.i(n)
            out[-1][1].append((x,y))
        else: n=r.u(4)+2; cx=x+r.i(n); cy=y+r.i(n); x=cx+r.i(n); y=cy+r.i(n); out[-1][1].append((cx,cy,x,y))
    return out
def bits(*v): return max((v if v>=0 else ~v).bit_length() for v in v)+1
def write(cs,style):
    w=W(); w.u(1,4); w.u(0,4); first=True
    for (sx,sy),ed,_ in cs:
        n=bits(sx,sy); w.u(0,1); w.u(1|(6 if first else 0),5); w.u(n,5); w.u(sx&(1<<n)-1,n); w.u(sy&(1<<n)-1,n)
        if first: w.u(style[0],1); w.u(style[1],1); first=False
        x,y=sx,sy
        for e in ed:
            if len(e)==2:
                dx,dy=e[0]-x,e[1]-y
                if not dx and not dy: continue
                n=max(2,bits(dx,dy)); w.u(3,2); w.u(n-2,4); m=(1<<n)-1
                if dx and dy: w.u(1,1); w.u(dx&m,n); w.u(dy&m,n)
                elif dx: w.u(0,2); w.u(dx&m,n)
                else: w.u(1,2); w.u(dy&m,n)
                x,y=e
            else:
                d=(e[0]-x,e[1]-y,e[2]-e[0],e[3]-e[1]); n=max(2,bits(*d)); w.u(2,2); w.u(n-2,4); [w.u(q&(1<<n)-1,n) for q in d]; x,y=e[2:]
    w.u(0,6); return w.out()
def pts(c): return [c[0]]+[e[-2:] for e in c[1]]
def box(cs): p=[q for c in cs for q in pts(c)]; return min(q[0] for q in p),min(q[1] for q in p),max(q[0] for q in p),max(q[1] for q in p)
def area(c): p=pts(c); return sum(a[0]*b[1]-b[0]*a[1] for a,b in zip(p,p[1:]+p[:1]))
def move(cs,dx,dy=0,k=1.0,cx=0,cy=0):
    f=lambda x,y:(round((x-cx)*k+cx+dx),round((y-cy)*k+cy+dy))
    return [[f(*c[0]),[sum((f(*e[i:i+2]) for i in range(0,len(e),2)),()) for e in c[1]],c[2]] for c in cs]
def fit(cs,b):   # letters into the box of others (same height), kept in shape
    a=box(cs); k=(b[3]-b[1])/(a[3]-a[1]); m=move(cs,0,0,k,a[0],a[1]); a=box(m); return move(m,round((b[0]+b[2]-a[0]-a[2])/2),b[1]-a[1])
def turn(c):
    p=pts(c); e=c[1]; return [p[-1],[(e[i][:2] if len(e[i])==4 else ())+tuple(p[i]) for i in range(len(e)-1,-1,-1)],c[2]]
def ink(cs,outer): return [c for c in cs if c not in outer]
def zed(b,t,sign):   # a Z of stroke t in a box
    x0,y0,x1,y1=b; d=round(t*1.28); p=[(x0,y0),(x1,y0),(x1,y0+t),(x0+d,y1-t),(x1,y1-t),(x1,y1),(x0,y1),(x0,y1-t),(x1-d,y0+t),(x0,y0+t)]; c=[p[0],p[1:]+[p[0]],None]
    if (area(c)>0)!=(sign>0): p=[p[0]]+p[:0:-1]; c=[p[0],p[1:]+[p[0]],None]
    return c
def letters(cs,inside):   # contours that lie in no pill or arrow: sorted from left to right, islands with their letter
    g=[]
    for c in sorted(inside,key=lambda c:-abs(area(c))):
        b=box([c])
        for q in g:
            a=box(q)
            if a[0]<=b[0] and b[2]<=a[2] and a[1]<=b[1] and b[3]<=a[3]: q.append(c); break
        else: g.append([c])
    return sorted(g,key=lambda q:box(q)[0])
def newfont(raw):
    f=font(raw); ng=len(f['codes']); at={c:i for i,c in enumerate(f['codes'])}; G={chr(c):parse(s) for c,s in zip(f['codes'],f['shapes'])}
    st={c[2] for q in G.values() for c in q}; print('fills',st); assert len(st)==1; st=st.pop(); adv=list(f['layout'][3]); new={}; A=lambda c:adv[at[ord(c)]]
    def parts(ch): q=G[ch]; o=[c for c in q if abs(area(c))>4.5e8]; return o,letters(q,ink(q,o))   # the frame (the inverted font has a ring, or none), the letters and arrows
    def like(let,q): return let if (area(let[0])>0)==(area(q[0])>0) else [turn(c) for c in let]   # drawn the same way round as what it takes the place of
    def give(ch,cs,a): new[at[ord(ch)]]=write(cs,st); adv[at[ord(ch)]]=a
    give('E',G['Q'],A('Q')); give('O',G['P'],A('P'))              # - and +
    give('G',G['i'],A('i')); give('L',G['n'],A('n'))              # L and R
    lt=parts('I'); rt=parts('N'); L,T=lt[1]; R,T2=rt[1]; sign=area(L[0]); lb=box(L); h=lb[3]-lb[1]; t=round(h*.105); w=round((box(L)[2]-box(L)[0])*1.12)
    def pair(o,let,ref,shift=0):   # Z and a letter in the middle of a pill
        let=like(let,ref); sign=area(ref[0]); b=box(let); gap=round(h*.16); W0=w+gap+b[2]-b[0]; m=box(o); x=round((m[0]+m[2])/2-W0/2)+shift; return o+[zed((x,b[1],x+w,b[3]),t,sign)]+move(let,x+w+gap-b[0])
    give('I',pair(lt[0],L,L),A('I')); give('N',pair(rt[0],R,R),A('N'))
    for ch,let in (('X',R),('Y',L)): o,q=parts(ch); assert len(q)==2,ch; c=box(q[0]+q[1]); m=box(o); give(ch,pair(o,let,q[0],round((c[0]+c[2]-m[0]-m[2])/2)),A(ch))
    o,q=parts('J'); a=lambda i:box(q[i]); assert len(q)==4
    if 1:
        rest=[c for g in q[2:-2] for c in g]; out=list(o)+rest
        for i,let in ((0,L),(len(q)-2,R)):
            let=like(let,q[i]); sign=area(q[i][0]); c=box(q[i]+q[i+1]); b=box(let); gap=round(h*.16); W0=w+gap+b[2]-b[0]; x=round((c[0]+c[2])/2-W0/2); out+=[zed((x,b[1],x+w,b[3]),t,sign)]+move(let,x+w+gap-b[0])
        give('J',out,A('J'))
    for ch,let in (('F',L),('H',L),('K',R),('M',R)):   # the sticks: the arrows stay, one letter instead of two
        o,q=parts(ch); q=[g for g in q]; big2=sorted(q,key=lambda g:-(box(g)[3]-box(g)[1]))[:2]; keep=[c for g in q if g not in big2 for c in g]; u=box(big2[0]+big2[1]); u=(u[0],-10700,u[2],u[3]-300) if ch in 'HM' else u; let=like(let,big2[0])
        give(ch,o+keep+fit(let,u),A(ch))
    shapes=[new.get(i,s) for i,s in enumerate(f['shapes'])]; wide=4; n=raw[4]; head=bytearray(raw[:7+n]); head[2]|=8; off=[]; o=wide*(ng+1)
    for s in shapes: off.append(o); o+=len(s)
    off.append(o); lay=f['layout']; rest=bytes(lay[4])
    return bytes(head)+struct.pack('<%dI'%(ng+1),*off)+b''.join(shapes)+struct.pack('<%dH'%ng,*f['codes'])+struct.pack('<HHh',*lay[:3])+struct.pack('<%dh'%ng,*adv)+rest
def tag(t,b): return struct.pack('<HI',t<<6|63,len(b))+b if len(b)>62 or t in(2,20,21,35,36,90) else struct.pack('<H',t<<6|len(b))+b
def rename(b,swap,done):
    out=b''
    for t,q,_ in sub(b):
        if t==26:
            p=po(t,q)
            if p['name'] in swap: n=swap[p['name']]; q=q[:p['no']]+n.encode()+q[p['no']+len(p['name']):]; done.append((p['name'],n,p['m'][4:]))
        out+=tag(t,q)
    return b[:4]+out
def rebuild(d,fn):
    n=d[8]>>3; o=8+(5+4*n+7)//8+4; body=d[8:o]+b''.join(tag(t,fn(t,b)) for t,b,_ in tags(d)); return b'CWS'+d[3:4]+struct.pack('<I',8+len(body))+zlib.compress(body,9)
def main():
    f,r=rd(sys.argv[1]); low={k.lower():k for k in r}; tmp=sys.argv[3] if len(sys.argv)>3 else None; new={}
    def src(n):
        d=get(f,r[low[n]]); return d[:8]+zlib.decompress(d[8:]) if d[:3]==b'CWS' else d
    done=[]; new['interface/fonts_en.swf']=rebuild(src('interface/fonts_en.swf'),lambda t,b:newfont(b) if t==75 and b'Controller' in b[5:5+b[4]] else b)
    for m,s in (('dialoguemenu',{'Positive':'Negative','Negative':'Positive','Question':'Neutral','Neutral':'Question'}),('multiactivatemenu',{'A':'B','B':'A','X':'Y','Y':'X'})):
        done=[]; new['interface/%s.swf'%m]=rebuild(src('interface/%s.swf'%m),lambda t,b:rename(b,s,done) if t==39 and struct.unpack_from('<H',b)[0] in(22,13) else b); print(m,done); assert len(done)==4
    names=[low[n] for n in new]; off=24+36*len(names); ent=b''; dat=b''
    for n,b in zip(names,new.values()): e=r[n]; ent+=struct.pack('<I4sIIQIII',e[0],e[1],e[2],e[3],off+len(dat),0,len(b),e[7]); dat+=b
    open(sys.argv[2],'wb').write(struct.pack('<4sI4sIQ',b'BTDX',1,b'GNRL',len(names),off+len(dat))+ent+dat+b''.join(struct.pack('<H',len(n))+n.replace('/','\\').encode() for n in names))
    if tmp:
        for n,b in zip(names,new.values()): os.makedirs(os.path.join(tmp,os.path.dirname(n)),exist_ok=True); open(os.path.join(tmp,n),'wb').write(b)
if __name__=="__main__": main()
