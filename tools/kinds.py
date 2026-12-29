#!/usr/bin/env python3
"""kinds.py: functions that stand in the same place of the tables of one class family get their arguments the same way. f4_decomp names an argument that a function never reads as it likes
(`void* target' where the family has a float: 141c630e0); on x64 its place is skipped all the same, on ARM all arguments behind it move. Which kind it is comes from those in the family that read
it (gen/regs.pickle), else from the ones declared float. Writes gen/kinds.json {address: {place: "float" | "i64"}} for faithful.py."""
import bisect, collections, json, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm, vtables, pickle
T_ = pickle.load(open(arm.HERE / 'gen/regs.pickle', 'rb')); need = {a: v & ~T_['icall'].get(a, 0) for a, v in T_['need'].items()}; B = 0x140000000   # what is only handed on to a call through a pointer says nothing
src = open(arm.HERE / 'tools/slots.py').read(); i = src.index('def kinds('); exec(src[i:src.index('out = []', i)])
own = {int(f['address'], 16): (f['symbol'], u['source']) for u in arm.units() for f in u['functions']}; D = vtables.undname([s for s, _ in own.values() if s.startswith('?')]); K = {}
for a, (s, _) in own.items():
    k = kinds(D.get(s, '')) if s.startswith('?') else None
    if k and '.' not in k and 's' not in k: K[a] = k
FL = re.compile(r'^(?:const\s+)?(?:float|double|FLOAT|hkReal|NiFloat)\b(?!\s*[*&])')   # the ones without a C++ name: from their definition in the source
for u in arm.units():
    m = [f for f in u['functions'] if not f['symbol'].startswith('?')]
    if not m: continue
    t = (arm.SRC / u['source']).read_text(errors='surrogateescape')
    for f in m:
        for d in re.finditer(r'\b%s\s*\(([^()]*)\)\s*\{' % re.escape(f['symbol']), t): K[int(f['address'], 16)] = ''.join('f' if FL.match(p.strip()) else 'i' for p in d[1].split(',')) if d[1].strip() not in ('', 'void') else ''
exe = (arm.HERE / '../game/Fallout4.exe').read_bytes(); pe, = struct.unpack_from('<I', exe, 60); n, = struct.unpack_from('<H', exe, pe + 6); o = pe + 24 + struct.unpack_from('<H', exe, pe + 20)[0]
S = [struct.unpack_from('<IIII', exe, o + 40 * i + 8) for i in range(n)]
def raw(rva): return next((r + rva - v for vs, v, rs, r in S if v <= rva < v + rs), None)
V = json.loads((arm.HERE / 'gen/vtables.json').read_text()); starts = sorted({v[2] for v in V}); table = {}
for t in starts:
    e = starts[bisect.bisect_right(starts, t)] if t != starts[-1] else t + 0x1000; p = raw(t); l = []
    while t + 8 * len(l) < e - 8 or not l:
        q, = struct.unpack_from('<Q', exe, p + 8 * len(l))
        if not 0x140001000 <= q < 0x142c0c000: break
        l.append(q)
    table[t] = l
fam = collections.defaultdict(set); size = {}
for c, b, t in V:
    if b: fam[b].add(t)
    if c == b: size[c] = min(size.get(c, 999), len(table[t]))
