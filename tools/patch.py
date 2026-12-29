"""patch.py: copy f4_decomp's src/ and include/ to out/tree with the textual changes clang needs. Only files whose result differs are rewritten."""
import os, re, shutil, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent; SRC = HERE.parent / 'f4_decomp'; TREE = HERE / 'out/tree'
PLACEMENT = re.compile(r'^[ \t]*(?:inline|__forceinline|static inline)?\s*void\s*\*?\s*(?:__cdecl )?operator (?:new|delete)(?:\[\])?\s*\((?:size_t|unsigned __int64|std::size_t)?[ \w]*,?\s*void\s*\*\s*\w*(?:,\s*void\s*\*\s*\w*)?\)\s*(?:throw\(\)\s*)?\{[^{}\n]*\}[ \t]*;?[ \t]*$', re.M)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from patches import P; import args, homes_data
def patch(t, name):
    t = args.add(t, name)                                             # arguments that calls leave out
    for old, new in P.get(name.split('/')[-1], ()):
        if t.count(old) < 1: raise SystemExit('patches.py: not in %s: %s' % (name, old))
        t = t.replace(old, new)
    t = homes_data.add(t, name)                                       # bodies of functions that f4_decomp only declares
    t = t.replace('(-1 <<', '(0xffffffffu <<')                       # shifting a negative number is not a constant expression to clang
    t = re.sub(r'(?m)^([^/\n"]*?)\bnamespace([ \t]*(?://[^\n]*)?\s*)\{', r'\1inline namespace f4anon\2{', t)   # clang drops what an unnamed namespace does not use
    if '/f4staging/' in name or '/f4global/' in name:                  # placement new belongs to the global scope: take it from <new>
        # with one argument it is the class's own way to give memory back, and stays
        def drop(m): return '' if ',' in m[0][m[0].index('('):m[0].index(')')] and t.rfind('\nnamespace f4m_', 0, m.start()) > t.rfind('\n}   // namespace f4m_', 0, m.start()) else m[0]
        n = PLACEMENT.sub(drop, t)
        if n != t: t = '#include <new>\n#line 1\n' + n
    return t
def main():
    n = w = 0
    for d in ('src', 'include', 'third_party'):
        for p in (SRC / d).rglob('*'):
            if not p.is_file(): continue
            o = TREE / p.relative_to(SRC); raw = p.read_bytes(); new = raw
            if p.suffix in ('.cpp', '.c', '.h', '.inl', '.cc', '.hpp'): new = patch(raw.decode('latin-1'), str(p)).encode('latin-1')
            n += 1; w += new != raw
            if not o.exists() or o.read_bytes() != new: o.parent.mkdir(parents=True, exist_ok=True); o.write_bytes(new)
    print(n, 'files,', w, 'changed')
if __name__ == '__main__': main()
