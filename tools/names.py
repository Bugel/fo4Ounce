#!/usr/bin/env python3
"""names.py: find the game's address for the names the units' own lists do not give. f4_decomp wraps classes in namespaces of its own (f4m_<address>), so the
same function has several names; compared in readable form without those namespaces they are one. Writes gen/names.ld (used when linking) and gen/names.json."""
import json, re, struct, bisect, subprocess, sys, os, collections
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
GEN = arm.HERE / 'gen'; BASE = 0x140000000
def readable(names):
    names = sorted(names); r = subprocess.run(['llvm-undname'], input='\n'.join(names) + '\n', capture_output=True, text=True).stdout.split('\n'); out = {}; it = iter([x for x in r if x])
    for a in it:
        b = next(it, '')
        if b.startswith('error'): continue
        out[a] = re.sub(r'\s+', ' ', re.sub(r"`anonymous namespace'::|`anonymous-namespace'::|f4anon::", '', re.sub(r'\bf4m_\w+::', '', b)))
    return out
WIDE = {'wcslen': 'f4wlen', 'wcscmp': 'f4wcmp', 'fputc': 'f4ptc', 'fputs': 'f4pts', 'puts': 'f4ps', 'putchar': 'f4pchar'}   # 2-byte characters on Windows, 4 here, and a FILE of our own (f4_stdio.c): never the C library's
SAFE = bytes.maketrans(b'@?', b'.$')   # the Switch's linker reads @ in a name as a version: the objects, stubs.S and names.ld have these instead
def safe(n): return n.replace('@', '.').replace('?', '$')
def steps(elf, bad):
    """Correct the finished objects (doing it again changes nothing): the wide-character names, and the functions that use data whose place is unknown are taken back."""
    back = set()
    for p in sorted(elf.glob('*.json')):
        d = json.loads(p.read_text()); need = set(d['need']); o = p.with_suffix('.o'); w = {k: v for k, v in WIDE.items() if k in need}; lost = bad & need
        b = bytearray(o.read_bytes()); sho, = struct.unpack_from('<Q', b, 40); sec = [struct.unpack_from('<IIQQQQIIQQ', b, sho + 64 * i) for i in range(12)]; str_, tab = sec[9][4], sec[8]; was = bytes(b[str_:str_ + sec[9][5]]); now = was.translate(SAFE); b[str_:str_ + len(now)] = now; lost = {safe(n) for n in lost}
        if not w and not lost:
            if was != now: o.write_bytes(b)
            continue
        for k, v in w.items():
            at = b.find(b'\0' + k.encode() + b'\0', str_, str_ + sec[9][5]); assert at > 0; b[at + 1:at + 1 + len(v)] = v.encode()
        sym = []
        for i in range(tab[5] // 24):
            n, inf, oth, sh, val, size = struct.unpack_from('<IBBHQQ', b, tab[4] + 24 * i); sym.append((b[str_ + n:b.index(0, str_ + n)].decode('latin-1'), sh, val))
        fs = sorted((v, n) for n, sh, v in sym if sh == 1 and n.startswith('f_14')); rel = [struct.unpack_from('<QIIq', b, sec[5][4] + 24 * i) for i in range(sec[5][5] // 24)]; at0 = {r[0] for r in rel}
        for off, ty, y, add in rel:
            if sym[y][0] not in lost: continue
            v, n = fs[bisect.bisect(fs, (off, '~')) - 1]
            if n in back: continue
            
            for q, r in enumerate(rel):   # nothing may be filled in over it
                if r[0] == v: struct.pack_into('<I', b, sec[5][4] + 24 * q + 8, 0)
            struct.pack_into('<I', b, sec[1][4] + v, 0xd43e9dc0); back.add(n)   # brk #0xf4ee
        o.write_bytes(b); d['need'] = sorted((need - set(w)) | set(w.values())); d['back'] = sorted(set(d.get('back', [])) | {n[2:] for n in back if n[2:] in d['have']}); p.write_text(json.dumps(d))
    return back
def main():
    plain = lambda n: n.replace('f4anon@', '')
    known = collections.defaultdict(collections.Counter)
    for u in arm.units():
        for f in u['functions']: known[f['symbol']][int(f['address'], 16)] += 1000
        for n, a in u['symbols'].items(): known[n][int(a if isinstance(a, str) else a[0], 16)] += 1
    want = set()
    for p in Path(os.environ.get('F4_ELF', arm.HERE / 'out/elf')).glob('*.json'): want |= {n for n in json.loads(p.read_text())['need'] if not re.match(r'f_14[0-9a-f]{7}$|f4_image$|__imp_', n)}
    kr = readable({n for n in known if n.startswith('?')}); table = collections.defaultdict(collections.Counter)
    for n, r in kr.items(): table[r].update(known[n])
    wr = readable({n for n in want if n.startswith('?')}); got, many = {}, []
    for n in sorted(want):
        c = known.get(n) or table.get(wr.get(n))
        if not c: continue
        if len(c) > 1: many.append((n, dict(c))); continue
        got[n] = next(iter(c))
    H = GEN / 'homes.json'   # tools/homes.py: found by comparing calls with the original's
    if H.exists(): got.update({n: a for n, a in json.loads(H.read_text()).items() if n in want})
    import homes_data; got.update({n: a for n, a in homes_data.NAMES.items() if n in want}); many = [x for x in many if x[0] not in got]   # found by hand
    W = GEN / 'passing.json'; W = json.loads(W.read_text()) if W.exists() else {}; got.update({n: a for n, a in W.items() if a and n in want and n not in got})   # tools/homes_passing.py: called only while an exception passes
    left = want - set(got); lr = {n: wr.get(n, '') for n in left}   # data has no brackets in its readable name
    bad = {n for n, r in lr.items() if r and '(' not in r and '__cdecl' not in r and "`vftable'" not in r} | (left & {'_pcre_OP_lengths', '_pcre_utf8_table4', 'pcre_malloc', 'pcre_free'})
    back = steps(Path(os.environ.get('F4_ELF', arm.HERE / 'out/elf')), bad); print(len(bad), 'data names without a place,', len(back), 'functions taken back for them')
    print(len(want), 'names,', len(got), 'found,', len(many), 'with several addresses')
    json.dump({'got': got, 'bad': sorted(bad), 'many': [[n, {hex(a): k for a, k in c.items()}] for n, c in many], 'left': sorted(want - set(got) - {n for n, _ in many})}, open(GEN / 'names.json', 'w'), indent=0)
main()
