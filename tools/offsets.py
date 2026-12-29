#!/usr/bin/env python3
"""offsets.py DIR [-n]: references `function + n' in finished objects. f4_decomp writes the address of a function as another one's plus a distance (DAT_1406744b0 + 0x10 is 1406744c0);
the distance counts x86 code. Where a function of the game begins there, the reference goes to it. -n: only count. Writes out/offsets.txt with those that lead into a function."""
import collections, os, re, struct, sys
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
D = Path(sys.argv[1]); dry = '-n' in sys.argv; START = {int(f['address'], 16) for u in arm.units() for f in u['functions']}; good = 0; bad = []; files = 0
for p in sorted(D.glob('*.o')):
    b = bytearray(p.read_bytes()); sho, = struct.unpack_from('<Q', b, 40); n, = struct.unpack_from('<H', b, 60); sec = [list(struct.unpack_from('<IIQQQQIIQQ', b, sho + 64 * i)) for i in range(n)]
    shs = sec[struct.unpack_from('<H', b, 62)[0]][4]; nm = [b[shs + s[0]:b.index(0, shs + s[0])].decode() for s in sec]
    if '.symtab' not in nm: continue
    st, tab = sec[nm.index('.strtab')], sec[nm.index('.symtab')]; name = []; at = {}; val = []
    for i in range(tab[5] // 24):
        k, inf, oth, sh, v, size = struct.unpack_from('<IBBHQQ', b, tab[4] + 24 * i); z = st[4] + k; s = b[z:b.index(0, z)].decode('latin-1'); name.append(s); at[s] = i; val.append((sh, v))
    todo = []
    for k, s in enumerate(sec):
        if s[1] != 4: continue
        for i in range(s[5] // 24):
            o = s[4] + 24 * i; off, inf, add = struct.unpack_from('<QQq', b, o); y = name[inf >> 32]; m = re.fullmatch(r'f_(14[0-9a-f]{7})', y)
            if not m or not add or inf & 0xffffffff in (282, 283): continue
            t = int(m[1], 16) + add
            if t in START: todo.append((o, inf & 0xffffffff, 'f_%x' % t)); good += 1
            else: bad.append('%s %s+%#x in %s at %#x type %d' % (p.name, y, add, nm[k], off, inf & 0xffffffff))
    if not todo or dry: continue
    files += 1; need = sorted({t for _, _, t in todo if t not in at})   # new names: the symbol table and the strings move to the end of the file
    if need:
        S = bytearray(b[st[4]:st[4] + st[5]]); Y = bytearray(b[tab[4]:tab[4] + tab[5]])
        for t in need: at[t] = len(Y) // 24; Y += struct.pack('<IBBHQQ', len(S), 0x10, 0, 0, 0, 0); S += t.encode() + b'\0'
        b += bytes(-len(b) % 8); i1 = nm.index('.symtab'); struct.pack_into('<QQ', b, sho + 64 * i1 + 24, len(b), len(Y)); b += Y; b += bytes(-len(b) % 8); i2 = nm.index('.strtab'); struct.pack_into('<QQ', b, sho + 64 * i2 + 24, len(b), len(S)); b += S
    for o, ty, t in todo: struct.pack_into('<Qq', b, o + 8, at[t] << 32 | ty, 0)
    p.write_bytes(b)
(arm.HERE / 'out/offsets.txt').write_text('\n'.join(bad) + '\n'); print(good, 'references to another function', 'found' if dry else 'corrected in %d objects' % files, '-', len(bad), 'lead into a function')
