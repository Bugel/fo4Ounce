#!/usr/bin/env python3
"""homes.py [elf dir]: for calls to a name that nothing provides, what the original calls in the same function: the calls of both are compared, and what is left
over on both sides belongs together. Writes gen/homes.json {name: address} (used by names.py) and out/homes.txt with what stays open."""
import sys, struct, json, glob, collections, os, re, pickle
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
E = Path = None
from pathlib import Path
ELF = Path(sys.argv[1] if len(sys.argv) > 1 else 'out/elf'); G = arm.HERE / 'gen'; P = pickle.load(open(arm.HERE / 'out/regs.pickle', 'rb')); N = json.loads((G / 'names.json').read_text())
IM = json.loads((G / 'imports.json').read_text()); jumps = {r + 0x140000000 for r, t in IM['jumps']}; small = {r + 0x140000000 for r, k in IM['small']}
safe = lambda n: n.replace('@', '.').replace('?', '$'); text = (G / 'stubs.S').read_text(); gone = set(re.findall(r'^"([^"]+)": adrp x16, \.Ln', text, re.M)); back = {}
for p in ELF.glob('*.json'):
    for n in json.loads(p.read_text())['need']:
        if safe(n) in gone: back[safe(n)] = n
direct = {safe(n) for p in ELF.glob('*.json') for n in json.loads(p.read_text()).get('notes', {}).get('direct', {})}; gone &= direct; HELP = jumps | small | {0x142936cc0, 0x1429377c0}   # HELP: put in by the compiler, never what a name stands for
print(len(gone), 'names stop,', len(back), 'of them in objects'); vote = collections.defaultdict(collections.Counter); seen = collections.Counter(); where = collections.defaultdict(list); inl = collections.Counter()
for o in sorted(ELF.glob('*.o')):
    b = o.read_bytes(); sho, = struct.unpack_from('<Q', b, 40); sec = [struct.unpack_from('<IIQQQQIIQQ', b, sho + 64 * i) for i in range(struct.unpack_from('<H', b, 60)[0])]; st, tab = sec[9], sec[8]
    sym = []
    for i in range(tab[5] // 24):
        n, inf, oth, sh, val, size = struct.unpack_from('<IBBHQQ', b, tab[4] + 24 * i); z = st[4] + n; sym.append((b[z:b.index(0, z)].decode('latin-1'), sh, val))
    if not any(s[0] in gone for s in sym): continue
    fs = sorted((v, n) for n, sh, v in sym if sh == 1 and n.startswith('f_14')); at = [v for v, _ in fs]; import bisect; calls = collections.defaultdict(list)
    for i in range(sec[5][5] // 24):
        off, ty, y, add = struct.unpack_from('<QIIq', b, sec[5][4] + 24 * i)
        if ty in (282, 283): k = bisect.bisect_right(at, off) - 1; k >= 0 and calls[k].append((off, sym[y][0]))
    for k, l in calls.items():
        miss = [n for _, n in sorted(l) if n in gone]
        if not miss: continue
        a = int(fs[k][1][2:], 16); ours = collections.Counter(int(n[2:], 16) for _, n in l if n.startswith('f_14')); names = collections.Counter(miss)
        for n in names: seen[n] += 1; where[n].append(a)
        if a not in P: continue
        his = collections.Counter(t for t, _ in P[a][1] if t); left = [t for t in his if t not in ours and t not in HELP]
        if not left:
            for n in names: inl[n] += 1
        elif len(names) == 1 and len(left) == 1: vote[miss[0]][left[0]] += 10
        else:
            for n in names:
                for t in left: vote[n][t] += 1
src = open(arm.HERE / 'out/sigs.py').read() if (arm.HERE / 'out/sigs.py').exists() else ''
import subprocess
def readable(ns):
    r = [x for x in subprocess.run(['llvm-undname'], input='\n'.join(ns) + '\n', capture_output=True, text=True).stdout.split('\n') if x]; return dict(zip(r[::2], r[1::2]))
U = readable(sorted({back.get(n, n) for n in seen if back.get(n, n).startswith('?')}))
def nargs(n):
    d = U.get(n, '')
    if '__cdecl' not in d: return None
    pre, post = d.split('__cdecl', 1); e = post.rfind(')'); dep = 0; k = 0; i = e
    while i >= 0:
        dep += (post[i] in ')>]') - (post[i] in '(<['); k += post[i] == ',' and dep == 1
        if not dep: break
        i -= 1
    body = post[i + 1:e].strip(); a = 0 if body in ('void', '') else k + 1
    return a + bool(re.match(r'(public|private|protected): (?!static)', d)) + bool(re.match(r'(?:(?:public|private|protected): )?(?:(?:static|virtual) )*(?:struct|class|union) [^*&]*$', pre.strip() + ' '))
def fits(n, t):   # the function found must not read more arguments than the name has
    k = nargs(n); need = P[t][0] if t in P else 0; c = max((i + 1 for i in range(4) if need >> i & 1), default=0); return k is not None and c <= k
sy = {int(f['address'], 16): f['symbol'] for u in arm.units() for f in u['functions']}; home = {}; open_ = []
def cls(n): m = re.match(r'\?\?(?:0|1|_F|_G|_E|_D)([^@]+)@', n) or re.match(r'\?(?:\$)?([^@]+)@([^@]+)@', n); return m and m.groups()
for n in sorted(seen, key=lambda x: -seen[x]):
    r = back.get(n, n); [vote[n].pop(t) for t in list(vote[n]) if not fits(r, t)]; v = vote[n].most_common(2); ok = None
    if v and v[0][1] >= 10 and (len(v) == 1 or v[1][1] < 10): ok = v[0][0]
    if not ok and v:   # several left: the one that carries the same class or function name
        c = [t for t, _ in vote[n].items() if sy.get(t) and cls(sy[t]) and cls(r) and cls(sy[t]) == cls(r)]
        if len(c) == 1: ok = c[0]
    if ok: home[r] = ok
    else: open_.append((seen[n], 'inlined there' if inl[n] == seen[n] else '%d candidates' % len(vote[n]), '%x' % where[n][0], r))
for r in [r for r in home if re.search(r'Format@Scaleform|\?\?0IDTag@', r)]: del home[r]   # doubtful: another function than the name says
(G / 'homes.json').write_text(json.dumps(home)); (arm.HERE / 'out/homes.txt').write_text('\n'.join('%d\t%s\t%s\t%s' % x for x in open_)); print(len(seen), 'names called by the game,', len(home), 'homes found,', collections.Counter(x[1].split()[-1] for x in open_))
for r, a in list(home.items())[::max(1, len(home) // 14)]: print('  %x %s\n      <- %s' % (a, sy.get(a, '?')[:110], r[:110]))
