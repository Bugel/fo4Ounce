#!/usr/bin/env python3
"""imports.py: gen/imports.json from the player's exe: the system functions it uses (place of the pointer, dll, name), the jumps in its code that
lead to them, and pointers in its data that lead to code f4_decomp does not list."""
import struct, json, sys, os, collections
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
b = (arm.FO4 / 'game/Fallout4.exe').read_bytes(); BASE = 0x140000000; pe, = struct.unpack_from('<I', b, 60); n, = struct.unpack_from('<H', b, pe + 6); oh, = struct.unpack_from('<H', b, pe + 20)
S = [struct.unpack_from('<IIII', b, pe + 24 + oh + 40 * i + 8) for i in range(n)]
def off(r):
    for vs, va, rs, ra in S:
        if va <= r < va + rs: return ra + r - va
def st(r): o = off(r); return b[o:b.index(0, o)].decode()
def imports():
    I = {}; o = off(struct.unpack_from('<I', b, pe + 24 + 112 + 8)[0])
    while True:
        olt, _, _, nm, iat = struct.unpack_from('<5I', b, o); o += 20; k = 0
        if not nm: return I
        while True:
            v, = struct.unpack_from('<Q', b, off(olt or iat) + 8 * k)
            if not v: break
            I[iat + 8 * k] = (st(nm).lower(), '#%d' % (v & 0xffff) if v >> 63 else st((v & 0x7fffffff) + 2)); k += 1
I = imports(); fs = {int(f['address'], 16) - BASE for u in arm.units() for f in u['functions']}; jumps = {}
for vs, va, rs, ra in S[:2]:
    i = b.find(b'\xff\x25', ra, ra + rs)
    while i >= 0:
        r = i - ra + va; t = r + 6 + struct.unpack_from('<i', b, i + 2)[0]
        if t in I and r not in fs: jumps[r] = t
        if t in I and b[i - 1] == 0x48 and r % 16 == 1 and r - 1 not in fs: jumps[r - 1] = t   # the same with a prefix, for the end of a function
        i = b.find(b'\xff\x25', i + 1, ra + rs)
rel, rs_ = struct.unpack_from('<II', b, pe + 24 + 112 + 40); o = off(rel); e = o + rs_; end = S[2][1]; odd = collections.Counter()
while o < e:
    page, size = struct.unpack_from('<II', b, o)
    if size < 8: break
    for k in range(8, size, 2):
        x, = struct.unpack_from('<H', b, o + k)
        if x >> 12 == 10 and page + (x & 0xfff) >= end:
            q = off(page + (x & 0xfff))
            if q is None: continue
            t = struct.unpack_from('<Q', b, q)[0] - BASE
            if t < end and t not in fs and t not in jumps: odd[t] += 1
    o += size
