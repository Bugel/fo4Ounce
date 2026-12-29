#!/usr/bin/env python3
"""Compile f4_decomp units for ARM64 with clang, keeping Microsoft's ABI (struct layout, vtables, names), as COFF objects.
usage: arm.py [--every K] [--offset N] [--jobs N] [--only TEXT] [--obj DIR]   prints how many compile and the commonest errors"""
import argparse, collections, json, os, re, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from repair import repair
from faithful import faithful, places
from blocks import blocks
from dangling import live
from vectors import vectors
from statics import statics
import wide
from pieces import mine, keep, others, closures, wanted, deleting, cookies
import args
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
HERE = Path(__file__).resolve().parent.parent; FO4 = HERE.parent; SRC = HERE / 'out/tree'; DEC = FO4 / 'f4_decomp'; M = FO4 / 'msvc'
VS = M / 'vs2012/Program Files/Microsoft Visual Studio 11.0/VC/include'; KIT = M / 'vs2012/Windows Kits/8.0/Include'
CLANG = os.environ.get('F4_CLANG') or str(HERE / 'out/clang/clang-f4x')   # made by clang-x64abi/build.sh: x64's calling rules, and clang 19 with Visual C++ 2012's class layout (host/clang-f4/RecordLayoutBuilder.cpp)
RES = subprocess.run(['clang', '-print-resource-dir'], capture_output=True, text=True).stdout.strip() + '/include'
VER = {'vs2012': '17.00.61030', 'vs2010': '16.00.40219', 'vs2008': '15.00.30729', 'vs2005': '14.00.50727'}

def flags(u):
    f = u['flags']; o = '-O2'
    a = [CLANG, '--target=aarch64-pc-windows-msvc', '-c', '-w', o, '-x', 'c' if '/TC' in f or u['source'].endswith('.c') else 'c++',
         '-fms-compatibility', '-fms-extensions', '-fms-compatibility-version=' + VER[u['compiler']], '-fdelayed-template-parsing',
         '-nostdinc', '-U_M_ARM64', '-U_ARM64_', '-D_M_X64=100', '-D_M_AMD64=100', '-D_AMD64_', '-D_WIN64', '-D_MT', '-D_DLL',
         '-fno-strict-aliasing', '-fwrapv', '-fno-delete-null-pointer-checks', '-ffp-contract=off', '-fno-stack-protector', '-femulated-tls', '-fdata-sections',
         '-fms-volatile', '-DF4_LENIENT',
         # what the C++ rules leave open and clang uses against the program, but Visual C++ 2012 did not:
         '-fno-strict-return', '-fno-finite-loops', '-ftrivial-auto-var-init=zero', '-ftrivial-auto-var-init-max-size=64', '-Xclang', '-disable-lifetime-markers', '-Wno-everything', '-ferror-limit=60', '-fdiagnostics-print-source-range-info', '-fno-caret-diagnostics']
    if '/TC' not in f: a += ['-fcheck-new', '-fno-assume-sane-operator-new', '-include', str(HERE / 'shim/f4_fix.h'), '-std=c++14', '-fno-sized-deallocation', '-fno-threadsafe-statics', '-Xclang', '-fno-aligned-allocation' ]
    if '/EHsc' in f: a += ['-fexceptions', '-fcxx-exceptions']
    for d in [HERE / 'shim', HERE / 'shim/case']: a += ['-isystem', str(d)]
    for x in ['include'] + u.get('include', []): a += ['-I', str(SRC / x)]
    for d in (RES, VS, KIT / 'shared', KIT / 'um'): a += ['-isystem', str(d)]
    return a

def units():
    return [args.symbols(u) for p in sorted((DEC / 'build/units').glob('*.json')) for u in json.loads(p.read_text())['units']]

