#!/usr/bin/env python3
"""regs.py: from the original's code, which argument registers every function really reads, its own or handed on untouched to a function it calls, and
where the value it leaves in rax comes from. f4_decomp's prototypes often leave out arguments and results that happen to sit in the right register;
that works on x86 and is luck on ARM. Reads out/x86/*.s (objdump), writes out/regs.pickle: address -> (needs, forwards, result)."""
import re, sys, os, pickle, bisect
from multiprocessing import Pool
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
OUT = arm.HERE / 'out'
KEEPS = {0x142936cc0, 0x1429377c0}   # __chkstk and __security_check_cookie leave the argument registers and rax as they are
REG = {}
for i, names in enumerate((('rcx', 'ecx', 'cx', 'cl', 'ch'), ('rdx', 'edx', 'dx', 'dl', 'dh'), ('r8', 'r8d', 'r8w', 'r8b'), ('r9', 'r9d', 'r9w', 'r9b'))):
    for n in names: REG[n] = i
for i in range(4): REG['xmm%d' % i] = 4 + i
TOK = re.compile(r'\b(?:r[cd]x|e[cd]x|[cd][xlh]|r[89][dwb]?|xmm[0-3])\b'); RAX = re.compile(r'\b(?:rax|eax|ax|al)\b')
WRITES = re.compile(r'^(mov|movzx|movsx|movsxd|lea|movaps|movups|movss|movsd|movd|movq|movabs|pop|cvt\w+|sqrt\w+|movdqa|movdqu|set\w+|pshufd|rcp\w+|rsqrt\w+)$')
def parts(ops):
    d = 0
    for i, c in enumerate(ops):
        if c == '[': d += 1
        elif c == ']': d -= 1
        elif c == ',' and not d: return ops[:i], ops[i + 1:]
    return ops, ''
def one(a, ins):
    """ins: [(address, mnemonic, operands)] of one function -> (own needs, [(callee, registers still as at entry)], results)"""
    at = {x[0]: i for i, x in enumerate(ins)}; state = {}; todo = [(0, 0xff, 'none')]; need = 0; fwd = {}; res = set(); used = set(); switch = []; end = len(ins)
    # a function with "..." stores rdx, r8 and r9 (what is not named) in its caller's frame first, used or not
    home = {}
    for i, (_, m, ops) in enumerate(ins[:12]):
        h = re.match(r'QWORD PTR \[(?:rsp|rax|r11)\+0x(8|10|18|20)\],(rcx|rdx|r8|r9)$', ops) if m == 'mov' else None
        if h: home[REG[h[2]]] = i
        elif m in ('call', 'ret') or m[0] == 'j': break
    dots = set(home.values()) if {2, 3} <= set(home) and any(m == 'lea' and re.search(r'\[(?:rsp|rbp|rax|r11)[+-]', o) for _, m, o in ins) else set()
    if len(home) == 4 or not dots: dots = {i for r, i in home.items() if r} if dots else set()
    while todo or switch:
        if not todo:
            live, rax = switch.pop(); todo += [(i, live, rax) for i in range(1, end) if i not in state and (ins[i - 1][1] in ('jmp', 'ret', 'int3', 'nop') or ins[i - 1][1] == 'repz')]
            continue
        i, live, rax = todo.pop()
        while i < end:
            old = state.get(i)
            if old and old[0] & live == live and rax in old[1]: break
            state[i] = ((old[0] | live) if old else live, (old[1] if old else frozenset()) | {rax}); live = state[i][0]
            ad, m, ops = ins[i]; dst, src = parts(ops)
            if i in dots: i += 1; continue
            if m in ('call', 'jmp') or m[0] == 'j':
                t = re.match(r'0x([0-9a-f]+)', ops); t = int(t[1], 16) if t else None
                if t is None:
                    for k in TOK.findall(ops): need |= live & 1 << REG[k]
                if m == 'call' and t in KEEPS: i += 1; continue
                if m == 'call': fwd[t, i] = fwd.get((t, i), 0) | live; live = 0; rax = t or 'call'; i += 1; continue
                if t in at: todo.append((at[t], live, rax))
                elif t is None and m == 'jmp' and '[' not in ops and i and ins[i - 1][1] == 'add': switch.append((live, rax))   # a switch: its cases are the blocks nothing else leads to
                elif m == 'jmp': fwd[t, i] = fwd.get((t, i), 0) | live; res.add(t or 'jump')
                else: fwd[t, i] = fwd.get((t, i), 0) | live
                if m == 'jmp': break
                i += 1; continue
            if m in ('ret', 'repz') and 'ret' in m + ops: res.add(rax); break
            if m in ('int3', 'ud2'): break
            d_ = dst.strip(); full = '0xff' if re.match(r'(?:[abcd]l|[sd]il|[sb]pl|r\d+b)$', d_) else '0xffff' if re.match(r'(?:[abcd]x|[sd]i|r\d+w)$', d_) else '0xffffffff' if re.match(r'(?:e|r\d+d)', d_) else '0x' + 'f' * 16
            same = m in ('xor', 'sub', 'xorps', 'pxor', 'xorpd', 'sbb', 'pcmpeqb', 'pcmpeqw', 'pcmpeqd') and d_ == src.strip() or '[' not in dst and (m == 'or' and src.strip() == full or m == 'and' and src.strip() == '0x0')   # `or edx,-1' is a short `mov edx,-1'
            rd = TOK.findall(src); wr = []
            if '[' in dst or not WRITES.match(m) and not same: rd += TOK.findall(dst)
            if same: rd = []
            if m == 'sbb' and same: rd = []
            if '[' not in dst and m not in ('cmp', 'test', 'push', 'comiss', 'ucomiss', 'comisd', 'ucomisd', 'bt', 'nop'): wr = TOK.findall(dst)
            if type(rax) is int and (RAX.search(src) or RAX.search(dst) and ('[' in dst or not WRITES.match(m))) and not same: used.add(rax)
            for k in rd: need |= live & 1 << REG[k]
            if m == 'xchg': wr += TOK.findall(src)
            if m in ('cdq', 'cqo', 'mul', 'imul', 'div', 'idiv', 'rdtsc') and not src: live &= ~2
            if m.startswith('rep'): need |= live & 1; live &= ~1
            for k in wr: live &= ~(1 << REG[k])
            if ('[' not in dst and RAX.search(dst) and m not in ('cmp', 'test', 'push', 'nop')) or m in ('cdqe', 'mul', 'div', 'idiv', 'lock') or m == 'imul' and not src: rax = 'made'
            i += 1
    return need, [(t, l) for (t, i), l in fwd.items()], res, bool(dots), used
