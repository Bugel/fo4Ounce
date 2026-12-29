"""pieces.py: for arm.py. In clang's intermediate form: keep(), others(). In the source text: closures(), wanted()."""
import re, subprocess
from repair import scopes
KEEP = re.compile(r'^(define )(linkonce_odr|internal|available_externally dllimport)( [^\n]*?@(?:"([^"\n]*)"|([\w$.]+))\()', re.M)
def mine(u): return {re.sub(r'\?A0x[0-9a-f]{8}@', '?A0x@', f['symbol']) for f in u.get('functions', ())}
def keep(t, names):
    """An inline or static function of the game itself stays in the object also when every call to it was put in place."""
    lam = {n.split('<lambda')[0] for n in names if '<lambda' in n}; soft = lambda n: re.sub(r'QEA(?=[VUXDHIEMN])', 'PEA', n); names = {soft(n) for n in names}
    def one(m):
        n = (m[4] or m[5]).replace('\\01', '').replace('f4anon@', '?A0x@')
        if soft(n) not in names and not ('<lambda' in n and n.split('<lambda')[0] in lam): return m[0]
        return m[1] + ('weak_odr' if m[2] == 'linkonce_odr' else 'dso_local') + m[3]
    return KEEP.sub(one, t)

OTHERS = re.compile(r'^(define (dso_local |weak_odr dso_local |linkonce_odr dso_local |internal |)[^\n]*?@(?:"([^"\n]*)"|([\w$.]+))\([^\n]*?)( #\d+)?((?: comdat| align \d+| personality [^\n{]*?)*) \{$', re.M)
ALL = set()
def everything():
    if not ALL: import arm; ALL.update(int(f['address'], 16) for u in arm.units() for f in u['functions'])
    return ALL
def others(t, u):
    """A function the original calls at an address of its own, and which is the business of another file, stays a call: f4_decomp sometimes puts a stand-in
    for it here, with a body that only has to have the right effect on Visual C++, or a reduced class whose implied copy constructor does less than the real one."""
    call = {ANONYMOUS.sub('?A0x@', n) for n, a in u.get('symbols', {}).items() if isinstance(a, str) and 0x140001000 <= int(a, 16) < 0x142c0bf8f} - mine(u)
    # "@f4-second-body": static ones are not in the list. But f4_decomp also gives the methods of several classes the same FUN_ name (String's data and RefCountImpl in
    # 1421f8190); when the list names the function of this address, only that one is the game's.
    listed = {int(a, 16) for n, a in u.get('symbols', {}).items() if isinstance(a, str) and re.match(r'\??FUN_%x(?:@|$)' % int(a, 16), n)}
    call |= {n for n in {(m[3] or m[4]).replace('\\01', '').replace('f4anon@', '?A0x@') for m in OTHERS.finditer(t)} if (k := re.match(r'\??FUN_(14[0-9a-f]{7})(?:@|$)', n)) and int(k[1], 16) not in listed} - mine(u)
    # a function that f4_decomp has nowhere on its own (1426e0e90, "static inline" in the files that use it): the body here is all there is
    at = {ANONYMOUS.sub('?A0x@', n): int(a, 16) for n, a in u.get('symbols', {}).items() if isinstance(a, str) and a[:2] == '0x'}; whole = everything()
    call = {n for n in call if (at.get(n) or int((re.match(r'\??FUN_(14[0-9a-f]{7})(?:@|$)', n) or [0, '0'])[1], 16)) in whole}
    force = {' #' + k for k, x in re.findall(r'^attributes #(\d+) = \{([^\n]*)', t, re.M) if 'alwaysinline' in x}
    own = {f['address'][2:].lower() for f in u.get('functions', [])}; call = {n for n in call if not ((k := re.match(r'\??FUN_(14[0-9a-f]{7})(?=@|$)', n)) and k[1] in own)}   # the file's own under a name that clang spells otherwise (1406ae370)
    def one(m):
        n = (m[3] or m[4]).replace('\\01', '').replace('f4anon@', '?A0x@'); strong = m[2] in ('dso_local ', 'internal ', '')
        if n not in call or m[5] in force: return m[0]   # also inline and implied ones: 'symbols' has the names the original object refers to (dropped.py)
        STANDINS.append(n); return re.sub(r'^define (?:weak_odr |linkonce_odr |internal |available_externally )?', 'define available_externally ', m[1]) + ' noinline' + (m[5] or '') + (m[6] or '').replace(' comdat', '') + ' {'
    return OTHERS.sub(one, t)