fix = collections.defaultdict(dict); odd = 0; why = {}; places = 0; both = set()
for b, ts in fam.items():                                    # each family by itself: a body like `return true' stands in the tables of many
    for k in range(size.get(b) or min(len(table[t]) for t in ts)):   # an abstract class has no table: what the shortest in the family has
        g = sorted({table[t][k] for t in ts if k < len(table[t]) and table[t][k] in K})
        if len(g) < 2: continue
        places += 1
        for i in range(1, 4):
            F = [a for a in g if need.get(a, 0) & 16 << i and not need[a] & 1 << i]; I = [a for a in g if need.get(a, 0) & 1 << i and not need[a] & 16 << i]
            f_ = [a for a in g if len(K[a]) > i and K[a][i] == 'f']; i_ = [a for a in g if len(K[a]) > i and K[a][i] == 'i']
            if F and I and len(F) < 3 * len(I) and len(I) < 3 * len(F): odd += 1; continue
            want = 'f' if len(F) > len(I) or f_ and not I and not F else 'i' if I else None
            for a in (i_ if want == 'f' else f_ if want == 'i' else []):
                if need.get(a, 0) & (1 if want == 'f' else 16) << i or not any(need.get(a, 0) & 17 << j for j in range(i, 4)) and len(K[a]) <= i + 1: continue   # it does read what it declares
                y, n_ = (f_, i_) if want == 'f' else (i_, f_)
                if len(y) < len(n_) - 1 or not y: continue       # the family declares it otherwise: what is `read' there is only handed on (AdvanceMovie's time)
                t = 'float' if want == 'f' else 'i64'
                if fix[a].get(i, t) != t: both.add(a)
                fix[a][i] = t; why[a, i] = (a, i, want, len(F), len(I), len(f_), len(i_), b)
for a in both: del fix[a]
for t in table.values():                                     # the first place is the object, whatever is declared (140400590: four floats, of which it gives back the last)
    for a in t:
        if K.get(a, 'i')[:1] == 'f':
            if need.get(a, 0) & 16: print('  %x reads its object as a float' % a); continue
            fix[a][0] = 'i64'; why[a, 0] = (a, 0, 'i', 0, 0, 1, 0, 'any table')
fix = {a: v for a, v in fix.items() if v}; why = [w for w in why.values() if w[0] in fix]
# Not in tables: the first arguments are declared float, but the original never reads them as such and hands them on as they came, to a function that takes an object there (140dab700: actor, target, angle).
# Each looked up at its callers, who all set the whole-number register (out/s/wrongkind.py); 1421a5* are ActionScript's natives (this, result, number), 141a164b0 is only reached by its address.
for a, l in {0x140dab4a0: (0, 1), 0x140dab700: (0, 1), 0x140661e80: (0,), 0x140663da0: (0,), 0x140663dd0: (0,), 0x14123c1f0: (0,), 0x14123c280: (0,), 0x14123da30: (0,), 0x1419cf560: (0,), 0x141a164b0: (1,), 0x1421a53a0: (1,), 0x1421a58b0: (1,), 0x1421a66a0: (1,)}.items():
    for i in l: fix.setdefault(a, {})[i] = 'i64'
for a in (0x1414d8bb0, 0x1416588c0): fix.pop(a, None)   # getSignedDistanceContacts: the original reads r9d there (1414d8bb5, 1416588e5), the family's float is the place before
fix.setdefault(0x14077bc50, {})[2] = 'float'            # alone in its family; 1407a10c0 calls it with a radius in xmm2 and an address in r9
# read by hand after callkinds.py, each with the address where the original sets the register (gen/kinds_evidence.txt)
for a_, v_ in {0x1405c3020: {2: 'float'}, 0x140666100: {0: 'i64'}, 0x140666120: {0: 'i64'}, 0x1410504a0: {1: 'i64'}, 0x14108cdf0: {1: 'i64'}, 0x141f98d40: {1: 'float'}, 0x141f98f20: {1: 'float'}, 0x1423efda0: {1: 'float', 2: 'float'}}.items(): fix.setdefault(a_, {}).update(v_)
(arm.HERE / 'gen/kinds.json').write_text(json.dumps({'%x' % a: v for a, v in sorted(fix.items())}))
print(len(table), 'tables,', places, 'places,', len(fix), 'functions to change,', odd, 'places left because both kinds are read there'); hot = [w for w in why if any(need.get(w[0], 0) & 17 << j for j in range(w[1] + 1, 4))]; print(len({w[0] for w in hot}), 'of them read an argument behind it')
for a, i, w, x, y, z, q, b in hot[:40]: print('  %x place %d -> %s (read as float by %d, as a number by %d; declared float %d, number %d) %s %s' % (a, i, w, x, y, z, q, K[a], own[a][0][:52] + '  ' + b[:40]))
