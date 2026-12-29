#!/usr/bin/env python3
"""have.py: which of the system functions the game imports are written, {name: symbol}: 'API <type> w_<Name>(' and '<type> v_<Name>' in src/f4_*.c, and the
C++ ones in the objects of tools/msvcp.py (the "cxx" list of their .json). Used by gen.py and wintest.py."""
import json, re, os
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent
def written(elf=None, more=()):
    d = {}
    for c in [*sorted((HERE / 'src').glob('f4_*.c')), *more]:
        t = c.read_text(); d.update({m: 'w_' + m for m in re.findall(r'^API [\w \*]*?\*?w_(\w+)\(', t, re.M)}); d.update({m: 'v_' + m for m in re.findall(r'^[\w \*]+?\*?v_(\w+)(?: =|;|\[)', t, re.M)})
        d.update({n: s for n, s in re.findall(r'^// (\?\S+) is (\w+)$', t, re.M)})   # a C++ name served by a C function
    crt = (HERE / 'src/f4_crt.c').read_text(); d.update({m: 'w_' + m for m in re.findall(r'^(?:[DF]1\(\w+\) ?)+', crt, re.M) for m in re.findall(r'\((\w+)\)', m)}); d.update({p + x: 'w_' + p + x for p in ('str', 'wcs') for x in ('cpy_s', 'cat_s', 'ncpy_s')}); d.pop('N', 0)
    d['??8type_info@@QEBA_NAEBV0@@Z'] = 'w_type_info_equal'
    g = {n for c in (HERE / 'src').glob('f4_*.c') for l in re.findall(r'^GUARDED\(.*', c.read_text(), re.M) for n in re.findall(r'GUARDED\((\w+)\)', l)}; d = {n: 'g_' + s[2:] if s[:2] == 'w_' and s[2:] in g else s for n, s in d.items()}   # f4_win.h
    if elf:
        for p in sorted(Path(elf).glob('*.json')): d.update(json.loads(p.read_text()).get('cxx', {}))
    return d
