#!/usr/bin/env python3
"""stack.py: from the original's code: gen/stack.pickle = dict(reach = {function: how far it reads or writes behind each of its first four arguments}, at = {function: {(called, argument):
[places on its stack that are given there, counted from rsp after the prologue]}}). blocks.py joins with it the variables f4_decomp has for one object. Needs out/s/exe.dis."""
import bisect, collections, os, pickle, re, sys
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
START = {int(f['address'], 16) for u in arm.units() for f in u['functions']}
SUB = {'eax':'rax','ebx':'rbx','ecx':'rcx','edx':'rdx','esi':'rsi','edi':'rdi','ebp':'rbp','al':'rax','bl':'rbx','cl':'rcx','dl':'rdx','sil':'rsi','dil':'rdi','bpl':'rbp'}
full = lambda r: SUB.get(r) or (re.match(r'(r\d+)[dwb]?$', r) or [r, r])[1]
W = {'BYTE': 1, 'WORD': 2, 'DWORD': 4, 'QWORD': 8, 'XMMWORD': 16, 'TBYTE': 10}; ARG = {'rcx': 0, 'rdx': 1, 'r8': 2, 'r9': 3}; VOL = ('rax', 'rcx', 'rdx', 'r8', 'r9', 'r10', 'r11')
use = collections.defaultdict(lambda: [0] * 4); hand = collections.defaultdict(set); at = collections.defaultdict(lambda: collections.defaultdict(list)); cur = None; n = 0
L = re.compile(r'\s*(14[0-9a-f]{7}):\s+(\S+)\s*(.*)')
for l in open(arm.HERE / 'out/s/exe.dis'):
    m = L.match(l)
    if not m: continue
    a = int(m[1], 16); op = m[2]; s = m[3].split('#')[0].strip()
    if a in START: cur = a; reg = {'rcx': ('a', 0, 0), 'rdx': ('a', 1, 0), 'r8': ('a', 2, 0), 'r9': ('a', 3, 0), 'rsp': ('s', 0, 0)}; low = big = 0   # 's': the stack, counted from where rsp is at the entry
    if cur is None: continue
    if op == 'push' and 'rsp' in reg: reg['rsp'] = ('s', 0, reg['rsp'][2] - 8); low = min(low, reg['rsp'][2]); continue
    if op == 'pop' and 'rsp' in reg: reg['rsp'] = ('s', 0, reg['rsp'][2] + 8); reg.pop(s, None); continue
    if op in ('ret', 'repz', 'int3') and 'rsp' in reg: reg['rsp'] = ('s', 0, low); continue   # what comes behind an early return has the full frame
    if op in ('sub', 'add') and s.startswith('rsp,') and 'rsp' in reg:
        v = s[4:]
        if re.fullmatch(r'0x[0-9a-f]+', v): v = int(v, 16); v = v - (1 << 64) if v >> 63 else v; reg['rsp'] = ('s', 0, reg['rsp'][2] + (v if op == 'add' else -v))
        elif op == 'sub' and v == 'rax' and big: reg['rsp'] = ('s', 0, reg['rsp'][2] - big)
        low = min(low, reg['rsp'][2])
        continue
    if op == 'mov' and re.fullmatch(r'eax,0x[0-9a-f]+', s): big = int(s[4:], 16)
    m = re.search(r'(\w+) PTR \[(\w+)(?:([+-])(0x[0-9a-f]+))?\]', s)
    if m and op != 'lea' and m[2] in reg and reg[m[2]][0] == 'a':
        k, i, o = reg[m[2]]; e = o + (int(m[4] or '0', 16) if m[3] != '-' else -9999) + W.get(m[1], 1)
        if 0 < e < 0x4000: use[cur][i] = max(use[cur][i], e)
    if op in ('call', 'jmp'):
        t = re.fullmatch(r'0x(14[0-9a-f]{7})', s); g = int(t[1], 16) if t else 0
        if g in START:
            for r, k in ARG.items():
                v = reg.get(r)
                if v and v[0] == 'a': hand[cur].add((v[1], v[2], g, k))
                elif v and r != 'rsp': at[cur][g, k].append(v[2]); n += 1
        elif op == 'call' and not t: at[cur]['i'].append({k: reg[r][2] for r, k in ARG.items() if reg.get(r, 'a')[0] == 's'})   # through a table, or an import: in their order
        if op == 'call':
            for r in VOL: reg.pop(r, None)
        continue
    d = s.split(',')[0]
    m = re.fullmatch(r'(r\w+),(r\w+)', s) if op == 'mov' else None
    if m and m[2] in reg: reg[m[1]] = reg[m[2]]; continue
    m = re.fullmatch(r'(r\w+),\[(r\w+)(?:([+-])(0x[0-9a-f]+))?\]', s) if op == 'lea' else None
    if m and m[2] in reg: k, i, o = reg[m[2]]; v = int(m[4] or '0', 16); reg[m[1]] = (k, i, o + (v if m[3] != '-' else -v)); continue
    if op not in ('cmp', 'test', 'nop') and '[' not in d and not op.startswith('j'): reg.pop(full(d), None)
for _ in range(3):
    for f, h in hand.items():
        for i, o, g, k in h:
            if g in use and use[g][k] and 0 <= o < 0x2000: use[f][i] = max(use[f][i], o + use[g][k])
pickle.dump(dict(reach={f: tuple(v) for f, v in use.items()}, at={f: {k: x for k, x in v.items() if k != 'i' or any(x)} for f, v in at.items()}), open(arm.HERE / 'gen/stack.pickle', 'wb'))
print(len(use), 'functions that reach behind an argument,', len(at), 'that give places on their stack,', n, 'times'); print({('%x' % g, k): [hex(x) for x in v] for (g, k), v in [x for x in at[0x140197420].items() if x[0] != 'i']}, at[0x14131d4d0])