def part(p):
    fs = sorted((int(f['address'], 16), f['size']) for u in arm.units() for f in u['functions']); starts = [a for a, _ in fs]; r = {}; cur = None; ins = []; stop = 0
    for l in open(p):
        if l[:3] != '   ' or l[12:13] != ':' and ':' not in l[:16]: continue
        ad, _, x = l.partition(':'); ad = int(ad, 16)
        if cur is None or ad >= stop:
            if cur is not None and ins: r[cur] = one(cur, ins)
            k = bisect.bisect_right(starts, ad) - 1
            if k < 0 or ad >= starts[k] + fs[k][1]: cur = None; ins = []; stop = 0; continue
            cur = starts[k]; stop = cur + fs[k][1]; ins = []
        w = x.split('#', 1)[0].split(None, 1)
        if w and w[0].startswith('rex') and len(w) > 1: w = w[1].split(None, 1)
        if w:
            if w[0] in ('lock', 'repz', 'rep', 'repnz', 'data16') and len(w) > 1 and w[1].strip() != 'ret': w = w[1].split(None, 1) if w[0] != 'rep' else ['rep', w[1]]
            ins.append((ad, w[0], w[1].strip() if len(w) > 1 else ''))
    if cur is not None and ins: r[cur] = one(cur, ins)
    return r
if __name__ == '__main__':
    R = {}
    with Pool(3) as pool:
        for r in pool.imap_unordered(part, sorted(str(p) for p in (OUT / 'x86').glob('*.s'))): R.update(r)
    need = {a: v[0] for a, v in R.items()}; back = {}
    for a, v in R.items():
        for t, l in v[1]:
            if t: back.setdefault(t, []).append((a, l))
    def spread(need):   # what a callee needs and the caller has not touched, the caller needs too
        todo = list(need)
        while todo:
            t = todo.pop()
            for a, l in back.get(t, ()):
                n = need[a] | l & need[t]
                if n != need[a]: need[a] = n; todo.append(a)
        return need
    sure = spread(dict(need)); icall = {}   # untouched at a call through a pointer: we cannot see whether it is read there, and handing it on does no harm
    for a, v in R.items():
        l = 0
        for t, k in v[1]:
            if t is None: l |= k & 15
        if l: icall[a] = l; need[a] |= l
    spread(need)
    # That guess is always `a whole number'. Where the same place is known to be read, and only as a float, the guess must not make it one: 141626a10 hands a float on to the animation graph's
    # variables, and it became a whole number (callkinds.py found 38 places)
    for a, n in need.items():
        for i in range(4):
            if n >> i & 17 == 17 and sure[a] >> i & 17 in (1, 16): need[a] &= ~(17 << i) | (sure[a] & 17 << i)
    want = set().union(*(v[4] for v in R.values())) & set(R); todo = list(want)
    while todo:   # a result handed on from a last call is wanted from that one as well
        for t in R[todo.pop()][2]:
            if type(t) is int and t in R and t not in want: want.add(t); todo.append(t)
    calls = {}
    for a, v in R.items():
        c = {}
        for t, l in v[1]:
            if t in need and need[t]: c[t] = c.get(t, 0xff) & l
        if c: calls[a] = c
    pickle.dump(dict(need={a: n for a, n in need.items() if n}, calls=calls, icall=icall, sure={a: n for a, n in sure.items() if n and n != need[a]}, want=want, ends={a: R[a][2] for a in want}), open(arm.HERE / os.environ.get('REGS', 'gen/regs.pickle'), 'wb'))
    pickle.dump({a: (need[a], v[1], v[2], v[3], v[4]) for a, v in R.items()}, open(OUT / os.environ.get('REGS2', 'regs.pickle'), 'wb')); print(len(R), 'functions')
