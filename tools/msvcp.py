#!/usr/bin/env python3
"""msvcp.py [ELF folder ...]: compile src/msvcp/msvcp.cpp (Microsoft's 2012 C++ library: headers and the sources beside them) for ARM into <folder>/p0000.o and .json, where
the link picks it up like a batch of the game. The functions and data the game imports become cxx_<n>; p0000.json's "cxx" says which is which (have.py)."""
import json, sys, os, re, collections
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm, wintest, have
def main():
    every = '--all' in sys.argv; out = [Path(x).resolve() for x in sys.argv[1:] if x != '--all'] or [arm.HERE / 'out/elf']; src = arm.HERE / 'src/msvcp/msvcp.cpp'; t = out[0] / 'p0000.tmp.obj'
    want = {n for r, d, n in json.loads((arm.HERE / 'gen/imports.json').read_text())['imports'] if d.startswith('msvc')} | {'?_Id_cnt@id@locale@std@@0HA', '?init@?$basic_ios@DU?$char_traits@D@std@@@std@@IEAAXPEAV?$basic_streambuf@DU?$char_traits@D@std@@@2@_N@Z'}
    want = {n for n in want if n.startswith('?')} - set(have.written()); fl = arm.flags
    arm.flags = lambda u: [x for x in fl(u) if x != '-D_DLL'] + ['-I', str(arm.VS), '-idirafter', str(arm.VS.parent / 'crt/src'), '-fno-inline-functions', '-U_DLL', '-D_CRT_SECURE_NO_WARNINGS', '-DSTDCPP_IMPLIB=0', '-w']
    ok, log = arm.cl(wintest.flags(src), src, t, []); arm.flags = fl
    if not ok: sys.exit(log)
    order = {n: 'cxx_%d' % i for i, n in enumerate(sorted(want))}; 
    if every:   # for tests/iostream.cpp, which uses more than the game does
        class All(dict):
            def get(s, n, d=None): return s.setdefault(n, 'cxx_%d' % len(s)) if n.startswith('?') and not n.startswith(('??_C', '??_R', '??__')) else d
        order = All(order)
    e, to, notes = wintest.convert(t, order); t.unlink()
    W = have.written(); keep = {'memcpy', 'memmove', 'memset', 'strlen', 'strcpy', 'strcspn'}   # its calls go straight to ours, never to the system's C library
    for x in e.sym:
        if x[1] == 0 and x[0] not in keep: x[0] = W.get(x[0], x[0])
    need = {s[0] for s in e.sym if s[1] == 0} - keep; print(len(to), 'of', len(want), 'there; missing:', ' '.join(sorted(want - set(to))) or 'none'); print('it needs:', ' '.join(sorted(need)))
    if notes.get('relocation') or notes.get('dropped'): print('left out:', dict(notes['relocation']), dict(notes['dropped']))
    for s in e.sym: s[0] = wintest.safe(s[0])
    for o in out: e.write(o / 'p0000.o'); (o / 'p0000.json').write_text(json.dumps(dict(have=[], need=sorted(need), lost={}, notes={}, cxx=to)))
main()
