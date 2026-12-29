"""bytebool.py: a bool that goes to a function or comes back is a whole byte in Visual C++, and any byte but 0 is true. clang gives and expects 0 or 1 and looks at the lowest
bit alone. f4_decomp calls many functions bool that give a number (140df76c0: 2 when both legs are crippled; 14014cc40: a level whose upper bits the caller cuts off), or passes
numbers to a bool. So arguments and results of type bool become bytes here. Who gives one clears the upper bits, who reads one does not rely on it (14014cc40 gives a
whole number of 27 bits, and its caller 1405a25d0 takes the lowest 8); bytes_() and bools() in arm.py then keep the byte as it is and compare it with 0."""
import re
PAR = re.compile(r'\bi1 ((?:noundef )?zeroext)( %[\w.$-]+|)(?=[,)])'); RET = re.compile(r'\bzeroext i1 (?=[@%(])'); ARG = re.compile(r'\bi1 ((?:noundef )?zeroext) ([^\s,()]+)(?=[,)])')
CALL = re.compile(r'^\s*(?:(%[\w.$-]+) = )?((?:tail |musttail |notail )?(call|invoke)) '); INTR = re.compile(r'@"?llvm\.'); USE = re.compile(r'%[\w.$-]+'); LABEL = re.compile(r'([\w.$-]+):')
def body(ls, k):
    """one function; what was an i1 %x that is a byte now goes on as the i1 %f4p.x"""
    head = ls[0]; ret = bool(re.search(r'zeroext i1 @', head)); new = {}; first = []
    if ret: head = RET.sub('zeroext i8 ', head, 1)
    def par(m):
        if m[2]: r = m[2].strip(); new[r] = '%f4p.' + r[1:]; first.append('  %s = trunc i8 %s to i1' % (new[r], r))
        return 'i8%s%s' % (' noundef' if 'noundef' in m[1] else '', m[2])      # no zeroext: who reads a byte cuts off the rest itself
    head = PAR.sub(par, head); out = []; after = {}; wait = None; must = None
    for l in ls[1:]:
        m = LABEL.match(l)
        if first:
            if m: out.append(l); out += first; first = []; continue
            out += first; first = []
        if m and m[1] in after: out.append(l); out.append(after.pop(m[1])); continue
        if wait:
            m = re.match(r'\s*to label %([\w.$-]+) unwind', l)
            if m: after[m[1]] = wait; wait = None
        m = CALL.match(l)
        if m and not INTR.search(l) and re.search(r'[ (]i1 ', l):
            def arg(q):
                if q[2] in ('true', 'false'): return 'i8 %s %d' % (q[1], q[2] == 'true')
                if q[2] in ('undef', 'poison'): return 'i8 %s %s' % (q[1], q[2])
                k[0] += 1; out.append('  %%f4ab.%d = zext i1 %s to i8' % (k[0], q[2])); return 'i8 %s %%f4ab.%d' % (q[1], k[0])
            l = ARG.sub(arg, l); q = RET.search(l)
            if q:
                l = l[:q.start()] + ('zeroext i8 ' if m[2].startswith('musttail') else 'i8 ') + l[q.end():]; r = m[1]
                if r and m[2].startswith('musttail'): must = r
                elif r:
                    new[r] = '%f4p.' + r[1:]; s = '  %s = trunc i8 %s to i1' % (new[r], r)
                    if m[3] == 'invoke':
                        g = re.search(r'to label %([\w.$-]+) unwind', l)
                        if g: after[g[1]] = s
                        else: wait = s
                    else: out.append(l); out.append(s); continue
            out.append(l); continue
        m = re.match(r'\s*ret i1 (\S+)$', l) if ret else None
        if m:
            if m[1] in ('true', 'false'): out.append('  ret i8 %d' % (m[1] == 'true'))
            elif m[1] == must: out.append('  ret i8 ' + m[1])
            else: k[0] += 1; out.append('  %%f4rb.%d = zext i1 %s to i8' % (k[0], m[1])); out.append('  ret i8 %%f4rb.%d' % k[0])
            continue
        out.append(l)
    if new:
        for i, l in enumerate(out):
            if '%' not in l or re.match(r'  %f4p\.\S+ = trunc i8 ', l): continue
            d = re.match(r'\s*(%[\w.$-]+) = ', l); e = d.end() if d else 0
            out[i] = l[:e] + USE.sub(lambda m: new.get(m[0], m[0]), l[e:])
    return [head] + out
def bytebool(t):
    if 'i1' not in t: return t
    out = []; f = None; k = [0]
    for l in t.split('\n'):
        if l.startswith('define '): f = [l]; continue
        if f is not None:
            f.append(l)
            if l == '}' or re.search(r'\bret .*\}$', l): out += body(f, k) if l == '}' else f; f = None
            continue
        if l.startswith('declare ') and not INTR.search(l): l = PAR.sub(lambda m: 'i8 ' + m[1] + m[2], RET.sub('i8 ', l, 1))
        out.append(l)
    return '\n'.join(out + (f or []))
