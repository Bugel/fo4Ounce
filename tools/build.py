#!/usr/bin/env python3
"""build.py [--batch N] [--jobs N] [--every K] [--force]: compile the game's source for ARM64 and convert it to ELF, in batches, into out/elf/.

A COFF object from clang keeps Microsoft's ABI but the Switch linker takes ELF. Each batch becomes one ELF object in which
  - a function of the game at address A is the global symbol f_A,
  - a name that stands for game data is f4_image + its offset (the runtime loads the player's own Fallout4.exe there),
  - anything else a file defines for itself stays local, and what clang calls on its own (memcpy ...) keeps its name.
  - the exception tables come along for src/f4_eh.c: section f4_pdata lists the functions in the order of their code, each with its unwind codes (in
    .rodata). What was relative to the image's base in the COFF object (also in RTTI) is relative to the field itself here; 0 is still "nothing".
out/elf/<batch>.json says what was built and what was not."""
import argparse, bisect, collections, json, os, re, shutil, struct, sys, tempfile, time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
sys.path.insert(0, str(arm.DEC / 'tools')); from build_and_match import steady
OUT = Path(os.environ.get('F4_ELF', arm.HERE / 'out/elf')); BASE = 0x140000000; TEXT = (0x140001000, 0x142c0bf8f)
ALL = None; EVERY = {}   # every name the recipe knows with exactly one address in the whole project

def allf():
    global ALL
    if ALL is None:
        plain = steady(); us = arm.units(); ALL = {int(f['address'], 16) for u in us for f in u['functions']}; two = set()
        for u in us:
            for n, a in [*u['symbols'].items(), *((f['symbol'], f['address']) for f in u['functions'])]:
                if '?A0x' in n or '<lambda' in n: continue
                if isinstance(a, list): two.add(n); continue
                x = int(a, 16)
                if EVERY.setdefault(n, x) != x: two.add(n)
        for n in two: EVERY.pop(n, None)
    return ALL

class Coff:
    def __init__(s, d):
        s.d = d; big = d[:4] == b'\0\0\xff\xff'
        if big: n, at, cnt = struct.unpack_from('<III', d, 44); hdr = 56; w = 20
        else: n, _, at, cnt, opt = struct.unpack_from('<HIIIH', d, 2); hdr = 20 + opt; w = 18
        st = at + w * cnt; plain = steady(); s.syms = {}; i = 0
        def text(o): return d[st + o:d.index(b'\0', st + o)].decode('latin-1')
        while i < cnt:
            o = at + w * i; nm = text(struct.unpack_from('<I', d, o + 4)[0]) if d[o:o + 4] == b'\0\0\0\0' else d[o:o + 8].rstrip(b'\0').decode('latin-1')
            v, sec, ty, cl, aux = struct.unpack_from('<IihBB' if big else '<IhHBB', d, o + 8); ax = d[o + w:o + 2 * w] if aux else b''
            s.syms[i] = (plain(nm.replace('f4anon@', '?A0x00000000@')), v, sec, cl, ax, ty); i += 1 + aux
        s.sec = [None]
        for k in range(n):
            o = hdr + 40 * k; nm = d[o:o + 8].rstrip(b'\0').decode('latin-1'); nm = text(int(nm[1:])) if nm[:1] == '/' and nm[1:].isdigit() else nm
            size, raw, rel, _, nrel, _, fl = struct.unpack_from('<IIIIHHI', d, o + 16); first = 0
            if fl & 0x01000000 and nrel == 0xffff: nrel = struct.unpack_from('<I', d, rel)[0]; first = 1
            s.sec.append((nm, size, d[raw:raw + size] if raw and not fl & 0x80 else None, [struct.unpack_from('<IIH', d, rel + 10 * j) for j in range(first, nrel)], fl))