# x86 turns a floating-point number that does not fit the integer, and NaN, into the smallest integer; ARM saturates. The game was built for x86.
F2I = """
define internal i32 @f4_%(n)s_i32(%(t)s %%x) alwaysinline { %%i = call i32 @llvm.fptosi.sat.i32.%(s)s(%(t)s %%x)
 %%c = fcmp olt %(t)s %%x, 0x41E0000000000000
 %%r = select i1 %%c, i32 %%i, i32 -2147483648
 ret i32 %%r }
define internal i64 @f4_%(n)s_i64(%(t)s %%x) alwaysinline { %%i = call i64 @llvm.fptosi.sat.i64.%(s)s(%(t)s %%x)
 %%c = fcmp olt %(t)s %%x, 0x43E0000000000000
 %%r = select i1 %%c, i64 %%i, i64 -9223372036854775808
 ret i64 %%r }
define internal i64 @f4_%(n)s_u64(%(t)s %%x) alwaysinline { %%b = fcmp oge %(t)s %%x, 0x43E0000000000000
 %%y = fsub %(t)s %%x, 0x43E0000000000000
 %%k = fcmp olt %(t)s %%y, 0x43E0000000000000
 %%u = and i1 %%b, %%k
 %%z = select i1 %%b, %(t)s %%y, %(t)s %%x
 %%a = select i1 %%u, i64 -9223372036854775808, i64 0
 %%i = call i64 @f4_%(n)s_i64(%(t)s %%z)
 %%r = add i64 %%i, %%a
 ret i64 %%r }
declare i32 @llvm.fptosi.sat.i32.%(s)s(%(t)s)
declare i64 @llvm.fptosi.sat.i64.%(s)s(%(t)s)
"""
CONV = re.compile(r'^(\s*)(%\S+) = fpto([su])i (float|double) (\S+) to (i\d+)(.*)$', re.M)
def conversions(t):
    used = set(); k = [0]
    def one(m):
        sp, r, sign, ty, x, to, rest = m.groups(); n = int(to[1:]); k[0] += 1; q = '%%f4conv.%d' % k[0]
        if n > 64: return m[0]
        if os.environ.get('F4_NOU64') is not None and sign == 'u' and n != 32: 
            if n == 64: return m[0]
            sign = 's'
        if n == 64 and sign == 'u': used.add(ty); return '%s%s = call i64 @f4_%s_u64(%s %s)' % (sp, r, ty, ty, x)
        w = 64 if n == 64 or sign == 'u' else 32; used.add(ty); call = 'call i%d @f4_%s_i%d(%s %s)' % (w, ty, w, ty, x)
        return '%s%s = %s' % (sp, r, call) if n == w else '%s%s = %s\n%s%s = trunc i%d %s to %s' % (sp, q, call, sp, r, w, q, to)
    t = CONV.sub(one, t)
    return t + ''.join(F2I % dict(n=x, t=x, s={'float': 'f32', 'double': 'f64'}[x]) for x in sorted(used) if 'declare i32 @llvm.fptosi.sat.i32.' + {'float': 'f32', 'double': 'f64'}[x] not in t)

# A bool in memory: Visual C++ takes any byte but 0 as true, clang only looks at the lowest bit and assumes 0 or 1.
BOOL = re.compile(r'^(\s*%\S+ = )trunc i8 (\S+) to i1$', re.M); RANGE = re.compile(r'^(\s*%\S+ = load (?:volatile )?i8, .*?), !range ![0-9]+', re.M); NOUNDEF = re.compile(r'^(\s*%\S+ = load (?:volatile )?i8, .*?), !noundef ![0-9]+', re.M)
def bools(t): return NOUNDEF.sub(r'\1', RANGE.sub(r'\1', BOOL.sub(r'\1icmp ne i8 \2, 0', t)))

# Shifts by the width or more: nothing is left in Visual C++ when the count is a constant, and the processor takes the count modulo the width when it is
# not; for clang both are undefined, and it drops the code around them. The promises on arguments and results (not null, readable, defined) go too.
SHIFT = re.compile(r'^(\s*)(%\S+) = (shl|lshr|ashr)((?: nuw| nsw| exact)*) (i32|i64) (\S+), (\S+)$', re.M)
PROMISE = re.compile(r' (?:noundef|nonnull|dereferenceable(?:_or_null)?\(\d+\))(?=[ ,)])')
def shifts(t):
    k = [0]
    def one(m):
        sp, r, op, fl, ty, x, n = m.groups(); w = int(ty[1:])
        if re.match(r'-?\d+$', n):
            if 0 <= int(n) < w: return m[0]
            return '%s%s = ashr %s %s, %d' % (sp, r, ty, x, w - 1) if op == 'ashr' else '%s%s = and %s %s, 0' % (sp, r, ty, x)
        k[0] += 1; return '%s%%f4sh.%d = and %s %s, %d\n%s%s = %s %s %s, %%f4sh.%d' % (sp, k[0], ty, n, w - 1, sp, r, op, ty, x, k[0])
    return PROMISE.sub('', SHIFT.sub(one, t))

