"""blocks.py: for arm.cl. f4_decomp sometimes has several variables for what is one object in the original's frame (QueryResult at [rsp+0x20], the text behind it at [rsp+0x30]). Its
address goes to a function that reaches behind the first piece; Visual C++ happened to put the pieces side by side, clang does not. Where a function called reaches farther than the
variable is long, and the original has another of our variables within that reach (gen/stack.pickle, stack.py), both go into one block at the original's distance."""
import collections, os, pickle, re
from pathlib import Path
from faithful import CALL, DEF, ICALL, split
T = None; DID = []; PRIM = {'ptr': (8, 8), 'double': (8, 8), 'float': (4, 4), 'i128': (16, 16), 'half': (2, 2)}
def size(t, S, d=0):
    """(bytes, alignment) of a type of the intermediate form"""
    t = t.strip()
    if t in PRIM: return PRIM[t]
    if re.fullmatch(r'i\d+', t): n = max(1, (int(t[1:]) + 7) // 8); return n, min(n, 8)
    m = re.fullmatch(r'[<\[]\s*(\d+) x (.*)[>\]]', t, re.S)
    if m: s, a = size(m[2], S, d); return int(m[1]) * s, (int(m[1]) * s if t[0] == '<' else a)
    if t[0] == '%': return size(S.get(t, 'i8'), S, d + 1) if d < 40 else (1, 1)
    pk = t.startswith('<{'); b = t.strip('<>').strip()[1:-1]; p = []; c = ''; q = 0; Q = False
    for ch in b:
        if ch == '"': Q = not Q
        if not Q: q += (ch in '{[<(') - (ch in '}]>)')
        if ch == ',' and not q and not Q: p.append(c); c = ''
        else: c += ch
    if c.strip(): p.append(c)
    o = 0; A = 1
    for x in p: s, a = size(x, S, d); a = 1 if pk else a; A = max(A, a); o = (o + a - 1) // a * a + s
    return (o + A - 1) // A * A, A
def field(t, k, S):
    """where member k of the structure t begins, or None"""
    t = S.get(t.strip(), t).strip()
    if not t.startswith(('{', '<{')): return None
    pk = t.startswith('<{'); b = t.strip('<>').strip()[1:-1]; p = []; c = ''; q = 0; Q = False
    for ch in b:
        if ch == '"': Q = not Q
        if not Q: q += (ch in '{[<(') - (ch in '}]>)')
        if ch == ',' and not q and not Q: p.append(c); c = ''
        else: c += ch
    if c.strip(): p.append(c)
    o = 0
    for i, x in enumerate(p):
        s, a = size(x, S); a = 1 if pk else a; o = (o + a - 1) // a * a
        if i == k: return o
        o += s
ALLOCA = re.compile(r'^\s*(%[\w.]+) = alloca (.*?), align (\d+)$')
RAW = re.compile(r'\[\d+ x (?:i8|i32|i64)\]$|.*StackObj|.*(?:Storage|Raw|Bytes)')
def one(f, S, name):
    m = DEF.match(f); F = m and name(m); at = F and T['at'].get(F)
    if not at: return f
    L = f.split('\n'); al = {}; st = collections.defaultdict(list); ld = {}; first = {}; TY = {}
    for l in L:
        m = ALLOCA.match(l)
        if m: al[m[1]] = (*size(m[2], S), int(m[3])); TY[m[1]] = m[2]; continue
        m = re.match(r'\s*store ptr (%[\w.]+), ptr (%[\w.]+), align', l)
        if m: st[m[2]].append(m[1]); continue
        m = re.match(r'\s*(%[\w.]+) = load ptr, ptr (%[\w.]+), align', l)
        if m: ld[m[1]] = m[2]; continue
        m = re.match(r'\s*(%[\w.]+) = getelementptr inbounds .*?, ptr (%[\w.]+)((?:, i(?:32|64) 0)+)$', l)
        if m: first[m[1]] = m[2], 0; continue   # an array's first element, a structure's first member
        m = re.match(r'\s*(%[\w.]+) = getelementptr inbounds (%"[^"]*"|%[\w.$]+), ptr (%[\w.]+), i32 0, i32 (\d+)$', l)
        o = field(m[2], int(m[4]), S) if m else None
        if o is not None: first[m[1]] = m[3], o
    if len(al) < 2: return f
    def var(v):   # (the variable, how far behind its beginning); a reference `X& r = x;' is x
        o = 0
        for _ in range(6):
            if v in al: return v, o
            if v in first: v, d = first[v]; o += d; continue
            r = ld.get(v)
            if r not in al or len(st[r]) != 1: return None
            v = st[r][0]
        return None
    seen = collections.defaultdict(list); ind = []
    for l in L:
        if 'call ' not in l and 'invoke ' not in l: continue
        m = CALL.match(l); g = m and name(m, 5)
        if not m and ICALL.match(l) or m and '__imp_' in l:   # through a table: how far that function reaches nobody knows
            a, e = split(l, (m or ICALL.match(l)).end()); ind.append({k: var(v[1]) for k, x in enumerate((a or [])[:4]) for v in [re.search(r' (%[\w.]+)$', x)] if v and x.startswith('ptr')})
            continue
        if not g: continue
        a, e = split(l, m.end())
        for k, x in enumerate((a or [])[:4]):
            v = re.search(r' (%[\w.]+)$', x); v = var(v[1]) if v and x.startswith('ptr') else None
            if (g, k) in at: seen[g, k].append(v)
    place = collections.defaultdict(set); far = collections.defaultdict(int)
    for (g, k), vs in seen.items():
        xs = at[g, k]
        for i, v in enumerate(vs):
            if v is None: continue
            x = xs[0] if len(set(xs)) == 1 else xs[i] if len(xs) == len(vs) else None
            if x is not None: v, o = v; place[v].add(x - o); far[v] = max(far[v], o + T['reach'].get(g, (0,) * 4)[k])
    open_ = set()
    if len(ind) == len(at.get('i', ())):
        for i, o in zip(ind, at.get('i', ())):
            for k, v in i.items():
                if v and k in o: place[v[0]].add(o[k] - v[1]); open_.add(v[0])
    P = {v: next(iter(x)) for v, x in place.items() if len(x) == 1}; groups = []
    for v in sorted(P, key=P.get):
        if far[v] <= al[v][0]:   # not known to reach farther: only what stands right behind it, and only when an unknown function gets it
            w = [w for w in P if v in open_ and w != v and P[w] == P[v] + (al[v][0] + 7) // 8 * 8]
            if len(w) == 1: groups.append({v, w[0]})
            continue
        mem = {w for w in P if w != v and P[v] + al[v][0] <= P[w] < P[v] + far[v]}
        if mem: groups.append({v} | mem)
    # Raw bytes that f4_decomp could not name, directly in front of another variable of the original's frame, and handed to a function that does not look into them itself, only hands them on (reach 0) or is
    # reached through a table: how far they really go nobody knows. 140cdc660 (a load buffer of 0x50 bytes as storage[0x28] and other[0x28]) crashed the game at the museum. Text buffers (256 and more) not
    raw = {v for v in P if 16 <= al[v][0] < 256 and RAW.match(TY.get(v, ''))}; loose = set()
    if raw:
        for l in L:
            if 'call ' not in l and 'invoke ' not in l or 'llvm.' in l: continue
            m = CALL.match(l); g = m and name(m, 5); R = T['reach'].get(g) if g else None; q = m or ICALL.match(l)
            if not q: continue
            for k, x in enumerate((split(l, q.end())[0] or [])[:4]):
                v = re.search(r' (%[\w.]+)$', x); v = var(v[1]) if v and x.startswith('ptr') and not (R and R[k]) else None
                if v: loose.add(v[0])
        for v in raw & loose:
            w = [w for w in P if w != v and P[w] == P[v] + (al[v][0] + 7) // 8 * 8]
            if len(w) == 1 and not any(v in g and w[0] in g for g in groups): groups.append({v, w[0]}); DID.append(('raw', F, 2))
    done = set(); out = {}; new = []
    for g in groups:
        while True:
            h = next((x for x in groups if x is not g and x & g), None)
            if not h: break
            g |= h; groups.remove(h)
        if g & done: continue
        o = sorted(g, key=P.get); lo = P[o[0]]
        if any(P[a] + al[a][0] > P[b] for a, b in zip(o, o[1:])) or any((P[a] - lo) % al[a][1] for a in o) or P[o[-1]] - lo > 0x4000: DID.append(('overlap', F, len(g))); continue
        done |= g; n = P[o[-1]] - lo + al[o[-1]][0]; b = '%%f4block.%d' % len(new); new.append('  %s = alloca [%d x i8], align 16' % (b, n)); DID.append(('joined', F, len(g)))
        for v in o: out[v] = '  %s = getelementptr inbounds i8, ptr %s, i64 %d' % (v, b, P[v] - lo)
    if not out: return f
    r = []; begin = True
    for l in L:
        m = ALLOCA.match(l)
        if m and begin: r += new; begin = False
        if m and m[1] in out: r.append(out[m[1]]); continue
        if 'llvm.lifetime' in l and any(re.search(re.escape(v) + r'\b', l) for v in out): continue
        r.append(l)
    return '\n'.join(r)
def blocks(t, names):
    global T
    if T is None: p = Path(__file__).resolve().parent.parent / 'gen/stack.pickle'; T = pickle.load(open(p, 'rb')) if p.exists() else dict(at={}, reach={})
    S = dict(re.findall(r'^(%(?:"[^"]*"|[\w.$]+)) = type (.*)$', t, re.M))
    nm = lambda m, i=3: names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), m[i] or m[i + 1]).lstrip('\1'))
    DID.clear(); r = re.sub(r'^define .*?^}', lambda f: one(f[0], S, nm), t, flags=re.M | re.S)
    if DID and os.environ.get('F4_BLOCKS'): open(os.environ['F4_BLOCKS'], 'a').write(''.join('%s %x %d\n' % x for x in DID))
    return r