class Elf:
    """One relocatable AArch64 object: .text, .rodata, .data (also constants that hold pointers) and .bss."""
    N = ('.text', '.rodata', '.data', '.bss')
    def __init__(s): s.pd = []; s.codes = {}; s.b = {n: bytearray() for n in s.N[:3]}; s.bss = 0; s.rel = {n: [] for n in s.N[:3]}; s.names = {}; s.sym = []; s.str = bytearray(b'\0')
    def place(s, n, data, size, align):
        if n == '.bss': s.bss = (s.bss + align - 1) & -align; at = s.bss; s.bss += size; return at
        b = s.b[n]; b += (b'\x1f\x20\x03\xd5' * 4 if n == '.text' else b'\0' * 16)[:(-len(b)) % min(align, 16)]; b += b'\0' * ((-len(b)) % align); at = len(b); b += data; return at
    def ext(s, name):
        if name not in s.names: s.names[name] = len(s.sym); s.sym.append([name, 0, 0, 0])
        return s.names[name]
    def define(s, name, n, at, size=0):
        i = s.ext(name); s.sym[i][1:] = [s.N.index(n) + 1, at, size]
    def unwind(s, codes):
        """The place in .rodata of a function's unwind codes; many functions share the same ones."""
        if codes not in s.codes: s.codes[codes] = s.place('.rodata', codes, len(codes), 4)
        return s.codes[codes]
    def pdata(s):
        """f4_pdata and its relocations: (function, its unwind codes or the packed form of them) in the order of the code; the end of the code has 0."""
        b = bytearray(); r = []
        for at, x, w in sorted(set(s.pd)) + [(len(s.b['.text']), None, 0)] * bool(s.pd):
            r.append((len(b), 261, 1, at)); r += [] if x is None else [(len(b) + 4, 261, 2, x)]; b += struct.pack('<II', 0, w)
        return [bytes(b), b''.join(struct.pack('<QIIq', o, t, y, a) for o, t, y, a in r)]
    def write(s, path):
        def name(n): o = len(s.str); s.str.extend(n.encode('latin-1') + b'\0'); return o
        sect = [struct.pack('<IBBHQQ', 0, 3, 0, i + 1, 0, 0) for i in range(4)]; tab = b'\0' * 24 + b''.join(sect); nl = 5
        for n, sh, at, size in s.sym: tab += b'' if False else struct.pack('<IBBHQQ', name(n), 0x12 if sh == 1 else 0x10, 0, sh, at, size)
        shn = [b'', b'.text', b'.rodata', b'.data', b'.bss', b'.rela.text', b'.rela.rodata', b'.rela.data', b'.symtab', b'.strtab', b'.shstrtab', b'.note.GNU-stack', b'f4_pdata', b'.relaf4_pdata']; shs = b''; no = []
        for n in shn: no.append(len(shs)); shs += n + b'\0'
        body = [b'', bytes(s.b['.text']), bytes(s.b['.rodata']), bytes(s.b['.data']), b'']
        body += [b''.join(struct.pack('<QIIq', o, t, (y + 1 if y < 4 else y - 4 + nl) if True else 0, a) for o, t, y, a in s.rel[n]) for n in s.N[:3]] + [tab, bytes(s.str), shs, b''] + s.pdata()
        ty = [0, 1, 1, 1, 8, 4, 4, 4, 2, 3, 3, 1, 1, 4]; fl = [0, 6, 2, 3, 3, 0x40, 0x40, 0x40, 0, 0, 0, 0, 2, 0x40]; link = [0] * 5 + [8] * 3 + [9, 0, 0, 0, 0, 8]; info = [0] * 5 + [1, 2, 3, nl, 0, 0, 0, 0, 12]; ent = [0] * 5 + [24] * 4 + [0] * 4 + [24]
        off = 64; out = bytearray(64); hs = []
        for i, x in enumerate(body):
            pad = (-len(out)) % 16; out += b'\0' * pad; hs.append(struct.pack('<IIQQQQIIQQ', no[i], ty[i], fl[i], 0, len(out) if i else 0, s.bss if i == 4 else len(x), link[i], info[i], 16 if 0 < i < 5 else 4 if i == 12 else (8 if i else 0), ent[i])); out += x
        out += b'\0' * ((-len(out)) % 8); sho = len(out); out += b''.join(hs)
        out[:64] = struct.pack('<16sHHIQQQIHHHHHH', b'\x7fELF\x02\x01\x01' + b'\0' * 9, 1, 183, 1, 0, 0, sho, 0, 64, 0, 0, 64, len(hs), 10); Path(path).write_bytes(out)

