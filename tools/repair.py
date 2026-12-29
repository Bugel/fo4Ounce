"""repair(text, log, path): what Visual C++ 2012 let pass and clang does not, put right in a copy of the source, led by clang's own messages.
Returns the new text, or None when there is nothing it knows how to help. The meaning of the code stays the same."""
import re
ERR = re.compile(r'^(.*?):(\d+):(\d+):((?:\{[\d:,-]+\})*:?) (?:fatal )?error: (.*)$', re.M)
def scopes(L, n):
    """The namespaces open at line n (0-based), or None when something else is open too."""
    t = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', lambda m: '\n' * m[0].count('\n'), '\n'.join(L[:n]), flags=re.S); st = []
    for m in re.finditer(r'((?:inline\s+)?namespace\s*\w*(?:\s*::\s*\w+)*\s*|extern\s*""?\s*)?(\{)|\}', t):
        if m[2]: st.append((m[1] or '?').strip())
        elif st: st.pop()
    return st if all(x.startswith(('namespace', 'inline')) for x in st) else None
KNOWN = {   # what Visual C++ knows without a declaration
    'NULL': '#ifndef NULL\n#define NULL 0\n#endif',
    '__stosq': 'static __forceinline void __stosq(unsigned __int64* d, unsigned __int64 v, size_t n) { while (n--) *d++ = v; }',
    '__movsq': 'static __forceinline void __movsq(unsigned __int64* d, const unsigned __int64* s, size_t n) { while (n--) *d++ = *s++; }',
    '_umul128': 'static __forceinline unsigned __int64 _umul128(unsigned __int64 a, unsigned __int64 b, unsigned __int64* h) { unsigned __int128 r = (unsigned __int128)a * b; *h = (unsigned __int64)(r >> 64); return (unsigned __int64)r; }',
    '__readgsqword': 'extern "C" unsigned __int64 __readgsqword(unsigned long);',
    '_MM_MASK_MASK': '#define _MM_MASK_MASK 0x1f80u',
    'atexit': 'extern "C" int __cdecl atexit(void (__cdecl*)(void));',
    '__RTDynamicCast': 'extern "C" void* __cdecl __RTDynamicCast(void*, long, void*, void*, int);',
    '_m_prefetchw': 'static __forceinline void _m_prefetchw(volatile const void* p) { __builtin_prefetch((const void*)p, 1); }',
    '_CMP_NEQ_UQ': '#include <xmmintrin.h>\nenum { _CMP_NEQ_UQ = 4 }; template<int N> static __forceinline __m128 f4_cmp(__m128 a, __m128 b); template<> __forceinline __m128 f4_cmp<4>(__m128 a, __m128 b) { return _mm_cmpneq_ps(a, b); }\n#define _mm_cmp_ps(a, b, c) f4_cmp<c>(a, b)'}
def inside(L, n, name):
    """(line, column) after the { of class name, defined at or last before line n; and its first access"""
    for k in range(n, -1, -1):
        m = re.search(r'(?:^|[\s>])(class|struct)\s+(?:__declspec\s*\(\w+(?:\([^)]*\))?\)\s*|\w+\s+)*%s\b(?!\s*[;>,*&])' % re.escape(name), L[k])
        if not m: continue
        for j in range(k, min(k + 12, len(L))):
            s = m.end() if j == k else 0; z = re.search(r'[{;]', re.sub(r'//.*', '', L[j])[s:])
            if z: return (j, s + z.end(), 'private' if m[1] == 'class' else 'public') if z[0] == '{' else None
    return None
def argument(L, n, col, k):
    """((line, column), (line, column)) around the k-th argument of the call at line n, col: a name, perhaps <...>, then the brackets"""
    i, j = n, col; d = a = 0; want = 1; b = None; q = ''
    while i < min(n + 60, len(L)):
        l = L[i]
        while j < len(l):
            c = l[j]
            if q:
                if c == '\\': j += 1
                elif c == q: q = ''
            elif l[j:j + 2] == '//': break
            elif c in '"\'': q = c
            elif c == '<' and re.search(r'[A-Za-z_]\w*$', l[:j]) and l[j + 1:j + 2] not in (' ', '=', '<'): a += 1
            elif c == '>' and a and l[j - 1:j] != '-': a -= 1
            elif d == 0 and a == 0:
                if c == '(': d = 1; b = (i, j + 1) if want == k else None
                elif c in ';{},)=': return None
            elif c in '([{': d += 1
            elif c in ')]}':
                d -= 1
                if d == 0: return (b, (i, j)) if want == k and b else None
            elif c == ',' and d == 1 and a == 0:
                if want == k: return b, (i, j)
                want += 1; b = (i, j + 1) if want == k else None
            j += 1
        i += 1; j = 0
    return None
