#!/usr/bin/env python3
"""statics.py [jobs]: variables that a file of f4_decomp defines for itself. (1) DAT_14xxxxxxx: in the original that is the game's variable, a private copy of it never changes with the game
(`static const float DAT_146543df4 = 1.0f / DAT_1438532c8': our objects' own start-up functions never run, so it stayed 0 and the player had no step height). (2) others that need a start-up
function of ours and have no address in the name: listed, someone has to find their place in the game. Writes out/s/statics.txt: file, kind, name, type and value."""
import os, re, subprocess, sys
from concurrent.futures import ProcessPoolExecutor
DEF = re.compile(r'^@(?:"([^"]*)"|([\w.$?@]+)) = ((?:[a-z_]+(?:\([^)]*\))? )*?)(global|constant) (.*?)(?:, (?:comdat|align|section).*)?$', re.M); INIT = re.compile(r'^define [^@\n]*@"\\?0?1?\?\?__E([^"]*?)@@YAXXZ"', re.M)
def statics(t, names):
    """for arm.cl: such a private copy of a game's variable (its name says which) is declared, not defined: the linker then leads to the game's"""
    ini = {re.sub(r'^\?(\?\w)?', '', x).split('@')[0] for x in INIT.findall(t)}
    def f(m):
        n = m[1] or m[2]; base = re.sub(r'^\?', '', n).split('@')[0]
        if 'internal' not in m[3].split() or m[4] != 'global' or not re.match(r'(?:DAT|g)_14[0-9a-f]{7}$', base) or base in ini and names(n) is not None: return m[0]
        k = re.match(r'(\{(?:[^{}]|\{[^{}]*\})*\}|<\{(?:[^{}]|\{[^{}]*\})*\}>|\[(?:[^\[\]]|\[(?:[^\[\]]|\[[^\[\]]*\])*\])*\]|%"[^"]*"|\S+) ', m[5] + ' '); al = re.search(r', align (\d+)', m[0])
        return '@%s = external global %s%s' % ('"%s"' % m[1] if m[1] else m[2], k[1].rstrip(','), ', align ' + al[1] if al else '') if k else m[0]
    return DEF.sub(f, t)
def one(u):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
    s = arm.SRC / u['source']; t = s.read_text(errors='surrogateescape')
    if not re.search(r'\bstatic\b|\bnamespace\s*\{|^\s*(?:const\s+)?\w[\w:<>]*[ *&]+\w+\s*(?:\[[^\]]*\])?\s*[=(]', t, re.M): return []
    fl = [x for x in arm.flags(u) if x != '-c']; r = subprocess.run(fl + ['-I', str(s.parent), '-Xclang', '-disable-llvm-passes', '-emit-llvm', '-S', str(s), '-o', '-'], capture_output=True, text=True, errors='surrogateescape')
    IR = '\n'.join(l for l in r.stdout.split('\n') if l.startswith(('@', 'define internal void @"??__E')))
    if r.returncode: return [(u['source'], 'refused', '', '')]
    nm = arm.names(u); ini = {re.sub(r'^\?(\?\w)?', '', x).split('@')[0] for x in INIT.findall(IR)}; out = []
    for m in DEF.finditer(IR):
        n = m[1] or m[2]; link = m[3]
        if 'external' in link.split() or 'llvm.' in n or n.startswith(('??_C', '??_7', '??_R', '.str')) or 'private' in link: continue
        base = re.sub(r'^\?', '', n).split('@')[0]; d = re.match(r'(?:DAT|g)_(14[0-9a-f]{7})$', base); known = nm(n); start = base in ini or n in ini
        if d and known is None and 'internal' in link: out.append((u['source'], ('dat+start' if start else 'dat ' + m[4]), n, m[5][:80]))
        elif d and known is None: out.append((u['source'], 'dat ' + link.strip().replace(' ', '_') + ('+start' if start else ''), n, m[5][:80]))
        elif start and known is None: out.append((u['source'], 'other+start', n, m[5][:80]))
    return out
if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm
    us = [u for u in arm.units() if u['functions']]
    with ProcessPoolExecutor(int(sys.argv[1]) if len(sys.argv) > 1 else 2) as p: R = [x for l in p.map(one, us, chunksize=20) for x in l]
    open(arm.HERE / 'out/s/statics.txt', 'w').write(''.join('\t'.join(x) + '\n' for x in R)); import collections
    c = collections.Counter(x[1] for x in R); print(len(us), 'files;', ', '.join('%s: %d' % x for x in c.most_common()))