HANDLER = {'__CxxFrameHandler3': 1, '__C_specific_handler': 2}   # a function's frame handler, as a number instead of its address
def codes(d, o):
    """The unwind record at d[o:]: None when it names a handler, or else its unwind codes with nothing about epilogues and the length (0): a throw is never in one."""
    w, = struct.unpack_from('<I', d, o); at = o + 4; n, c = w >> 22 & 31, w >> 27
    if w >> 20 & 1: return None
    if not n and not c: x, = struct.unpack_from('<I', d, at); at += 4; n, c = x & 0xffff, x >> 16 & 255
    at += 0 if w >> 21 & 1 else 4 * n; return struct.pack('<I', 1 << 21 | c << 27 if c < 32 else 1 << 21) + (b'' if c < 32 else struct.pack('<I', c << 16)) + d[at:at + 4 * c]

LOCAL = {'.text': 0, '.rodata': 1, '.data': 2, '.bss': 3}   # a relocation's symbol: 0-3 are the sections themselves, 4 and up the named ones

def ldst(w):
    sz = w >> 30; return (299, 4) if w >> 26 & 1 and sz == 0 and w >> 23 & 1 else ((278, 284, 285, 286)[sz], sz)

def same(n): return re.sub(r'_f4x\d+_\d+(?=@|$)', '', n).replace('$E?', '$1?')   # repair.py's own names; a reference as template argument, written in two ways
def loose(n): return re.sub(r'(?<=@)\d@', '@', re.sub(r'QEA(?=[VUXDHIEMN])', 'PEA', same(n)))                            # a struct first named in a parameter list: in which namespace it is

TABLES = {}; SEEN = {}   # the game's virtual tables by readable name (vtables.py)
def tables(names):
    """{name: image offset} for those of these ??_7 names that are a table of the game"""
    import vtables
    if not TABLES: TABLES.update({(vtables.amp(a), vtables.amp(b)): t for a, b, t in json.loads(vtables.OUT.read_text())})
    new = [n for n in names if n not in SEEN]
    if new:
        r = vtables.undname(new)
        for n in new: SEEN[n] = TABLES.get(vtables.key(r.get(n, '')) or ('', '?'))
    return {n: SEEN[n] for n in names if SEEN[n] is not None}

