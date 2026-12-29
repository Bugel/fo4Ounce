"""args.py: arguments and results that f4_decomp's calls leave out, put into the source (patch.py calls add(), arm.units() symbols()). The changes are in
args_data.json, found and proven by args_find.py and args_make.py: with each of them the file still compiles to the game's bytes with Microsoft's compiler.
{file: {sections: {function: [[lines, how often the same came before in its section, lines instead]]}, symbols: {name: address}, own: {name: name now}}}"""
import json, re
from pathlib import Path
D = json.loads(Path(__file__).with_name('args_data.json').read_text()); MARK = re.compile(r'^// @f4 (0x[0-9a-f]+)', re.M)
def key(name): return next((k for k in ('src/' + '/'.join(name.replace('\\', '/').split('/')[-2:]), '/'.join(name.split('/')[-3:])) if k in D), None)
def add(t, name):
    k = key(name)
    if k is None: return t
    ms = [(m.start(), int(m[1], 16)) for m in MARK.finditer(t)]; todo = []
    for a, ed in D[k]['sections'].items():
        i = next((i for i, m in enumerate(ms) if m[1] == int(a, 16)), None)
        todo.append((ms[i][0] if i is not None else 0, ms[i + 1][0] if i is not None and i + 1 < len(ms) else len(t), ed))
    for b, e, ed in sorted(todo, reverse=True, key=lambda x: x[0]):
        s = t[b:e]; at = []
        for old, nth, new in ed:
            p = [i for i in [0] + [m.end() for m in re.finditer('\n', s)] if s.startswith(old + '\n', i) or s[i:] == old]
            if len(p) <= nth: raise SystemExit('args.py: not in %s: %s' % (name, old))
            at.append((p[nth], len(old), new))
        for i, n, new in sorted(at, reverse=True): s = s[:i] + new + s[i + n:]
        t = t[:b] + s + t[e:]
    return t
def symbols(u):
    """the unit with the names the changed calls use, and those of functions that give a result now"""
    d = D.get(u['source'])
    if not d: return u
    o = d.get('own', {}); return dict(u, symbols={**u['symbols'], **d['symbols']}, functions=[dict(f, symbol=o.get(f['symbol'], f['symbol'])) for f in u['functions']])
