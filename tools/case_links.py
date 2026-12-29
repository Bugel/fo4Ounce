#!/usr/bin/env python3
"""case_links.py: shim/case, links with small letters to the headers of the Windows kit and Visual C++ 2012 in ../msvc: the game's source writes their names in any case, which matters on Linux."""
import os, re
from pathlib import Path
R = Path(__file__).resolve().parent.parent; M = R.parent / 'msvc/vs2012'; C = R / 'shim/case'; C.mkdir(parents=True, exist_ok=True); n = 0
files = {}
for d in ('Windows Kits/8.0/Include/shared', 'Windows Kits/8.0/Include/um'):
    if not (M / d).is_dir(): raise SystemExit('not there: %s (f4_decomp/tools/get_vs2012.py unpacks it)' % (M / d))
    for f in sorted((M / d).iterdir()):
        if f.is_file(): files.setdefault(f.name.lower(), f)
names = set(files); INC = re.compile(r'#\s*include\s*[<"]([\w./\\-]+)[>"]')   # small letters, and every spelling that an include uses
for d in (R.parent / 'f4_decomp/src', R.parent / 'f4_decomp/include', M / 'Windows Kits/8.0/Include'):
    for f in d.rglob('*'):
        if f.suffix.lower() in ('.h', '.c', '.cpp', '.hpp', '.inl'): names |= {re.split(r'[/\\]', x)[-1] for x in INC.findall(f.read_text(errors='replace'))}
for k in sorted(names):
    f = files.get(k.lower())
    if f and k != f.name and not (C / k).exists(): (C / k).symlink_to(os.path.relpath(f, C)); n += 1
print(n, 'links in shim/case')