TLS = {'g_uiMemCtx_141c81d10': 0x146a8c9c0}
def convert(unit, path, e, notes):
    """Add one object to e; returns the addresses of the functions it defines."""
    c = Coff(Path(path).read_bytes()); plain = steady(); own = {plain(f['symbol']): int(f['address'], 16) for f in unit['functions']}; known = {}
    for n, a in unit['symbols'].items(): known[plain(n)] = int(a if isinstance(a, str) else a[0], 16)
    fs = allf(); at = {}; done = {}; todo = []; alike = {same(n): a for n, a in own.items()}; there = [(nm, sec, v) for nm, v, sec, cl, ax, ty in c.syms.values() if sec > 0 and cl in (2, 3) and not nm.startswith('.')]
    for nm, sec, v in there:
        if nm in own and own[nm] not in done: done[own[nm]] = (sec, v); todo.append(sec)
    for nm, sec, v in there:
        a = alike.get(same(nm))
        if a is not None and a not in done: done[a] = (sec, v); todo.append(sec); own.setdefault(same(nm), a)
    for n, a in list(own.items()):
        if a in done: continue
        k = {(nm, sec, v) for nm, sec, v in there if loose(nm) == loose(n)}
        if len(k) == 1: nm, sec, v = k.pop(); done[a] = (sec, v); todo.append(sec); own.setdefault(same(nm), a)
    game = tables([nm for nm, v, sec, cl, ax, ty in c.syms.values() if nm.startswith('??_7') and nm not in known and nm not in EVERY])
    for n, a in list(own.items()):   # by prefix: a static function that repair.py gave one more parameter
        m = re.match(r'(\?[\w@$?]+@@S)A\w+XZ$', n)
        if a in done or not m: continue
        k = {(nm, sec, v) for nm, sec, v in there if nm.startswith(m[1]) and 'f4_here' in nm}
        if len(k) == 1: nm, sec, v = k.pop(); done[a] = (sec, v); todo.append(sec); own[same(nm)] = a
    if len(own) == 1 and not done:   # one function in the file, and one there of its name: only a type in it is called differently
        n, a = next(iter(own.items())); h = re.match(r'\?\w+@', n); k = {(nm, sec, v) for nm, sec, v in there if h and nm.startswith(h[0])}
        if len(k) == 1: nm, sec, v = k.pop(); done[a] = (sec, v); todo.append(sec); own[same(nm)] = a
    for n, a in list(own.items()):   # a lambda in it: clang says in which function it is
        if a in done or '<lambda' not in n: continue
        k = {(nm, sec, v) for nm, sec, v in there if '<lambda' in nm and nm.split('<lambda')[0] == n.split('<lambda')[0]}
        if len(k) == 1: nm, sec, v = k.pop(); done[a] = (sec, v); todo.append(sec); own[same(nm)] = a
    lamb = collections.defaultdict(set)
    for n, a in known.items():
        if '<lambda' in n: lamb[n.split('<lambda')[0]].add(a)
    near_ = {}
    def target(i):
        """('f', address) | ('d', image offset) | ('s', section, offset) | ('x', name)"""
        nm, v, sec, cl, ax, ty = c.syms[i]
        if cl == 105 and ax: return target(struct.unpack_from('<I', ax)[0]) if sec <= 0 else ('s', sec, v)   # weak external: its default
        tls = nm.startswith('__emutls_v.'); key = nm[11:] if tls else nm; key = re.sub(r'_f4x\d+_\d+(?=@|$)', '', key)   # repair.py's own names
        if tls:   # a thread variable, also one the file itself defines: its place in the game's .tls section is in its name, or in this list
            m = re.search(r'_(146a[89][0-9a-f]{4})(?=@|$)', key); v_ = int(m[1], 16) if m else next((x for n, x in TLS.items() if n in key), None)
            if v_: return 'd', v_ - BASE
        if key in own and own[key] in done and not tls: return 'f', own[key]
        a = known.get(key)
        if a is None and (sec <= 0 or nm.startswith(('??_7', '??_8', '??_R', '??_C'))): a = EVERY.get(key)
        if a is None and sec <= 0 and '<lambda' in key and len(lamb.get(key.split('<lambda')[0], ())) == 1: a = next(iter(lamb[key.split('<lambda')[0]]))
        if a is None and sec <= 0 and key.startswith('?'):   # only the namespace of a class first named in a parameter list is another one
            if not near_: near_.update({loose(n): None if loose(n) in near_ else x for n, x in known.items() if n.startswith('?')})
            a = near_.get(loose(key))
        if a is None and key in game: notes['tables']['of the game'] += 1; return 'd', game[key]
        if a is not None:
            if a in fs: return 'f', a
            if not TEXT[0] <= a < TEXT[1]: return 'd', a - BASE
            if sec <= 0: return 'f', a
        if sec > 0: return 's', sec, v
        m = re.match(r'\??(?:FUN|DAT|g)_(14[0-9a-f]{7})(?=@|$)', key) or tls and re.search(r'_(146a[89][0-9a-f]{4})(?=@|$)', key)
        if m: a = int(m[1], 16); return ('f', a) if TEXT[0] <= a < TEXT[1] else ('d', a - BASE)
        return 'x', ('__emutls_v.' if tls else '') + key
    made = {}   # "dynamic initializer for V" that clang worked out itself: the function becomes a copy of V's finished value to its place in the game
    for n, a in own.items():
        if a in done or not n.startswith('??__E'): continue
        v = n[5:n.rindex('@@YAXXZ')] if n.endswith('@@YAXXZ') else None
        if not v: continue
        for nm, val, sec, cl, ax, ty in c.syms.values():
            if sec > 0 and (nm == v or nm.startswith('?' + v + '@@3') or nm.startswith('?' + v + '@3') or nm.startswith(v + '@@3')) and nm in known and not c.sec[sec][0].startswith('.text'): made[a] = (known[nm], sec, val, c.sec[sec][1] - val); todo.append(sec); break
    keep = {}; late = []; pd = collections.defaultdict(list)   # code section: its functions' (offset, section and offset of the unwind record or None, the packed form)
    for nm, size, data, rels, fl in c.sec[1:]:
        if nm != '.pdata' or not data: continue
        by = {o: c.syms[y] for o, y, t in rels}
        for o in range(0, size, 8):
            f, x = by[o], by.get(o + 4); b, w = struct.unpack_from('<II', data, o); pd[f[2]].append((f[1] + b, x and (x[2], x[1] + w), 0 if x else w))
    while todo:
        k = todo.pop()
        if k in keep: continue
        nm, size, data, rels, fl = c.sec[k]; al = 1 << max((fl >> 20 & 15) - 1, 0)
        rl = [(o, t, ('h', HANDLER[c.syms[y][0]]) if t == 2 and c.syms[y][0] in HANDLER else target(y)) for o, y, t in rels]
        kind = '.text' if nm.startswith('.text') else '.bss' if data is None else '.data' if fl & 0x80000000 or any(t == 14 for _, t, _ in rl) else '.rodata'
        keep[k] = (kind, e.place(kind, data, size, max(al, 4 if kind == '.text' else 1)), rl); todo += [t[1] for _, _, t in rl if t[0] == 's']
        for at_, x, w in pd.get(k, ()) if kind == '.text' else ():
            u = x and codes(c.sec[x[0]][2], x[1])
            if x and u is None: todo.append(x[0]); late.append((keep[k][1] + at_, x))
            else: e.pd.append((keep[k][1] + at_, x and e.unwind(u), w))
    for p, x in late: e.pd.append((p, keep[x[0]][1] + x[1], 0))
    own7 = {sec for nm, v, sec, cl, ax, ty in c.syms.values() if sec > 0 and nm.startswith('??_7')}
    parts = collections.defaultdict(list)   # what is called only while an exception passes is counted apart
    for nm, v, sec, cl, ax, ty in c.syms.values():
        if sec > 0 and cl in (2, 3) and not nm.startswith(('.', '$')) and (cl == 2 or nm.startswith('?')): parts[sec].append((v, nm.startswith(('?dtor$', '?catch$', '?filt$', '?fin$'))))
    for x in parts.values(): x.sort()
    def passing(k, o): i = bisect.bisect(parts[k], (o, True)) - 1; return i >= 0 and parts[k][i][1]
    near = set(); go = [s for s, v in done.values()] + [m[1] for m in made.values()]; late_ = []; kind_ = 'direct'
    while go or late_:
        if not go: go, late_, kind_ = late_, [], 'passing'
        k = go.pop()
        if k in near or k in own7 or k not in keep: continue
        near.add(k)
        for o, _, t in keep[k][2]:
            p = kind_ if kind_ == 'passing' or not passing(k, o) else 'passing'
            if t[0] == 'x': notes[p][t[1]] += 1
            elif t[0] == 's': (go if p == kind_ else late_).append(t[1])
    for k in own7 & set(keep): notes['own tables'][next(nm for nm, v, sec, cl, ax, ty in c.syms.values() if sec == k and nm.startswith('??_7'))] += 1
    for k, (kind, base, rl) in keep.items():
        for o, t, to in rl:
            buf = e.b[kind]; p = base + o
            if to[0] == 'f': y, add = 4 + e.ext('f_%x' % to[1]), 0
            elif to[0] == 'd': y, add = 4 + e.ext('f4_image'), to[1]
            elif to[0] == 'x': y, add = 4 + e.ext(to[1]), 0; notes['x'][to[1]] += 1
            elif to[0] == 'h': struct.pack_into('<I', buf, p, to[1]); continue
            else:
                if to[1] not in keep: notes['dropped'][c.sec[to[1]][0]] += 1; continue
                y, add = LOCAL[keep[to[1]][0]], keep[to[1]][1] + to[2]
            if t == 14: q = struct.unpack_from('<q', buf, p)[0]; struct.pack_into('<Q', buf, p, 0); e.rel[kind].append((p, 257, y, add + q)); continue
            w = struct.unpack_from('<I', buf, p)[0]
            if t == 7 and to[0] == 'd':   # the game's address is not aligned as this instruction needs: do it in a few instructions elsewhere
                r, sh = ldst(w); off = add + ((w >> 10 & 0xfff) << sh)
                if off & (1 << sh) - 1:
                    x = 17 if w & 31 == 16 or w >> 5 & 31 == 16 else 16; rn = w >> 5 & 31; tb = e.b['.text']; q = len(tb); notes['unaligned']['%d bytes' % (1 << sh)] += 1
                    tb += struct.pack('<5I', 0xf81f0fe0 | x, 0x91000000 | rn << 5 | x, w & ~(0xfff << 10 | 31 << 5) | x << 5, 0xf84107e0 | x, 0x14000000 | (p + 4 - q - 16 >> 2) & 0x3ffffff)
                    e.rel['.text'].append((q + 4, 277, y, off)); struct.pack_into('<I', e.b['.text'], p, 0x14000000 | (q - p >> 2) & 0x3ffffff); continue
            if t == 3: im = w & 0x3ffffff; add += (im - (im >> 25 << 26)) * 4; w &= ~0x3ffffff; r = 283
            elif t in (4, 5): im = (w >> 5 & 0x7ffff) << 2 | w >> 29 & 3; add += im - (im >> 20 << 21); w &= ~(0x7ffff << 5 | 3 << 29); r = 275 if t == 4 else 274
            elif t == 6: add += w >> 10 & 0xfff; w &= ~(0xfff << 10); r = 277
            elif t == 7: r, sh = ldst(w); add += (w >> 10 & 0xfff) << sh; w &= ~(0xfff << 10)
            elif t == 15: im = w >> 5 & 0x7ffff; add += (im - (im >> 18 << 19)) * 4; w &= ~(0x7ffff << 5); r = 280
            elif t == 16: im = w >> 5 & 0x3fff; add += (im - (im >> 13 << 14)) * 4; w &= ~(0x3fff << 5); r = 279
            elif t in (2, 17): add += w - (w >> 31 << 32); w = 0; r = 261   # 2: from the image's base, now from the field itself
            else: notes['relocation'][t] += 1; continue
            struct.pack_into('<I', buf, p, w); e.rel[kind].append((p, r, y, add))
    for a, (sec, v) in done.items(): e.define('f_%x' % a, keep[sec][0], keep[sec][1] + v)
    for a, (dst, sec, val, size) in made.items():
        kind, base = keep[sec][:2]; q = e.place('.text', struct.pack('<7I', 0x90000000, 0x91000000, 0x90000001, 0x91000021, 0x52800002 | (size & 0xffff) << 5, 0x72a00002 | (size >> 16) << 5, 0x14000000), 28, 4)
        e.rel['.text'] += [(q, 275, 4 + e.ext('f4_image'), dst - BASE), (q + 4, 277, 4 + e.ext('f4_image'), dst - BASE), (q + 24, 283, 4 + e.ext('memcpy'), 0)]
        e.rel['.text'] += [(q + 8, 275, LOCAL[kind], base + val), (q + 12, 277, LOCAL[kind], base + val)]; e.define('f_%x' % a, '.text', q); notes['made']['start-up copies'] += 1
    return set(done) | set(made)