# f4_decomp sometimes gives a local object fewer bytes than its constructor writes: in Visual C++'s frame nothing important was behind it, in clang's the return address is.
PAD = re.compile(r'^(\s*%\S+ = alloca )((?:%"[^"]*"|%[\w.$]+|\[\d+ x [^\n]*?\])(?=, align))(, align \d+)', re.M)
PADONE = re.compile(r'^(\s*%\S+ = alloca )(i1|i8|i16|i32|float)(?=, align), align \d+', re.M)   # `uint32_t local; f(p, &local, ...)' where f writes an iterator there (14148a8b0)
# ... and one of 8 bytes when the code itself counts to a place behind it: `uint64_t tmp; f((uint32_t*)((uint8_t*)&tmp + 0x10))' in 141cdd890
EIGHT = re.compile(r'^(\s*(%\S+) = alloca )(i64|ptr|double)(?=, align), align \d+', re.M)
def eights(t):
    def one(f):
        far = {v for v, n in re.findall(r'getelementptr (?:inbounds )?i8, ptr (%[\w.]+), i64 (\d+)', f[0]) if int(n) >= 8}
        return EIGHT.sub(lambda m: '%s{ %s, [64 x i8] }, align 16' % (m[1], m[3]) if m[2] in far else m[0], f[0]) if far else f[0]
    return re.sub(r'^define .*?^}', one, t, flags=re.M | re.S)
def pads(t): return PADONE.sub(r'\1{ \2, [64 x i8] }, align 8', PAD.sub(r'\1{ \2, [64 x i8] }\3', eights(t)))

# The place for a result goes in x0 (or x1 behind "this") like any first argument, not in x8, and may be the same as another argument's.
SRET = re.compile(r'ptr ((?:[a-z_]+ )*)sret\(')
def srets(t): return SRET.sub(lambda m: 'ptr inreg ' + m[1].replace('inreg ', '').replace('noalias ', '') + 'sret(', t)

# ... and copying a bool, or making a number of it, keeps the byte as it is: f4_decomp calls some bytes bool that hold other values (1424e76c0: the key of a table).
TOI1 = re.compile(r'^\s*(%\S+) = trunc i8 (\S+) to i1$', re.M); FROMI1 = re.compile(r'^(\s*%\S+) = zext i1 (%\S+) to (i\d+)$', re.M)
TOFLOAT = re.compile(r'^(\s*%\S+ = uitofp )i1 (%\S+)( to (?:float|double))$', re.M)      # 1405a25d0: a level of 0 to 3 that its caller calls bool
def bytes_(t):
    def one(f):
        m = dict(TOI1.findall(f)); f = TOFLOAT.sub(lambda x: '%si8 %s%s' % (x[1], m[x[2]], x[3]) if x[2] in m else x[0], f) if os.environ.get('F4_NOBYTE') is None else f; return FROMI1.sub(lambda x: x[0] if x[2] not in m else '%s = or i8 %s, 0' % (x[1], m[x[2]]) if x[3] == 'i8' else '%s = zext i8 %s to %s' % (x[1], m[x[2]], x[3]), f)
    return re.sub(r'^define .*?^}', lambda f: one(f[0]), t, flags=re.M | re.S)

# The rule-based decompiler writes a call through a table as "uint64_t f(...)". That is no function with a variable number of arguments, where ARM would put
# floats in other registers: call it like any other. Arguments missing in it are put back by faithful.py.
DOTS = re.compile(r'^(\s*(?:%\S+ = )?(?:tail )?(?:call|invoke) (?:\w+ )*?(?:\S+)) \(\.\.\.\) (?=[%@])(?!@llvm\.)', re.M)

import bytebool, nans as nans_, states as states_
def named(t):
    """clang numbers what has no name (%5) and takes the numbers in their order only. A rule that puts a value elsewhere (keep(): the result of an invoke goes to the block where it goes on) breaks that:
    so all of them get names (%f4n5)"""
    if re.search(r'^%\d+ = type', t, re.M): return t
    def one(f):
        q = [x if i % 2 else re.sub(r'%(\d+)\b', r'%f4n\1', x) for i, x in enumerate(re.split(r'("(?:[^"\\]|\\.)*")', f[0]))]
        r = re.sub(r'^(\d+):', r'f4n\1:', ''.join(q), flags=re.M); h, b = r.split('\n', 1)      # the first block has a number too, the next after the parameters, and stands nowhere
        return r if re.match(r'[\w.$-]+:', b) or '"' == b[:1] else '%s\nf4n%d:\n%s' % (h, len(set(re.findall(r'%(\d+)\b', re.sub(r'"(?:[^"\\]|\\.)*"', '', f[0].split('\n', 1)[0])))), b)
    return re.sub(r'^define .*?^}', one, t, flags=re.M | re.S)