DELETE = re.compile(r'^(\s*)call void @"\?\?1([^"\n]*)@@QEAA@XZ"\(ptr [^\n]*?(%[\w.]+)\)[^\n\[]*(\[ "funclet"[^\n]*\])?[^\n]*(\n\s*call void @"\?\?3[^"\n]*"\(ptr [^\n]*?(%[\w.]+)\)[^\n]*$)?', re.M)
def deleting(t, u):
    """`delete p' and `p->~X()' of a class without a virtual destructor: where the original calls the game's `scalar deleting destructor', so does this. Clang
    would put the destructor's body in the file there, and that is f4_decomp's stand-in, which nobody compared with the game: only the call to it was."""
    plain_ = lambda n: ANONYMOUS.sub('?A0x@', n.replace('f4anon@', '?A0x@')); S = u.get('symbols', {})
    G = {plain_(n[4:-len('@@QEAAPEAXI@Z')]): n for n, a in S.items() if n.startswith('??_G') and n.endswith('@@QEAAPEAXI@Z') and isinstance(a, str)}; has = {plain_(n) for n in S} | mine(u)
    if not G: return t
    used = set(); k = [0]
    def one(m):
        n = G.get(plain_(m[2])); gone = m[5] and m[6] == m[3]
        if not n or plain_(n) in mine(u) or not gone and '??1%s@@QEAA@XZ' % plain_(m[2]) in has: return m[0]
        used.add(n); k[0] += 1; return '%s%%f4del.%d = call ptr @"%s"(ptr %s, i32 %d) %s%s' % (m[1], k[0], n, m[3], bool(gone), m[4] or '', '' if gone else m[5] or '')
    t = DELETE.sub(one, t)
    return t + ''.join('\ndeclare dso_local ptr @"%s"(ptr, i32)\n' % n for n in sorted(used) if not re.search(r'^(?:declare|define) [^\n]*@"%s"\(' % re.escape(n), t, re.M))
