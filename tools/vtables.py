#!/usr/bin/env python3
"""vtables.py: gen/vtables.json, the place of the game's virtual tables by readable name, from the class information (RTTI) in the player's exe and from the names
f4_decomp gives. build.py takes them where clang would otherwise put a table of its own into an object: that one has only what the file knows of the class."""
import struct, json, sys, os, re, collections, subprocess
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
BASE = 0x140000000; OUT = arm.HERE / 'gen/vtables.json'
def undname(names):
    names = sorted(set(names)); r = subprocess.run(['llvm-undname'], input='\n'.join(names) + '\n', capture_output=True, text=True, errors='replace').stdout.split('\n'); out = {}; it = iter([x for x in r if x])
    for a in it: out[a] = next(it, '')
    return out
def plain(s): return re.sub(r'\s+', ' ', re.sub(r"`anonymous[ -]namespace'::|f4anon::|\bf4m_\w+::|\b(?:const|class|struct|enum|union) |__ptr64", '', s)).strip()
def amp(s): return re.sub(r'(?<=[<,] )&|(?<=<)&', '', s)   # a reference as template argument, written in two ways
def key(readable):
    """(class, the base the table is for or '') from "const A::`vftable'{for `B'}" """
    m = re.match(r"(?:const )?(.*)::`vftable'(?:\{for `(.*)'\})?$", readable); return m and (amp(plain(m[1])), amp(plain(m[2] or '')))
def rtti():
    b = (arm.FO4 / 'game/Fallout4.exe').read_bytes(); pe, = struct.unpack_from('<I', b, 60); n, = struct.unpack_from('<H', b, pe + 6); oh, = struct.unpack_from('<H', b, pe + 20)
    S = [struct.unpack_from('<IIII', b, pe + 24 + oh + 40 * i + 8) for i in range(n)]; end = max(va + vs for vs, va, rs, ra in S)
    def off(r):
        for vs, va, rs, ra in S:
            if va <= r < va + rs: return ra + r - va
    tds = {}
    for m in re.finditer(rb'\.\?A[VU][^\0]{1,2000}\0', b):
        for vs, va, rs, ra in S:
            if ra <= m.start() < ra + rs: tds[m.start() - ra + va - 16] = m[0][:-1].decode('latin-1')
    names = {t: '??_R0' + s[1:] + '@8' for t, s in tds.items()}; u = undname(names.values()); cls = {}
    for t, s in names.items():
        m = re.match(r"(?:class|struct) (.*) `RTTI Type Descriptor'$", u.get(s, ''))
        if m: cls[t] = amp(plain(m[1]))
    cols = {}   # complete object locators: signature 1, ..., own address
    for vs, va, rs, ra in S:
        for o in range(ra, ra + rs - 24, 4):
            if b[o:o + 4] == b'\1\0\0\0':
                sig, at, cd, td, ch, me = struct.unpack_from('<6I', b, o)
                if me == o - ra + va and td in cls: cols[me] = (at, td, ch)
    out = collections.defaultdict(dict)
    for vs, va, rs, ra in S:
        for o in range(ra, ra + rs - 8, 8):
            q, = struct.unpack_from('<Q', b, o); r = q - BASE
            if r not in cols: continue
            at, td, ch = cols[r]; me = o - ra + va + 8; c = off(ch); att, nb, arr = struct.unpack_from('<3I', b, c + 4); a = off(arr); bases = set(); virt = False
            for i in range(nb):
                bd = off(struct.unpack_from('<I', b, a + 4 * i)[0]); t, _, md, pd, vd = struct.unpack_from('<IIiii', b, bd)
                virt |= pd != -1
                if pd == -1 and md == at and t in cls: bases.add(cls[t])
            out[cls[td]].setdefault(at, []).append((me, bases, virt))
    return out
def main():
    got = collections.defaultdict(collections.Counter); known = collections.defaultdict(set)
    for u in arm.units():
        for n, a in u['symbols'].items():
            if n.startswith('??_7'): known[n].add(int(a if isinstance(a, str) else a[0], 16) - BASE)
    r = undname(known); names = 0
    for n, s in known.items():
        k = key(r.get(n, ''))
        if k: names += 1; got[k].update({a: 1 for a in s})
    ex = rtti(); more = same = other = 0; T = {}
    for k, c in got.items():
        if len(c) == 1: T[k] = next(iter(c))
    for c, tables in ex.items():
        times = collections.Counter(x for l in tables.values() for x in set().union(*(q[1] for q in l)))   # a base the class has more than once names no table
        for at, l in tables.items():
            if len(l) != 1: continue   # a class compiled several times with the same name
            me, bases, virt = l[0]
            for k in [(c, x) for x in bases if times[x] == 1] + ([(c, '')] if len(tables) == 1 else []):
                if k in got and k not in T and me not in got[k]: other += 1; continue
                if k in T: same += T[k] == me; other += T[k] != me; continue
                T[k] = me; more += 1
    OUT.write_text(json.dumps([[a, b, t] for (a, b), t in sorted(T.items())], indent=0)); print(names, 'names of tables from f4_decomp,', len(ex), 'classes in the exe,', len(T), 'tables;', more, 'only from the exe,', same, 'the same in both,', other, 'not the same')
def functions():
    """gen/readable.json: readable name without f4_decomp's own namespaces -> address, for the names of functions with one address"""
    k = collections.defaultdict(set)
    for u in arm.units():
        for f in u['functions']: k[f['symbol']].add(int(f['address'], 16))
        for n, a in u['symbols'].items():
            if n.startswith('?') and not n.startswith('??_'): k[n].add(int(a if isinstance(a, str) else a[0], 16))
    r = undname(n for n in k if n.startswith('?')); T = collections.defaultdict(set)
    for n, s in k.items():
        if r.get(n): T[plain(r[n])] |= s
    T = {n: next(iter(s)) for n, s in T.items() if len(s) == 1}; (OUT.parent / 'readable.json').write_text(json.dumps(T)); print(len(T), 'readable names with one address')
if __name__ == '__main__': main(); functions()