READABLE = {}
def nowhere(notes):
    """the C++ names that code calls and for which nobody has an address (what names.py finds later is not among them)"""
    import vtables
    if not READABLE: READABLE.update(json.loads((vtables.OUT.parent / 'readable.json').read_text()))
    n = [x for x in notes['direct'] if x.startswith('?')]; r = vtables.undname(n) if n else {}
    return {x for x in n if vtables.plain(r.get(x, x)) not in READABLE}
def parts_of(u, t, k):
    """arm.build(), once more with what the original calls kept as calls (arm.others) when an inlined body leads to a function that is nowhere"""
    def look(parts):
        n = collections.defaultdict(collections.Counter); have = set(); e = Elf()
        for mine, o, log in parts:
            if o: have |= convert(dict(u, functions=[f for f in u['functions'] if int(f['address'], 16) in mine]), o, e, n)
        return have, nowhere(n)
    parts = arm.build(u, t / ('%d.o' % k)); have, bad = look(parts)
    miss = [(f['address'][2:], f['symbol']) for f in u['functions'] if int(f['address'], 16) not in have and any(o and int(f['address'], 16) in mine for mine, o, log in parts) and not re.match(r'\?\?_', f['symbol'])]
    if miss:
        v = dict(u, want=miss); p2 = arm.build(v, t / ('%d.w.o' % k)); h2, b2 = look(p2)
        if h2 > have: parts, have, bad, u = p2, h2, b2, v
    if bad:
        p2 = arm.build(dict(u, apart=True), t / ('%d.a.o' % k)); h2, b2 = look(p2)
        if h2 >= have and len(b2) < len(bad): return p2
    return parts