CKREAD = re.compile(r'^(\s*)(%[\w.]+) = getelementptr inbounds i8, ptr (%[\w.]+), i64 -(\d+)\n\s*(%[\w.]+) = load i64, ptr \2, align (\d+)(\n\s*%[\w.]+ = getelementptr inbounds [^\n]*, ptr \3, i64 \5)$', re.M)
CKMAKE = re.compile(r'^(\s*)store i64 (%?[\w.]+), ptr (%[\w.]+), align \d+\n\s*(%[\w.]+) = getelementptr inbounds i8, ptr \3, i64 8$', re.M); COOKIES = []
def cookies(t):
    """The number of elements in front of an array from new[] has 4 bytes for Visual C++ and stands in max(4, the elements' alignment) bytes; clang takes 8 for both.
    Seen in the exe: 40 places with 4, 99 with 8, 43 with 16. The game's own code takes an array back with these offsets. COOKIES: what could not be decided."""
    if 'i64 8' not in t and 'i64 -' not in t: return t
    k = [0]
    def read(m):
        k[0] += 1; o = 4 if m[4] == '8' and int(m[6]) <= 4 else int(m[4])
        return '%s%s = getelementptr inbounds i8, ptr %s, i64 -%d\n  %%f4ck.%d = load i32, ptr %s, align 4\n  %s = zext i32 %%f4ck.%d to i64%s' % (m[1], m[2], m[3], o, k[0], m[2], m[5], k[0], m[7])
    t = CKREAD.sub(read, t)
    def function(f):
        s = f[0]; ed = []
        for m in CKMAKE.finditer(s):
            n, p, g = m[2], m[3], m[4]; al = None; c = re.search(r'^\s*%s = (?:call|invoke) [^\n]*\(i64 (?:noundef )?(%%?[\w.]+)' % re.escape(p), s, re.M)
            if not c: continue                                                  # not from an operator new[]: some other counter
            over = size = None
            if c[1][0] == '%':
                x = re.search(r'^\s*%s = select i1 %%[\w.]+, i64 -1, i64 (%%[\w.]+)$' % re.escape(c[1]), s, re.M); x = x and re.search(r'^\s*%s = extractvalue \{ i64, i1 \} (%%[\w.]+), 0$' % re.escape(x[1]), s, re.M)
                over = x and re.search(r'^\s*%s = call \{ i64, i1 \} @llvm\.uadd\.with\.overflow\.i64\(i64 (%%?[\w.]+), i64 8\)$' % re.escape(x[1]), s, re.M)
                if not over: continue
                y = re.search(r'^\s*%s = extractvalue \{ i64, i1 \} (%%[\w.]+), 0$' % re.escape(over[1]), s, re.M); y = y and re.search(r'^\s*%s = call \{ i64, i1 \} @llvm\.umul\.with\.overflow\.i64\(i64 %%?[\w.]+, i64 (\d+)\)$' % re.escape(y[1]), s, re.M); size = int(y[1]) if y else 1 if over[1] == n else None
            elif n.isdigit() and int(n): size = (int(c[1]) - 8) // int(n)
            for q in re.finditer(r'^\s*(%%[\w.]+) = phi ptr \[ %s, ' % re.escape(g), s, re.M):   # the constructor's call has the elements' alignment
                a = re.search(r'\bptr (?:noundef )?(?:nonnull )?align (\d+)[^,\n]*? %s[,)]' % re.escape(q[1]), s)
                if a: al = int(a[1]); break
            if al is None and size and size % 8: al = 4
            if al is None: COOKIES.append((s[:s.index('(')][-160:], size)); continue
            if al > 4: continue
            k[0] += 1; ed.append((m.start(), m.end(), '%s%%f4ck.%d = trunc i64 %s to i32\n  store i32 %%f4ck.%d, ptr %s, align 4\n  %s = getelementptr inbounds i8, ptr %s, i64 4' % (m[1], k[0], n, k[0], p, g, p)))
            ed.append((over.end() - 2, over.end() - 1, '4') if over else (c.start(1), c.end(1), str(int(c[1]) - 4)))
        for b, e, x in sorted(ed, reverse=True): s = s[:b] + x + s[e:]
        return s
    return re.sub(r'^define .*?^}', function, t, flags=re.M | re.S) if CKMAKE.search(t) else t
STANDINS = []; ANONYMOUS = re.compile(r'\?A0x[0-9a-f]{8}@')