DOTTED = re.compile(r'^(\s*(?:%\S+ = )?(?:tail |musttail |notail )?(?:call|invoke) [^\n(]*)\(([^()\n]*\.\.\.)\)(?= [@%])', re.M)      # f(ptr, i1, ...): the types stand there once more
def BB(t): return DOTTED.sub(lambda m: '%s(%s)' % (m[1], re.sub(r'\bi1\b', 'i8', m[2])), bytebool.bytebool(t)) if os.environ.get('F4_NOBYTE') is None else t       # bool arguments and results are bytes
def NN(u, t): return nans_.nans(t) if '/fp:fast' in u['flags'] and os.environ.get('F4_NONAN') is None else t   # Visual C++'s comparisons with NaN under /fp:fast
def names(u):
    """The game's address for a name in this unit's code"""
    d = {n: int(a if isinstance(a, str) else a[0], 16) for n, a in u.get('symbols', {}).items()}; d.update({f['symbol']: int(f['address'], 16) for f in u.get('functions', [])})
    listed = {a for n, a in d.items() if re.match(r'\??FUN_%x(?:@|$)' % a, n)}
    bare = {re.sub(r'\?A0x[0-9a-f]{8}@', '', n): a for n, a in d.items() if '?A0x' in n}   # unnamed namespaces
    def of(n):
        n = re.sub(r'_f4x\d+_\d+(?=@|$)', '', n)
        if n in d: return d[n]
        if n.replace('f4anon@', '') in bare: return bare[n.replace('f4anon@', '')]
        m = re.match(r'\??FUN_(14[0-9a-f]{7})(?=@|$)', n)
        if m: a = int(m[1], 16); return a if a not in listed else None   # another class's method of the same name
        return d.get(n.replace('f4anon@', ''))
    return of

def cl(u, src, out, more=()):
    """Compile by way of clang's intermediate form, where two things are changed: conversions() and the start-up functions, which must stay apart."""
    ll = Path(str(out) + '.ll'); fl = [x for x in flags(u) if x != '-c']
    r = subprocess.run(fl + ['-Xclang', '-disable-llvm-passes', '-emit-llvm', '-S', *more, str(src), '-o', str(ll)], capture_output=True, text=True, timeout=300, env=dict(os.environ, F4_NODEVIRT='1') if u.get('apart') else None)
    if r.returncode: return False, r.stderr
    t = ll.read_text(errors='surrogateescape'); t = re.sub(r'^(define internal void @"[^"]*\?\?__[EF][^"]*"\([^)]*\))', r'\1 noinline', t, flags=re.M); t = others(keep(srets(pads(shifts(bools(bytes_(BB(conversions(NN(u, faithful(DOTS.sub(r'\1 ', blocks(places(vectors(wide.wide(statics(deleting(cookies(t), u), names(u))), names(u))[0], names(u)), names(u))), names(u)))))))))), mine(u)), u); t = states_.states(t, names(u)); t = named(t); t, n = live(t, mine(u)); ll.write_text(t, errors='surrogateescape')
    if n and os.environ.get('F4_BLOCKS'): open(os.environ['F4_BLOCKS'], 'a').write('dangling %s %d\n' % (u['source'], n))
    r = subprocess.run([CLANG, '--target=aarch64-pc-windows-msvc', '-c', '-w', '-O2', '-femulated-tls', '-fdata-sections', '-ffp-contract=off', '-x', 'ir', str(ll), '-o', str(out)], capture_output=True, text=True, timeout=300); ll.unlink()
    return r.returncode == 0, r.stderr

def fixed(u, src, out, more, log):
    """A file that clang refuses: repair it step by step (repair.py) for as long as that helps."""
    text = src.read_text(errors='surrogateescape'); t = src.parent / ('%s.f4r%d%s' % (src.stem[:80], os.getpid(), src.suffix)); seen = set()
    if '/TC' in u['flags'] or src.suffix == '.c': return False, log
    try:
        for i in range(40):
            new = repair(text, log.replace(str(t), str(src)), src.name, seen)
            if new is None and '-fno-access-control' not in more and re.search(r"error: (?:'[^']*' is a (?:private|protected) member|calling a (?:private|protected)|cannot cast (?:private|protected))", log): more = [*more, '-Xclang', '-fno-access-control']; new = text   # which function is meant does not depend on it
            if new is None and '-std=c++17' not in more and re.search(r'error: (?:no matching constructor for initialization|call to implicitly-deleted copy|calling a private)', log): more = [*more, '-std=c++17']; new = text   # a returned object is not copied, so it needs no way to be copied
            if new is None: return False, log
            text = new; t.write_text(text, errors='surrogateescape')
            if os.environ.get('F4_KEEP'): Path(os.environ['F4_KEEP']).write_text(text, errors='surrogateescape')
            good, log = cl(u, t, out, more)
            if good: return True, ''
        return False, log
    finally: t.unlink(missing_ok=True)