def tiny(t):
    """A few bytes of code between the functions, in ARM: adapters for a second base class and the like. None when it is something else."""
    o = off(t)
    if o is None: return None
    x = b[o:o + 24]; r = lambda k: t + k + 4 + struct.unpack_from('<i', x, k)[0]
    def go(k):
        a = r(k); return a if a in fs or a in jumps else None
    def sub(n): return ['sub x0, x0, #%d' % n] if 0 <= n < 4096 else ['add x0, x0, #%d' % -n] if -4096 < n < 0 else None
    if x[:1] == b'\xe9' and go(1): return [], go(1)
    if x[:4] in (b'\x48\x83\xe9' + x[3:4],) and x[4:5] == b'\xe9' and go(5): return sub(struct.unpack_from('<b', x, 3)[0]), go(5)
    if x[:4] in (b'\x48\x83\xc1' + x[3:4],) and x[4:5] == b'\xe9' and go(5): return sub(-struct.unpack_from('<b', x, 3)[0]), go(5)
    if x[:3] == b'\x48\x81\xe9' and x[7:8] == b'\xe9' and go(8): v = sub(struct.unpack_from('<i', x, 3)[0]); return v and (v, go(8))
    if x[:7] == b'\x48\x63\x41\xfc\x48\x2b\xc8' and x[7:8] == b'\xe9' and go(8): return ['ldursw x16, [x0, #-4]', 'sub x0, x0, x16'], go(8)
    if x[:7] == b'\x48\x63\x41\xfc\x48\x2b\xc8' and x[7:10] == b'\x48\x83\xe9' and x[11:12] == b'\xe9' and go(12): return ['ldursw x16, [x0, #-4]', 'sub x0, x0, x16'] + sub(struct.unpack_from('<b', x, 10)[0]), go(12)
    if x[:3] == b'\x48\x8b\x01':
        if x[3:5] == b'\xff\x20': return ['ldr x16, [x0]', 'ldr x16, [x16]', 'br x16'], 0
        if x[3:5] == b'\xff\x60': return ['ldr x16, [x0]', 'ldr x16, [x16, #%d]' % x[5], 'br x16'], 0
        if x[3:5] == b'\xff\xa0': return ['ldr x16, [x0]', 'ldr x16, [x16, #%d]' % struct.unpack_from('<I', x, 5)[0], 'br x16'], 0
    if x[:1] == b'\xc3' or x[:3] == b'\xc2\0\0' or x[:2] == b'\xf3\xc3': return ['ret'], 0
    if x[:3] in (b'\x32\xc0\xc3', b'\x33\xc0\xc3'): return ['mov x0, #0', 'ret'], 0
    if x[:1] == b'\xb0' and x[2:3] == b'\xc3': return ['mov w0, #%d' % x[1], 'ret'], 0
    if x[:1] == b'\xb8' and x[5:6] == b'\xc3' and struct.unpack_from('<I', x, 1)[0] < 65536: return ['mov w0, #%d' % struct.unpack_from('<I', x, 1)[0], 'ret'], 0
    if x[:4] == b'\x48\x8b\xc1\xc3': return ['ret'], 0
    if x[:3] == b'\x48\x8d\x05' and x[7:8] == b'\xc3': return ['adrp x0, f4_image + %#x' % (t + 7 + struct.unpack_from('<i', x, 3)[0]), 'add x0, x0, :lo12:f4_image + %#x' % (t + 7 + struct.unpack_from('<i', x, 3)[0]), 'ret'], 0
    if x[:3] == b'\x48\x8d\x41' and x[4:5] == b'\xc3': return sub(-struct.unpack_from('<b', x, 3)[0]) + ['ret'], 0
    return None
SPECIAL = {0x2936cc0: ['ret'], 0x29377c0: ['ret'], 0x2936bcc: ['b w_atexit']}   # __chkstk (the stack here is mapped whole) __security_check_cookie, atexit
small = {t: [c, 0] for t, c in SPECIAL.items()}
for t in odd:
    k = tiny(t)
    if k and k[0] is not None: small[t] = k
spare = {}   # the same for functions of the list: gen.py takes them when no object has the function (clang makes no adapter for a table of its own that it left out)
for t in fs:
    k = tiny(t)
    if k and k[0] is not None and (k[0] or k[1]): spare[t] = k
print(len(spare), 'functions of the list are as small;'); print(len(small), 'small pieces translated;', len([t for t in odd if t not in small]), 'other addresses left')
# Functions of the list that are nothing but such an adapter are taken from here as well: what clang makes of f4_decomp's C++ for them is a whole destructor.
exact = {}
for t in fs:
    x = b[off(t):off(t) + 16] if off(t) else b''
    if x[:3] in (b'\x48\x83\xe9', b'\x48\x81\xe9') or x[:4] == b'\x48\x63\x41\xfc':
        k = tiny(t)
        if k and k[0] is not None and k[1]: exact[t] = k
print(len(exact), 'adapters in the list')
(arm.HERE / 'gen/imports.json').write_text(json.dumps(dict(imports=[[a, d, m] for a, (d, m) in sorted(I.items())], jumps=sorted(jumps.items()), small=sorted(small.items()), spare=sorted(spare.items()), exact=sorted(exact.items()), odd=sorted(t for t in odd if t not in small))))
print(len(I), 'imports,', len(jumps), 'jumps to them,', len(odd), 'other code addresses in data,', sum(odd.values()), 'times')
if '-v' in sys.argv:
    for t, c in [x for x in odd.most_common() if x[0] not in small][:40]: print(c, '%x' % (t + BASE), b[off(t):off(t) + 16].hex() if off(t) else 'outside the code')
