"""wide.py: for arm.cl. On x64 the fifth argument and those behind it lie on the stack, each in 8 bytes that the caller filled. f4_decomp sometimes declares such an argument `int' where it is a pointer, and hands
its address on (1400531b0: a list of texture requests): the original reads 8 bytes there. On ARM the argument comes in a register and only its declared 4 bytes would be put into memory. So whenever the address
of such an argument is used for more than reading and writing it, it is taken and kept with 8 bytes."""
import re
from faithful import split
DEF = re.compile(r'define [^@\n]*@(?:"(?:[^"\\]|\\.)*"|[\w.$]+)\('); note = []
def wide(t):
    def one(f):
        f = f[0]; h, b = f.split('\n', 1); m = DEF.match(h)
        if not m: return f
        a, e = split(h, m.end())
        if not a or len(a) < 5: return f
        for i in range(4, len(a)):
            k = re.match(r'i(32|16|8)\b.*?(%[\w.]+)$', a[i])
            if not k: continue
            T = 'i' + k[1]; st = re.search(r'^  store %s %s, ptr (%%[\w.]+), align \d+$' % (T, re.escape(k[2])), b, re.M)
            if not st: continue
            v = re.escape(st[1]); al = re.search(r'^  %s = alloca %s, align \d+$' % (v, T), b, re.M)
            if not al: continue
            rest = re.sub(r'^.*(?: = load [^,\n]*, ptr %s, align \d+| store [^\n]*, ptr %s, align \d+| = alloca .*|llvm\.(?:lifetime|dbg).*)$' % (v, v), lambda x: '' if v.replace('\\', '') not in re.sub(r', ptr %s, align \d+$' % v, '', x[0]) or ' = alloca ' in x[0] or 'llvm.' in x[0] else x[0], b, flags=re.M)
            if not re.search(v + r'(?![\w.])', rest): continue
            b = b.replace(st[0], '  store i64 %s, ptr %s, align 8' % (k[2], st[1]), 1).replace(al[0], '  %s = alloca i64, align 8' % st[1], 1)
            b = re.sub(r'\b%s %s(?![\w.])' % (T, re.escape(k[2])), '%s undef' % T, b)     # no other use in what clang writes first
            a[i] = 'i64 ' + k[2]; note.append((m[0][-90:], i))
        return h[:m.end()] + ', '.join(a) + h[e:] + '\n' + b
    return re.sub(r'^define .*?^}', one, t, flags=re.M | re.S)