def declared(L, n, c, w):
    """(line, from, to): what stands between the end of the declaration of w at line n, column c, and its semicolon: exception specification, attributes"""
    if c < 0: return None
    i, j = n, c + len(w); d = 0; end = None
    while i < min(n + 30, len(L)):
        l = L[i]
        while j < len(l):
            if l[j:j + 2] == '//': break
            if l[j] in '([': d += 1
            elif l[j] in ')]':
                d -= 1
                if d == 0 and end is None: end = (i, j + 1)
            elif d == 0 and l[j] == '{': return None
            elif d == 0 and l[j] in ';,=':
                if l[j] == '=': return None
                if end is None: return i, j, j
                between = l[end[1]:j] if end[0] == i else None
                if between is None or not re.match(r'\s*(?:\[\w*\]\s*)*(?:throw\s*\(\s*\)\s*)?$', between): return None
                z = between.find('throw'); return i, end[1] if z < 0 else end[1] + z, j
            j += 1
        i += 1; j = 0
    return None
def outermost(L, n, like):
    """the line before which something can stand that is outside every class and function, at or before line n, in the same namespaces as line like"""
    t = '\n'.join(L[:n + 1]); t = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', lambda m: '\n' * m[0].count('\n'), t, flags=re.S); st = []; best = 0; free = True; want = scopes(L, like)
    for i, l in enumerate(t.split('\n')):
        if free and all(st) and [x for x in st] == want and not re.match(r'\s*$', l): best = i
        for m in re.finditer(r'((?:inline\s+)?namespace\s*\w*(?:\s*::\s*\w+)*\s*|extern\s*""?\s*)?(\{)|\}|;', l):
            if m[0] == ';': free = all(st)
            elif m[2]: st.append((m[1] or '').strip()); free = bool(m[1])
            else:
                if st: st.pop()
                free = all(st)
        s = l.strip()
        if s and s[-1:] not in ';{}' and not s.startswith('#'): free = False
    return best
def ccast(l, col):
    """name_cast<T>(E) at col as ((T)(E)), which may drop const and does the same otherwise; None when it does not end on this line"""
    m = re.match(r'\w+_cast\s*<', l[col:])
    if not m: return None
    a = z = col + m.end(); d = 1
    while z < len(l) and d: d += (l[z] == '<') - (l[z] == '>' and l[z - 1] != '-'); z += 1
    b = z
    while b < len(l) and l[b] == ' ': b += 1
    if d or l[b:b + 1] != '(': return None
    k = b; d = 0
    while k < len(l):
        d += (l[k] == '(') - (l[k] == ')'); k += 1
        if d == 0: return l[:col] + '((' + l[a:z - 1] + ')' + l[b:k] + ')' + l[k:]
    return None
def places(L, path):
    """{(file, line) as clang names them: index in L}: the text has #line directives, from patch.py and from the parts of a file"""
    r = {}; f = path; k = 1
    for i, l in enumerate(L):
        m = re.match(r'\s*#\s*line\s+(\d+)(?:\s+"([^"]*)")?', l)
        if m: k = int(m[1]); f = m[2].split('/')[-1] if m[2] else f; continue
        r.setdefault((f, k), i); k += 1
    return r