def batch(j):
    n, us = j; t = Path(tempfile.mkdtemp(prefix='f4arm')); e = Elf(); notes = collections.defaultdict(collections.Counter); have = set(); lost = {}
    try:
        for k, u in enumerate(us):
            try: parts = parts_of(u, t, k)
            except Exception as x: parts = [({int(f['address'], 16) for f in u['functions']}, None, 'error: ' + repr(x)[:200])]
            for mine, o, log in parts:
                got = set()
                if o:
                    sub = dict(u, functions=[f for f in u['functions'] if int(f['address'], 16) in mine and int(f['address'], 16) not in have]); got = convert(sub, o, e, notes); have |= got; o.unlink()
                m = re.search(r'error: (.*)', log or ''); why = 'its name is not in the object' if o else (m[1] if m else (log or '')[-150:])
                for a in mine - got - have: lost['%x' % a] = [u['source'], why[:200]]
        e.write(OUT / (n + '.o')); need = {s[0] for s in e.sym if s[1] == 0}
        (OUT / (n + '.json')).write_text(json.dumps(dict(have=sorted('%x' % a for a in have), need=sorted(need), lost=lost, notes={k: dict(v) for k, v in notes.items()})))
    finally: shutil.rmtree(t, ignore_errors=True)
    return n, len(have), len(lost)

if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--batch', type=int, default=40); p.add_argument('--jobs', type=int, default=8); p.add_argument('--every', type=int, default=1); p.add_argument('--force', action='store_true'); p.add_argument('--functions', help='only the files with the functions (offsets) in this list, as batches aNNNN'); a = p.parse_args()
    OUT.mkdir(parents=True, exist_ok=True); us = arm.units()[::a.every]; allf(); L = 'b'
    if a.functions: w = {int(l.split()[0], 16) + BASE for l in open(a.functions)}; us = [u for u in us if any(int(f['address'], 16) in w for f in u['functions'])]; L = 'a'
    t0 = time.time(); js = [(L + '%04d' % (i // a.batch), us[i:i + a.batch]) for i in range(0, len(us), a.batch)]
    js = [j for j in js if a.force or not (OUT / (j[0] + '.json')).exists()]; h = l = 0
    with ProcessPoolExecutor(a.jobs) as pool:
        for i, (n, x, y) in enumerate(pool.map(batch, js), 1):
            h += x; l += y
            if i % 20 == 0 or i == len(js): print('%d of %d batches, %d functions built, %d not, %d s' % (i, len(js), h, l, time.time() - t0), flush=True)