CLOSURE = re.compile(r'\?\?_([GEF])(.*)@@QEAA(?:PEAXI@Z|XXZ)$')
def closures(u, text):
    """The functions Visual C++ makes by itself and clang never does, written out: `scalar deleting destructor' and `vector deleting destructor' of a
    class whose destructor is not virtual, `default constructor closure'. Each goes to the end of its own part of the file."""
    for f in u['functions']:
        m = CLOSURE.match(f['symbol'])
        if not m or (m[1] == 'F') != f['symbol'].endswith('XXZ'): continue
        name = subprocess.run(['llvm-undname', '??1%s@@QEAA@XZ' % m[2]], capture_output=True, text=True).stdout; k = re.search(r'__cdecl (.*)::~', name)
        if not k: continue
        a = f['address'][2:]; t = re.sub(r'\b(?:class|struct|enum|union) ', '', k[1]); d = 'extern "C" %s f4_closure_%s(%s) __asm__("%s");\n%s f4_closure_%s(%s) ' ; T = 'f4_class_' + a
        if m[1] == 'F': c = ('void', a, T + '* p', f['symbol'], 'void', a, T + '* p'); b = '{ ::new ((void*)p, f4_here_%s()) %s(); }\n' % (a, T); d = 'struct f4_here_%s {}; inline void* operator new(size_t, void* p, f4_here_%s) { return p; }\n' % (a, a) + d
        else:
            c = ('void*', a, T + '* p, unsigned int f', f['symbol'], 'void*', a, T + '* p, unsigned int f'); b = 'if (f & 1) delete p; else p->~%s(); return p; }\n' % T
            b = '{ ' + b if m[1] == 'G' else '{ if (f & 2) { unsigned int* n = (unsigned int*)((char*)p - (__alignof(%s) > 4 ? __alignof(%s) : 4)); if (f & 1) delete[] p; else for (size_t i = *n; i-- > 0;) p[i].~%s(); return n; } ' % (T, T, T) + b
        s = text.find('// @f4 0x%s' % a); e = text.find('\n// @f4 0x', s + 1) if s >= 0 else -1; e = len(text) if e < 0 else e
        text = text[:e] + '\ntypedef ::%s %s;\n' % (t, T) + d % c + b + text[e:]
    return text

def wanted(text, want):
    """want: [(address, name)] of functions that clang left out as used by nobody: it knows templates and functions with a lambda's type as this file's own."""
    for a, sym in want:
        s = text.find('// @f4 0x%s' % a); s = max(s, 0); e = text.find('\n// @f4 0x', s + 1); e = len(text) if e < 0 else e; part = text[s:e]
        k = re.match(r'\?\??\$?(\w+)@', sym)
        if k:
            for m in reversed(list(re.finditer(r'\b%s\b(?:\s*<[^;{}]*?>)?\s*\(' % k[1], part))):
                i = m.end() - 1; d = 0
                while i < len(part):
                    d += (part[i] == '(') - (part[i] == ')'); i += 1
                    if d == 0: break
                if not re.match(r'\s*(?:const\s*)?(?:throw\s*\(\s*\)\s*)?(?::[^:;{][^;{]*)?\{', part[i:]): continue
                b = max(part.rfind(c, 0, m.start()) for c in ';{}') + 1; g = re.match(r'(?:\s|//[^\n]*\n|#[^\n]*\n|/\*.*?\*/)*(?:template\s*<[^;{}]*?>\s*(?=[\w_]))*', part[b:m.start()], re.S); b += g.end()
                if part[b:m.start()].strip() in ('', 'return', 'new'): continue
                part = part[:b] + '__attribute__((used)) ' + part[b:]
        tail = []
        if sym.startswith('??1'):   # a destructor the compiler writes
            c = re.search(r'__cdecl (.*)::~', subprocess.run(['llvm-undname', sym], capture_output=True, text=True).stdout)
            if c: c = re.sub(r'\b(?:class|struct|enum|union) |`anonymous namespace\'::', '', c[1]); tail.append('typedef ::%s f4_class_%s; void f4_use_%s(f4_class_%s* p) { p->f4_class_%s::~f4_class_%s(); }' % (c, a, a, a, a, a))
        L = part.split('\n')
        for i, l in enumerate(L):   # template class X<...>; is to see the members that are written after it
            if re.match(r'\s*template\s+(?:class|struct)\s+[^;{}]*;\s*$', l):
                st = scopes(L, i)
                if st is not None: tail.append(' '.join(x + ' {' for x in st) + l + '}' * len(st)); L[i] = ''
        text = text[:s] + '\n'.join(L) + '\n' + '\n'.join(tail) + '\n' + text[e:]
    return text