EMPTY = re.compile(r'\bunion(\s*)\{((?:\s|//[^\n]*\n|/\*.*?\*/)*)\}(\s*;)', re.S)
def unions(text):
    """A nameless union without members: clang puts 8 bytes between it and an empty base that follows, Visual C++ does not (142362db0). With one byte in it both agree."""
    n = iter(range(1 << 30)); return EMPTY.sub(lambda m: 'union%s{ char f4_empty%d;%s}%s' % (m[1], next(n), m[2], m[3]), text)

def build(u, out):
    """build_() of the file, with closures() added where it has some."""
    src = SRC / u['source']; text = src.read_text(errors='surrogateescape'); new = closures(u, unions(text))
    if u.get('want'): new = wanted(new, u['want'])
    if new == text: return build_(u, out, src)
    t = src.with_name('%s.f4c%d%s' % (src.stem[:80], os.getpid(), src.suffix)); t.write_text('#line 1 "%s"\n' % src.name + new, errors='surrogateescape')
    try: return build_(u, out, t)
    finally: t.unlink()

def build_(u, out, src):
    """[(addresses of the functions, object or None, log)]: the whole file, or, when that fails, each "// @f4 <address>" part by itself."""
    every = {int(f['address'], 16) for f in u['functions']}; good, log = cl(u, src, out)
    if not good: good, log = fixed(u, src, out, ['-I', str(src.parent)], log)
    if good: return [(every, out, '')]
    text = src.read_text(errors='surrogateescape'); at = [m.start() for m in re.finditer(r'^// @f4 0x', text, re.M)]
    if len(at) < 2: return [(every, None, log)]
    r = []; left = set(every)
    for i, (b, e) in enumerate(zip(at, at[1:] + [len(text)])):
        mine = {int(x, 16) for x in re.findall(r'^// @f4 (0x[0-9a-f]+)', text[b:e], re.M)} & every; left -= mine
        part = out.with_suffix('.%d%s' % (i, src.suffix)); o = out.with_suffix('.%d.o' % i)
        part.write_text(text[:at[0]] + '#line %d "%s"\n' % (text.count('\n', 0, b) + 1, src) + text[b:e], errors='surrogateescape')
        ok, lg = cl(u, part, o, ['-I', str(src.parent)])
        if not ok: ok, lg = fixed(u, part, o, ['-I', str(src.parent)], lg)
        part.unlink(); r.append((mine, o if ok else None, lg))
    if left: r.append((left, None, 'no marker'))
    return r

if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--every', type=int, default=1); p.add_argument('--offset', type=int, default=0); p.add_argument('--jobs', type=int, default=6)
    p.add_argument('--only', default=''); p.add_argument('--obj'); p.add_argument('--show', type=int, default=30); a = p.parse_args()
    us = [u for u in units() if a.only in u['source']][a.offset::a.every]; errs = collections.Counter(); ex = {}; ok = fn = fok = 0; t = Path(a.obj or tempfile.mkdtemp()); t.mkdir(exist_ok=True, parents=True)
    bad = []
    with ThreadPoolExecutor(a.jobs) as pool:
        for u, parts in zip(us, pool.map(lambda u: build(u, t / (Path(u['source']).stem + '.o')), us)):
            fn += len(u['functions']); ok += len(parts) == 1 and parts[0][1] is not None
            for mine, o, log in parts:
                if o: fok += len(mine); continue
                bad.append(u['source'] + ' ' + ' '.join('%#x' % x for x in sorted(mine))); m = re.search(r'^(.*?):(\d+):\d+: (?:fatal )?error: (.*)$', log, re.M); k = re.sub(r"'[^']*'", "'…'", m[3]) if m else log[:150]
                errs[k] += len(mine); ex.setdefault(k, (m[0] if m else log[:300], u['source']))
    print('%d of %d files compile whole (%d of %d functions)' % (ok, len(us), fok, fn))
    for k, n in errs.most_common(a.show): print('%4d  %s\n        %s   [%s]' % (n, k, ex[k][0][:260].replace(str(FO4) + '/', ''), ex[k][1]))
    (HERE / 'out/failed.txt').write_text('\n'.join(bad))
