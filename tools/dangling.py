"""dangling.py: for arm.cl. f4_decomp has helpers that give back the address of a variable of their own (`const Key& k = p ? Key(p) : Key(&none); return *&k;' in 1400f31f0). Visual C++ puts
such a helper in place and the variable stays on the caller's stack; clang takes the variable for dead and leaves out what depends on it. Here these helpers are found; they are put in
place before the optimizer runs, without marks for the end of their variables (opt's always-inline)."""
import re
HEAD = re.compile(r'^define ([^@\n]*?)ptr ((?:\S+\([^)\n]*\) |[a-z_]+ )*)?@(?:"([^"]*)"|([\w.$]+))\([^\n]*\{$')
CALL = re.compile(r'(%[\w.]+) = (?:tail |notail )?(?:call|invoke) [^@\n]*@(?:"([^"]*)"|([\w.$]+))\(')
def own(f, bad):
    """does this function give back the address of a variable of its own (or what a helper in bad gives back)?"""
    L = f.split('\n'); var = set(); holds = set(); n = -1
    for l in L:
        m = re.match(r'\s*(%[\w.]+) = alloca ', l)
        if m: var.add(m[1])
        m = CALL.search(l)
        if m and (m[2] or m[3]) in bad: var.add(m[1])
    if not var: return False
    while n != len(var) + len(holds):
        n = len(var) + len(holds)
        for l in L:
            m = re.match(r'\s*store ptr (%[\w.]+), ptr (%[\w.]+)', l)
            if m:
                if m[1] in var: holds.add(m[2])
                continue
            m = re.match(r'\s*(%[\w.]+) = (load ptr, ptr |getelementptr inbounds [^\n]*?, ptr |phi ptr |select i1 )(.*)', l)
            if not m: continue
            v = re.findall(r'%[\w.]+', m[3])
            if m[2][0] == 'l': ok = v and v[0] in holds
            elif m[2][0] == 'g': ok = v and v[0] in var
            else: ok = any(x in var for x in v)
            if ok: var.add(m[1])
    return any(m and m[1] in var for m in (re.match(r'\s*ret ptr (%[\w.]+)', l) for l in L))
def dangling(t, mine):
    """(the text, how many): the helpers marked alwaysinline, without the marks for the end of variables in them"""
    F = {}
    for m in re.finditer(r'^define [^\n]*\{$.*?^\}', t, re.M | re.S):
        h = HEAD.match(m[0].split('\n', 1)[0])
        if h and ('linkonce_odr' in h[1] or 'internal' in h[1]) and (h[3] or h[4]) not in mine: F[h[3] or h[4]] = m
    bad = set(); n = -1
    while n != len(bad): n = len(bad); bad |= {k for k, m in F.items() if k not in bad and own(m[0], bad)}
    if not bad: return t, 0
    for k in sorted(bad, key=lambda k: -F[k].start()):
        m = F[k]; s = re.sub(r'^\s*call void @llvm\.lifetime\.[^\n]*\n', '', m[0], flags=re.M); h, b = s.split('\n', 1); h = re.sub(r' #\d+(?=[^\n]*\{$)', ' #9999', h, count=1) if re.search(r'\) #\d+|\) (?:comdat )?(?:align \d+ )?', h) and ' #' in h else h
        t = t[:m.start()] + h + '\n' + b + t[m.end():]
    return t + '\nattributes #9999 = { alwaysinline }\n', len(bad)

def live(t, mine):
    """the whole step: (the text, how many helpers)"""
    import os, subprocess, tempfile
    t, n = dangling(t, mine)
    if not n: return t, 0
    bad = {m[1] or m[2] for m in re.finditer(r'^define [^@\n]*@(?:"([^"]*)"|([\w.$]+))\([^\n]* #9999[^\n]*\{$', t, re.M)}
    name = lambda l: (lambda m: m and (m[1] or m[2]))(re.match(r'define [^@\n]*@(?:"([^"]*)"|([\w.$]+))\(', l)); at = set()
    for m in re.finditer(r'^define [^\n]*\{$.*?^\}', t, re.M | re.S):
        if any((c[2] or c[3]) in bad for c in CALL.finditer(m[0])): at.add(name(m[0]))
    with tempfile.TemporaryDirectory(prefix='f4opt') as d:
        a, b = os.path.join(d, 'a.ll'), os.path.join(d, 'b.ll'); open(a, 'w', errors='surrogateescape').write(t); r = subprocess.run(['/usr/lib/llvm-19/bin/opt', '-S', '-passes=always-inline', a, '-o', b], capture_output=True, text=True)
        if r.returncode: raise RuntimeError('opt: ' + r.stderr[:300])
        t = open(b, errors='surrogateescape').read()
    def one(m): return re.sub(r'^\s*call void @llvm\.lifetime\.[^\n]*\n', '', m[0], flags=re.M) if name(m[0]) in at else m[0]
    return re.sub(r'^define [^\n]*\{$.*?^\}', one, t, flags=re.M | re.S), n
