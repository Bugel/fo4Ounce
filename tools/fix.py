#!/usr/bin/env python3
"""fix.py ADDRESS...: compile single functions that the big build lost, one object each, into out/elf_x/z<address>.o. Takes the function's part of its file, or
fix/<address>.cpp when that exists (the same part, corrected by hand). -s only shows the part; -w writes it to fix/ to be edited."""
import collections, json, os, re, sys, tempfile
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); os.environ.setdefault('F4_ELF', str(Path(__file__).resolve().parent.parent / 'out/elf_x')); import arm, build
FIX = arm.HERE / 'fix'
def part(u, a):
    src = arm.SRC / u['source']; text = src.read_text(errors='surrogateescape'); at = [m.start() for m in re.finditer(r'^// @f4 0x', text, re.M)]
    if len(at) < 2: return src, '', text
    for b, e in zip(at, at[1:] + [len(text)]):
        if '%x' % a in text[b:text.index('\n', b)]: return src, text[:at[0]], text[b:e]
    return src, '', text
def main():
    args = [x for x in sys.argv[1:] if x[0] != '-']; us = {int(f['address'], 16): u for u in arm.units() for f in u['functions']}; bad = 0; build.allf()
    for x in args:
        a = int(x, 16); a += 0 if a > build.BASE else build.BASE; u = us[a]; src, head, body = part(u, a); h = FIX / ('%x.cpp' % a)
        if '-s' in sys.argv: print(u['source'], u['compiler']); print(body); continue
        if '-w' in sys.argv: FIX.mkdir(exist_ok=True); h.write_text(body, errors='surrogateescape'); print(h); continue
        if h.exists(): body = h.read_text(errors='surrogateescape')
        body = re.sub(r'(?m)^[ \t]*(?:extern\s*"C"|__declspec\(dllimport\)|extern)[^;{}#]*;', lambda m: re.sub(r'\s*\n\s*', ' ', re.sub(r'//[^\n]*', '', m[0])) + '\n' * m[0].count('\n'), body)   # repair.py wants a declaration in one line
        t = Path(tempfile.mkdtemp(prefix='f4fix')); p = t / ('part' + src.suffix); o = t / 'o.obj'; p.write_text(head + body, errors='surrogateescape'); inc = ['-I', str(src.parent)]
        try: ok, log = arm.cl(u, p, o, inc)
        except Exception as x: ok, log = False, "x: error: %r" % x
        if not ok: ok, log = arm.fixed(u, p, o, inc, log)
        for _ in range(40):   # Visual C++ 2012 has no deleted functions: a destructor that clang takes for impossible is declared, for only the unwinding of an exception would call it
            m = re.search(r"error: (deleted function|no suitable member 'operator delete' in) '~?(?:\w+::)*(\w+)", log) if not ok else None
            if not m: break
            add = '~%s();' % m[2] if m[1][0] == 'd' else 'void operator delete(void*);'
            new = re.sub(r'(\b(?:class|struct)\s+(?:__declspec\([^)]*\)+\s*)?%s\b[^;{}()]*\{)' % m[2], lambda k: k[1] + ' public: ' + add + (' private: ' if k[1].startswith('class') else ' '), body, count=1)
            if new == body: break
            body = new; p.write_text(head + body, errors='surrogateescape'); ok, log = arm.cl(u, p, o, inc)
            if not ok: ok, log = arm.fixed(u, p, o, inc, log)
        if not ok: bad += 1; print('%x' % a, 'does not compile:\n' + '\n'.join(re.findall(r'^.*error: .*$', log, re.M)[:6]).replace(str(t) + '/', '')); continue
        e = build.Elf(); notes = collections.defaultdict(collections.Counter); have = build.convert(dict(u, functions=[f for f in u['functions'] if int(f['address'], 16) == a]), o, e, notes)
        if a not in have: bad += 1; print('%x' % a, 'is not in the object under its name'); continue
        e.write(build.OUT / ('z%x.o' % a)); (build.OUT / ('z%x.json' % a)).write_text(json.dumps(dict(have=sorted('%x' % q for q in have), need=sorted({s[0] for s in e.sym if s[1] == 0}), lost={}, notes={}))); print('%x' % a, 'built')
    return bad
if __name__ == "__main__": sys.exit(main() != 0)