def repair(text, log, path, seen):
    L = text.split('\n'); todo = {}; first = True; at = places(L, path); plain = {(m[1], m[2]) for m in ERR.finditer(log) if 'reference to non-static member function must' in m[5]}
    for m in ERR.finditer(log):
        n = at.get((m[1].split('/')[-1], int(m[2]))); col, rng, e = int(m[3]) - 1, m[4], m[5]
        if n is None or n in todo: continue
        l = L[n]; q = re.search(r"'([^']*)'", e); w = q[1] if q else ''; new = None
        if re.match(r"conflicting types for|functions that differ only in their return|declaration of .* with C language linkage conflicts|.*different language linkage|redeclaration of '\w+' with a different type", e):
            if not w or w not in l: k = re.match(r'\w+', l[col:]); w = k[0] if k else ''
            if '__asm__(' in l: continue
            if '__declspec(thread)' in l: new = re.sub(r'extern\s*("C")?\s*(extern\s*)?', 'extern "C++" extern ', l, count=1) if 'extern "C++"' not in l else None
            elif w and (n, w) not in seen:   # a name of its own for this declaration; the object still says the real one
                z = declared(L, n, l.find(w, max(col - 1, 0)) if l.find(w, max(col - 1, 0)) >= 0 else l.find(w), w)
                if not z: continue
                (i, a, b) = z
                if i in todo: continue
                seen.add('used'); own = '%s_f4x%d_%d' % (w, n, len(seen)); seen.add(own); top = '#undef %s\n#define %s %s\n' % (w, w, own); x = L[i]; x = x[:a] + ' __asm__("%s")' % w + x[b:]
                if i == n: new = top + x
                else: todo[n] = top + l; todo[i] = x; continue
        elif re.match(r"use of undeclared identifier '\w+_f4x\d+_\d+'", e): new = '#undef %s\n' % re.sub(r'_f4x\d+_\d+$', '', w) + l   # its declaration was in another namespace
        elif re.match(r"no matching constructor for initialization of '(?:const )?__m128i'", e):   # Visual C++'s __m128i starts with 16 small numbers
            g = re.search(r'(__m128i\s+\w+)\s*=\s*\{([^{}]*)\}\s*;', l); v = [x.strip() for x in g[2].split(',') if x.strip()] if g else []; new = l if not g or len(v) > 16 else l[:g.start()] + g[1] + (' = _mm_setzero_si128();' if set(v) <= {'0'} else ' = _mm_setr_epi8(%s);' % ', '.join(v + ['0'] * (16 - len(v)))) + l[g.end():]
        elif re.search(r"'double \((?:int, )?double\)", e) or re.search(r'(?<![\w.>:])[yj][01n]\b(?!\s*\()', l) and 'double (double)' in log[m.end():m.end() + 900]:   # a member of a base class, not <math.h>'s y1
            new = re.sub(r'(?<![\w.>:])([yj][01n])\b(?!\s*\()', r'this->\1', l)
        elif re.match(r"no matching (?:member )?(?:function|constructor|conversion)", e):   # a temporary for a reference that is not const
            if "'operator new'" in e and re.match(r'new\b', l[col:]) and l[:col].rstrip()[-2:] != '::' and re.search(r'requires single argument', log[m.end():m.end() + 900]): todo[n] = l[:col] + '::' + l[col:]; continue   # a class's own operator new has not the form that is asked for: the one outside
            z = ERR.search(log, m.end()); note = log[m.end():z.start() if z else len(log)]; odd = None
            g = re.search(r"^.*?:(\d+):\d+:.*? note: candidate \w+ not viable: no known conversion from '(?:const )?(\w+)<(f4m_\w+)::(\w+)\b[^']*' to '(?:const )?\2<\4\b[^']*'", note, re.M)
            if g:   # a template written before this file's own class of that name was: Visual C++ looks the name up when the template is used
                to = at.get((path, int(g[1]))) or at.get((m[1].split('/')[-1], int(g[1])))
                if to is None or ('own', g[4], g[3]) in seen: continue
                like = to
                while like > 0 and scopes(L, like) is None: like -= 1
                to = outermost(L, to, like)
                while to > 0 and re.match(r'\s*(?:template|//)', L[to - 1]): to -= 1
                if to in todo: continue
                seen.add(('own', g[4], g[3])); k = next(((f, k) for (f, k), i in at.items() if i == to), None); todo[to] = 'class %s;\n' % g[4] + ('#line %d\n' % k[1] if k else '') + L[to]; continue
            for pat, how in ((r"candidate \w+ not viable: ()(\d+)\w\w argument \('[^']*__restrict'\) would lose restrict", '::f4_loose(%s)'), (r"no known conversion from '(const char)(?:\[\d+\]| \*)' to 'void \*' for (\d+)\w\w argument", '(void*)(%s)'), (r"$^", None), (r"no known conversion from '[^']*__restrict \*' to '(void \*)' for (\d+)\w\w argument", '(void*)(%s)')):
                g = re.findall(pat, note)
                if how is None: g = re.findall(r"candidate [\w ]+ not viable: ()(\d+)\w\w argument \('[^']*\*\s?__restrict \*'\) would lose restrict", note) or re.findall(r"no known conversion from '([^']*)__restrict \*' to '(?!void \*')[^']*' for (\d+)\w\w argument", note); how = '::f4_loose2(%s)'
                if len(g) == 1 and not odd: odd = argument(L, n, col, int(g[0][1])), how
            if odd:
                if odd[0] and odd[0][0][0] == odd[0][1][0] and odd[0][0][0] not in todo:
                    (a, b), (c, d) = odd[0]; x = L[a]
                    if not x[b:d].strip().startswith(odd[1].split('(%')[0]): todo[a] = x[:b] + odd[1] % x[b:d].strip() + x[d:]
                continue
            k = re.findall(r'expects an lvalue for (\d+)\w\w argument', log[m.end():z.start() if z else len(log)])
            r = argument(L, n, col, int(k[0])) if len(k) == 1 else None
            if not r or any(x[0] in todo for x in r) or L[r[0][0]][r[0][1]:].lstrip().startswith('f4_ref('): continue
            (a, b), (c, d) = r
            if a == c: x = L[a]; todo[a] = x[:b] + ' f4_ref(' + x[b:d].strip() + ')' + x[d:]
            else: todo[a] = L[a][:b] + ' f4_ref(' + L[a][b:]; todo[c] = L[c][:d] + ')' + L[c][d:]
            continue
        elif re.match(r"no member named '\w+_f4x\d+_\d+' in the global namespace", e):
            p = re.sub(r'_f4x\d+_\d+$', '', w); new = re.sub(r'(?<![\w>])::\s*(?=%s\b)' % p, '', l)
        elif re.match(r"no member named '(.*)::\w+' in '\1'", e) and re.search(r'this\s*->\s*(\w+)\s*::\s*\1\s*\(', l):   # a constructor called by its name
            new = re.sub(r'this\s*->\s*(\w+)\s*::\s*\1\s*\(', r'::new ((void*)this, f4_here()) \1(', l)
        elif re.match(r"member '\w+' found in multiple base classes", e) and re.search(r'this\s*->\s*(\w+)\s*(<.*>)\s*::\s*~\1\s*\(\s*\)', l): new = re.sub(r'this\s*->\s*(\w+)\s*(<.*>)\s*::\s*~\1\s*\(\s*\)', r'{ typedef \1\2 f4_b; static_cast<f4_b*>(this)->f4_b::~f4_b(); }', l)
        elif (e.startswith(("no member named", 'member access into incomplete type')) and 'did you mean' not in e or re.match(r"no suitable member|member '\w+' found in multiple base", e)) and (re.search(r'(?:->|\.)\s*\w+\s*\(\s*\)|->\s*\w+', l) or 'operator delete' in l):
            # in a template that Visual C++ never went through for this class: a call to something that is nowhere, so that gen/externs.txt shows it if it is used after all
            f = re.search(r"'operator delete' in", e) and re.search(r'([\w:]+)::\s*operator delete\s*\(', l)
            if f: new = l[:f.start()] + 'f4_delete<%s>(' % f[1] + l[f.end():]
            else:
                k = re.search(r'((?:\w+(?:\.|->))*\w+)\s*->\s*(\w+)\s*(\(\s*\))?(?!\s*\()', l) if not w or 'incomplete' in e else next((x for x in re.finditer(r'((?:\w+(?:\.|->))*\w+)\s*->\s*(\w+)\s*(\(\s*\))?(?!\s*\()', l) if x[2] == w and x[1] != 'this'), None)
                if not k or k[1] == 'this': continue
                kind = 'call' if k[3] else 'field'; key = (kind, k[2]); new = l[:k.start()] + '::f4_%s_%s(%s, 0)' % (kind, k[2], k[1]) + l[k.end():]
                if key not in seen:
                    seen.add(key); M = k[2] + ('()' if k[3] else ''); f = 'f4_%s_%s' % (kind, k[2]); rt = 'decltype(p->%s)' % M if k[3] else 'decltype((p->%s))' % M
                    L[0] = 'template<class T> __forceinline auto %s(T* p, int) -> %s { return p->%s; } template<class T> int%s %s(T* p, long);\n#line 1\n' % (f, rt, M, '' if k[3] else '&', f) + L[0]
        elif e.startswith("expected ';' after expression") and re.match(r'\s*[\w:]+\s*<[^;()]*>::\w+\s+\w+\s*;', l): new = re.sub(r'^(\s*)', r'\1typename ', l)
        elif e.startswith("expected ')'") and re.search(r'\bunsigned\s+__int64\s*\((?!\s*(?:__\w+\s*)?\*)', l): new = re.sub(r'\bunsigned\s+__int64\s*\((?!\s*(?:__\w+\s*)?\*)', '(unsigned __int64)(', l)
        elif e.startswith('explicit specialization of') and 'after instantiation' in e and not re.search('dllimport', l):   # declared once more before its first use
            z = ERR.search(log, m.end()); u = re.search(r':(\d+):\d+: note: (?:implicit|explicit) instantiation first required here', log[m.end():z.start() if z else len(log)]); s = n
            while s > max(n - 4, 0) and not re.match(r'\s*template\s*<', L[s]): s -= 1
            j = s; head = ''
            while j < min(s + 12, len(L)) and '{' not in L[j] and ';' not in L[j]: head += re.sub(r'//.*', '', L[j]) + ' '; j += 1
            if not u or j >= len(L) or '{' not in L[j]: continue
            head += L[j][:L[j].index('{')]; to = at.get((path, int(u[1]))) or at.get((m[1].split('/')[-1], int(u[1])))
            if to is None or to >= n or ('fwd', head) in seen: continue
            if re.search(r'\)\s*(?:throw\(\)\s*)?:[^:]', head): head = re.sub(r'(\)\s*(?:throw\(\)\s*)?):[^:].*$', r'\1', head)
            k = to; here = scopes(L, s) or []
            while k > 0 and scopes(L, k) is None: k -= 1
            deep = scopes(L, k) or []; more = deep[len(here):] if deep[:len(here)] == here else []
            to = outermost(L, to, k if more else s)
            if to in todo: continue
            seen.add(('fwd', head)); todo[to] = '}' * len(more) + ' ' + head.strip() + '; ' + ' '.join(x + ' {' for x in more) + '\n#line %d\n' % next(k for (f, k), i in at.items() if i == to) + L[to]; continue
        elif re.match(r"use of undeclared identifier '(\w+)'", e) and w in KNOWN and ('known', w) not in seen:
            seen.add(('known', w)); L[0] = KNOWN[w] + '\n#line 1\n' + L[0]; first = False; continue
        elif re.match(r"deleted function '~\w+' cannot override|no suitable member 'operator delete' in|member 'operator delete' found in multiple base classes", e):
            # Visual C++ looks for a class's operator delete only where something is deleted, clang for every virtual destructor
            c = w[1:] if w[:1] == '~' else re.findall(r"'([^']*)'", e)[-1] if 'no suitable' in e else (re.search(r'\b(?:class|struct)\s+(\w+)', l) or ['', ''])[1]
            b = inside(L, n, re.sub(r'<.*', '', c).split('::')[-1]) if c else None
            if not b or ('delete', c) in seen or b[0] in todo: continue
            seen.add(('delete', c)); x = L[b[0]]; todo[b[0]] = x[:b[1]] + ' public: void operator delete(void* p) { ::f4_unclear_delete(p); } %s: ' % b[2] + x[b[1]:]; continue
        elif e.startswith("template specialization requires"):
            s = n if not re.match(r'\s*$', l) else n; new = 'template<> ' + l
        elif re.match(r"use of undeclared identifier 'Stat_\w+'", e) and re.search(r'template\s*<[^<>]*\b\w+\s+\w+\s*=\s*%s\s*>' % w, l): new = re.sub(r'\s*=\s*%s(?=\s*>)' % w, '', l)
        elif re.match(r"no template named|too few template arguments|use of undeclared identifier", e) and re.search(r'\b(class|typename)\s+\w+\s*=', l):   # a default that Visual C++ would only look at when it is used
            k = None
            for q in re.finditer(r'\b(?:class|typename)\s+\w+\s*=\s*', l):
                if q.end() <= col + 1 or k is None: k = q
            a = z = k.end(); d = 0; i = n; x = l
            while i < min(n + 8, len(L)):
                while z < len(x) and not (d == 0 and x[z] in ',>'): d += (x[z] == '<') - (x[z] == '>'); z += 1
                if z < len(x): break
                i += 1; z = 0; x = L[i] if i < len(L) else ''
            if i == n: new = l[:a] + 'void' + l[z:]
            else:
                if any(j in todo for j in range(n, i + 1)): continue
                todo[n] = l[:a] + 'void'; todo[i] = x[z:]
                for j in range(n + 1, i): todo[j] = ''
                continue
        elif re.match(r"'operator (new|delete)(\[\])?' cannot be declared inside a namespace", e):
            if re.match(r'\s*friend\b', l): todo[n] = '// ' + l; continue
            ns = scopes(L, n)
            if ns is None: continue
            k = n; depth = 0; body = False
            while k < len(L):
                c = re.sub(r'//.*', '', L[k]); depth += c.count('{') - c.count('}'); body |= '{' in c
                if (body and depth == 0) or (not body and ';' in c): break
                k += 1
            if k == len(L): continue
            whole = '\n'.join(re.sub(r'//.*', '', x) for x in L[n:k + 1]); g = re.match(r'\s*((?:inline|static|__forceinline|__declspec\s*\(\s*noinline\s*\)|extern)\s+)*(void\s*\*?)\s*(?:__cdecl\s+)?operator\s*(new|delete)\s*(\[\s*\])?\s*\(([^()]*)\)\s*(?:throw\s*\(\s*\))?\s*\{(.*)\}\s*;?\s*$', whole, re.S)
            if g:
                par = [x.strip() for x in g[5].split(',')]; nm = re.search(r'(\w+)$', par[1])[1] if len(par) == 2 and re.search(r'[*&\s]\w+$', par[1]) else None
                if len(par) == 2 and re.match(r'(?:const\s+)?void\s*\*\s*\w*$', par[1]) and (not re.sub(r'\(?[\w\s,]*\)?\s*;', '', g[6]).strip() if g[3] == 'delete' else nm and re.sub(r'(?:\(void\)\w+|\(\w+\));', '', re.sub(r'\s', '', g[6])) == 'return%s;' % nm):   # what <new> has as well
                    for i in range(n, k + 1): todo[i] = ''
                    if '#include <new>' not in L[0] and 'new' not in seen: seen.add('new'); todo[0] = '#include <new>\n#line 1\n' + todo.get(0, L[0])
                    continue
                if all(ns) and not any(x.startswith('extern') for x in ns):   # the body stays where it is, under a name of its own, and the operator outside calls it
                    seen.add('op%d' % len(seen)); own = 'f4_operator_%d' % len(seen); sc = '::'.join(re.sub(r'^(?:inline\s+)?namespace\s*', '', x) for x in ns); fn = '::%s::%s' % (sc, own); a = ', '.join('f4_param<%d, decltype(%s)>::type a%d' % (i, fn, i) for i in range(len(par))); more = ', void*' if False else ''
                    todo[n] = re.sub(r'operator\s*(?:new|delete)\s*(?:\[\s*\])?', own, l, count=1)
                    tail = ' %s inline %s operator %s%s(%s) throw() { return %s(%s); } %s' % ('}' * len(ns), g[2], g[3], '[]' if g[4] else '', a, fn, ', '.join('a%d' % i for i in range(len(par))), ' '.join(x + ' {' for x in ns))
                    todo[k] = todo.get(k, L[k]) + tail; continue
            names = [re.sub(r'^(?:inline\s+)?namespace\s*', '', x) for x in ns if not x.startswith('inline')]; use = ' using namespace %s;' % '::'.join(names) if names and all(names) else ''
            todo[n] = '}' * len(ns) + use + ' ' + l if k > n else '}' * len(ns) + use + ' ' + l + ' ' + ' '.join(x + ' {' for x in ns)
            if k > n: todo[k] = L[k] + ' ' + ' '.join(x + ' {' for x in ns)
            continue
        elif e.startswith('definition of variable with array type needs an explicit size'):   # the game's own data, declared without "extern"
            k = re.match(r'\s*', l).end(); new = l[:k] + 'extern ' + l[k:] if 'DAT_' in l and 'extern' not in l else None
        elif e.startswith('explicit specialization of') and 'after instantiation' in e and re.match(r'\s*template\s*<\s*>\s*__declspec\s*\(\s*dllimport\s*\)[^{}]*;\s*(?://.*)?$', l): new = '// ' + l   # the C++ library's header has it
        elif e.startswith(('expected class name', 'unknown class name')):   # a base that is not declared, in a template nobody uses: one that is missing only when somebody does
            k = re.match(r'\w+(?:\s*<[^<>]*>)?', l[col:]); p = next((x for x in (re.search(r'template\s*<\s*(class|typename|int|unsigned|bool)\s+(\w+)', L[i]) for i in range(n, max(n - 400, -1), -1) if i >= n - 1 or len(L[i]) - len(L[i].lstrip()) < len(l) - len(l.lstrip())) if x), None)
            if k and p: new = l[:col] + ('f4_none<%s>' if p[1] in ('class', 'typename') else 'f4_none_n<%s>') % p[2] + l[col + k.end():]
        elif e.startswith('enumeration previously declared with fixed underlying type'): new = re.sub(r'\benum\s+(\w+)(?!\s*:)', r'enum \1 : int', l, count=1)
        elif e.startswith(('expected \'(\' for function-style cast', 'type-id cannot have a name')): new = re.sub(r'\b(unsigned|signed|long)\s+(__int64|int|long|short|char)\s*\(', r'(\1 \2)(', l)
        elif re.match(r'(?:non-const|volatile) lvalue reference to type .* cannot bind to a (?:temporary|value)', e):
            r = re.match(r'\{(\d+):(\d+)-(\d+):(\d+)\}', rng)
            if r and int(r[1]) == int(r[3]) == n + 1: a, b = int(r[2]) - 1, int(r[4]) - 1; new = l[:a] + 'f4_ref(' + l[a:b] + ')' + l[b:]
            elif r and int(r[1]) == n + 1 and int(r[3]) - 1 not in todo and 0 < int(r[3]) - int(r[1]) < 40: x = int(r[3]) - 1; todo[n] = l[:int(r[2]) - 1] + 'f4_ref(' + l[int(r[2]) - 1:]; todo[x] = L[x][:int(r[4]) - 1] + ')' + L[x][int(r[4]) - 1:]; continue
        elif e.startswith("missing 'template' keyword prior to"):
            if l[col:].startswith(q[1] if w != 'template' else re.findall(r"'([^']*)'", e)[-1]): new = l[:col] + 'template ' + l[col:]
        elif e.startswith('reference to non-static member function must be called'):   # x.f<1>(y) without "template", seen as x.f < 1 > (y)
            if re.match(r'\w+\s*<', l[col:]) and re.search(r'(?:\.|->)\s*$', l[:col]): new = l[:col] + 'template ' + l[col:]
        elif re.match(r"(?:ordered )?comparison between pointer and (?:zero|integer)", e) and (m[1], m[2]) not in plain:   # two plain numbers without a sign to Visual C++
            r = re.findall(r'\{(\d+):(\d+)-(\d+):(\d+)\}', rng)
            if len(r) == 2 and all(int(x[0]) == int(x[2]) == n + 1 for x in r):
                (a, b), (c, d) = [(int(x[1]) - 1, int(x[3]) - 1) for x in r]; new = l[:a] + '((char*)(' + l[a:b] + '))' + l[b:c] + '((char*)(' + l[c:d] + '))' + l[d:]
        elif e.startswith('expression is not an integral constant expression') and '<<' in l:   # an enumerator that goes over 31 bits
            k = re.match(r'(\s*\w+\s*=\s*)(.*?)(\s*,?\s*(?://.*)?)$', l); new = k and k[1] + '(int)(' + re.sub(r'\b(\d+)\b(?![uU])', r'\1u', k[2]) + ')' + k[3]
        elif e.startswith('too few arguments to function call') and '__va_start' in l: new = re.sub(r'__va_start\s*\(\s*&\s*', '__builtin_va_start(', l)
        elif re.match(r"assigning to 'void \*' from (?:incompatible type 'const char\[|'[^']*' discards)", e):
            k = l.rfind('=', 0, col + 1); z = l.find(';', k)
            if k >= 0 and z > k and l[k + 1:k + 2] != '=': new = l[:k + 1] + ' (void*)(' + l[k + 1:z].strip() + ')' + l[z:]
        elif re.match(r"'static' member function '\w+' overrides a virtual function", e): new = re.sub(r'\b%s\s*\(\s*(?:void\s*)?\)' % re.findall(r"'([^']*)'", e)[1], '%s(f4_here = f4_here())' % re.findall(r"'([^']*)'", e)[1], l, count=1)
        elif e.startswith(('incompatible operand types', 'conditional expression is ambiguous')) and l.count('?') == 1 and l.count(';') == 1:
            # c ? derived : base is a base, c ? pointer : smart pointer a pointer, c ? A : B of two classes that turn into each other the second one
            z = l.index('?'); y = next((i for i in range(z, len(l)) if l[i] == ':' and l[i - 1] != ':' and l[i + 1:i + 2] != ':'), -1); f, g = re.findall(r"'([^']*)'", e)[:2]
            if y > 0:
                A, B, R = l[z + 1:y].strip(), l[y + 1:l.index(';')].strip(), l[l.index(';'):]
                if '*' in f and '*' not in g: B = '(%s)(%s)' % (re.sub(r'\s*const$', '', f), B)
                elif '*' not in f + g: A = '(const f4_plain<decltype(%s)>::type&)(%s)' % (B, A) if 'incompatible' in e else 'f4_plain<decltype(%s)>::type(%s)' % (B, A)
                else: continue
                new = l[:z] + '? ' + A + ' : ' + B + R
        elif e.startswith('template argument for template template parameter must be'): new = re.sub(r'::(\w+)(>\s*)$', r'::template \1\2', l)
        elif e.startswith('typename specifier refers to non-type member'):
            k = re.findall(r"'([^']*)'", e)[0]; new = re.sub(r'\btypename\s+(?=[\w:]+::%s\s*\()' % k, '', l) if 'typename ' in l else re.sub(r'(?<![\w.>:])%s\b' % k, 'this->' + k, l)
        elif re.match(r"member reference base type '.*\(\w+(?:<.*>)?::\w+\)' is not a structure", e):   # T x(member of a base class); taken for a declaration of a function
            k = re.search(r"::(\w+)\)'", e)[1]; z = next((i for i in range(n, max(n - 60, -1), -1) if re.search(r'\w\s+\w+\(%s\);' % k, L[i])), None)
            if z is not None and z not in todo: todo[z] = re.sub(r'\(%s\);' % k, '(this->%s);' % k, L[z])
            continue
        elif e.startswith('exception specifications are not allowed'): new = re.sub(r'\s*throw\s*\(\s*(?:\.\.\.)?\s*\)', '', l)
        elif e.startswith("expected ')'") and re.match(r'\s*__forceinline\s+[^;{]*;\s*(?://.*)?$', l): new = re.sub(r'__forceinline\s+', '', l, count=1)   # as a statement: a wish for this one call
        elif e.startswith('anonymous union at class scope must not have a storage specifier'): new = re.sub(r'\bmutable\s+(?=union)', '', l)
        elif re.match(r"member '(\w+)' has the same name as its class|forward declaration of \w+ cannot have a nested name", e) and re.match(r'\s*(?:struct|class)\s+[\w:]+\s*;+\s*$', l): new = '// ' + l
        elif e.startswith('cannot refer to type member') and re.search(r'([\w.>\[\]-]+)\s*\.\s*(\w+)\s*::\s*\2\s*\(', l): new = re.sub(r'([\w.>\[\]-]+)\s*\.\s*(\w+)\s*::\s*\2\s*\(', r'::new ((void*)&\1, f4_here()) \2(', l)
        elif e.startswith('C-style cast from rvalue to reference type'):
            k = re.compile(r'(\(\s*[\w:]+\s*&\s*\))\s*(\w+)\s*\(').search(l, max(col - 1, 0)); z = k and argument(L, n, k.start(2), 1)
            if z and z[1][0] == n and l[z[1][1]] == ')': new = l[:k.start(2)] + 'f4_ref(' + l[k.start(2):z[1][1] + 1] + ')' + l[z[1][1] + 1:]
        elif e.startswith('null non-type template argument must be cast'): new = re.sub(r'=\s*0\s*(?=[>,])', '= nullptr', l)
        elif e.startswith('target exception specification is not superset') and re.match(r'\s*[\w.>\[\]-]+\s*=\s*[^=;]+;', l): new = re.sub(r'^(\s*)([\w.>\[\]-]+)\s*=\s*([^=;]+);', r'\1*(void**)&\2 = (void*)(\3);', l)
        elif e.startswith('redefinition of') and re.match(r'\s*typename\s+[\w:]+::\w+\s*\(\s*%s\s*\)\s*;' % re.escape(w), l): new = re.sub(r'\btypename\s+', '', l, count=1)
        elif re.match(r"reinterpret_cast from .* casts away qualifiers", e): new = ccast(l, col)
        if new is not None and new != l: todo[n] = new
    if not todo and first: return None
    for n, x in todo.items(): L[n] = x.replace('\n', ' \n') if '\n' not in x else x
    return '\n'.join(L)
