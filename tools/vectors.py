"""vectors.py: for arm.cl. Visual C++ gives __m128, __m128d and __m128i back in xmm0, like a float; for clang they are unions here and go through memory, by a pointer in front of the
arguments. That only shows where the two sides have other types for the result: 1407d8e30 stands in a table where a float is expected (BGSWaterUpdateI::GetWaterHeight). So functions of the
game, and all calls through a pointer, get it in the vector register. The file's own helpers (_mm_and_ps ...) stay as they are."""
import re
SR = re.compile(r'sret\(%union\.__m128[id]?\)'); NAME = r'@(?:"((?:[^"\\]|\\.)*)"|([\w.$]+))'
from faithful import split
def vectors(t, names):
    if not SR.search(t): return t, 0
    nm = lambda n: names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), n).lstrip('\1')); game = {}; k = [0]
    def ours(n):
        if n not in game: game[n] = nm(n) is not None
        return game[n]
    def cut(l, i):
        """(the arguments without the place for the result, that place, end of the list)"""
        a, e = split(l, i); s = next((j for j, x in enumerate(a or []) if SR.search(x)), None)
        return (None, None, 0) if s is None else (a[:s] + a[s + 1:], a[s].split()[-1], e)
    def calls(f):
        if not SR.search(f): return f
        out = []; L = f.split('\n'); more = []; i = 0
        while i < len(L):
            l = L[i]; i += 1; m = re.match(r'(\s*)((?:tail |notail )?(call|invoke)) ((?:[a-z_]+ )*)void (?:' + NAME + r'|(%[\w.]+))\(', l) if 'sret(' in l else None
            if not m or not (m[7] or ours(m[5] or m[6])): out.append(l); continue
            a, p, e = cut(l, m.end())
            if a is None: out.append(l); continue
            k[0] += 1; r = '%%f4v.%d' % k[0]; out.append('%s%s = %s %s<4 x float> %s%s' % (m[1], r, m[2], m[4], l[m.end(4) + 5:m.end()], ', '.join(a)) + l[e:]); st = '  store <4 x float> %s, ptr %s, align 16' % (r, p)
            if m[3] == 'call': out.append(st); continue
            g = re.match(r'(\s*to label )%([\w.]+)( unwind.*)', L[i]); i += 1; out.append('%s%%f4w.%d%s' % (g[1], k[0], g[3])); more.append('\nf4w.%d:\n%s\n  br label %%%s' % (k[0], st, g[2]))
        if more: out = '\n'.join(out); j = out.rindex('\n}'); return out[:j] + ''.join('\n' + x for x in more) + out[j:]
        return '\n'.join(out)
    def body(f):
        h, b = f.split('\n', 1); m = re.match(r'define ([^@\n]*?)void ' + NAME + r'\(', h)
        if not m or 'sret(' not in h or not ours(m[2] or m[3]): return calls(f)
        a, p, e = cut(h, m.end())
        if a is None: return calls(f)
        k[0] += 1; n = len(a) + 1; h = 'define %s<4 x float> %s%s' % (m[1], h[m.end(1) + 5:m.end()], ', '.join(a)) + h[e:]
        h = re.sub(r'%(\d+)(?![\w.])', r'%v\1', h); q = lambda x: re.sub(r'("(?:[^"\\]|\\.)*")|%(\d+)(?![\w.])', lambda y: y[1] or '%v' + y[2], x)
        b = re.sub(r'^(\d+):', r'v\1:', '\n'.join(q(x) for x in b.split('\n')), flags=re.M); p = q(p); c = [0]
        def ret(_): c[0] += 1; return '  %%f4x.%d = load <4 x float>, ptr %s, align 16\n  ret <4 x float> %%f4x.%d' % (c[0], p, c[0])
        return calls(h + '\nv%d:\n  %s = alloca <4 x float>, align 16\n' % (n, p) + re.sub(r'^\s*ret void', ret, b, flags=re.M))
    t = re.sub(r'^define .*?^}', lambda f: body(f[0]), t, flags=re.M | re.S)
    def decl(m):
        a, p, e = cut(m[0], m[0].index('(', m[0].index(m[2] and '"' + m[2] + '"' or m[3])) + 1) if ours(m[2] or m[3]) else (None, None, 0)
        return m[0] if a is None else 'declare %s<4 x float> @%s(' % (m[1], '"%s"' % m[2] if m[2] else m[3]) + ', '.join(a) + m[0][e:]
    return re.sub(r'^declare ([^@\n]*?)void ' + NAME + r'\([^\n]*sret\(%union\.__m128[^\n]*', decl, t, flags=re.M), k[0]
