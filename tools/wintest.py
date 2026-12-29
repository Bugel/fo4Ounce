#!/usr/bin/env python3
"""wintest.py <tests/x.c[pp]> <output program> [more ELF objects]: compile a Windows program for Windows ARM64 with the 2012 headers (so that it calls everything,
variadic functions too, exactly as the game's ARM code does), turn it into ELF and link it with src/ for the PC (qemu). The same file compiled for x64 and run
with the real msvcr110.dll gives the text to compare with (tests/run.sh)."""
import json, subprocess, sys, os, re, collections
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm, build, have
H = arm.HERE; R = H / 'host/root/usr'; LIBC = ('strlen', 'strcpy', 'strcat', 'strcspn', 'memcpy', 'memset', 'memmove', 'memcmp'); safe = lambda n: n.replace('@', '.').replace('?', '$')
def convert(obj, exported, e=None, notes=None):
    """COFF -> ELF: only the names in exported (a dict to the symbol, or a function giving one or None) become global; returns (Elf, {name: symbol})."""
    build.ALL = set(); build.EVERY = {}; e = e or build.Elf(); notes = notes if notes is not None else collections.defaultdict(collections.Counter)
    c = build.Coff(Path(obj).read_bytes()); pick = exported if callable(exported) else exported.get; fs = []; to = {}
    for i, (nm, v, sec, cl, ax, ty) in c.syms.items():
        if sec > 0 and cl == 2 and nm not in to and pick(nm): to[nm] = pick(nm); fs.append(dict(symbol=nm, address=hex(0x1f4000000 + len(fs))))
    names = {'f_%x' % int(f['address'], 16): to[f['symbol']] for f in fs}; build.convert(dict(functions=fs, symbols={}), obj, e, notes)
    for s in e.sym: s[0] = names.get(s[0], s[0])
    e.names = {s[0]: i for i, s in enumerate(e.sym)}; return e, to, notes
def flags(src): u = dict(flags=['/TC'] if src.suffix == '.c' else ['/EHsc'], source=src.name, compiler='vs2012'); return u
def host(args, **k): return ['clang', '--target=aarch64-linux-gnu', '-O2', '-g1', '-w', '-ffp-contract=off', '-Idxvk/include/native/windows', '-Idxvk/include/native/directx', '-isystem', str(R / 'aarch64-linux-gnu/include'), *args]
def main():
    src = Path(sys.argv[1]).resolve(); out = Path(sys.argv[2]).resolve(); out.parent.mkdir(parents=True, exist_ok=True); t = str(out) + '.tmp'; more = sys.argv[3:]
    linux = '#include "../src/' in src.read_text(); notes = {}; need = set()   # such a test calls src/ directly
    if linux: subprocess.run(host(['-c', str(src), '-o', t + '.o']), check=True)
    else:
        ok, log = arm.cl(flags(src), src, Path(t + '.obj'), ['-D_CRT_SECURE_NO_WARNINGS', '-fno-builtin'])
        if not ok: sys.exit(log)
        e, _, notes = convert(t + '.obj', {'main': 'win_main'}); need = {s[0] for s in e.sym if s[1] == 0} - {'f4_image'}
        W = have.written(more=[H / 'tests/host.c'])
        for s in e.sym:   # what it calls directly goes to ours by name: the C library's own functions of that name stay as they are
            if s[1] == 0 and s[0] in W and s[0] not in ('strlen', 'strcpy', 'strcat', 'memcpy', 'memset', 'memmove', 'memcmp'): need.discard(s[0]); s[0] = W[s[0]]
            s[0] = safe(s[0])
        e.write(t + '.o')
    W = have.written(more=[H / 'tests/host.c'])
    for o in more:
        j = Path(o).with_suffix('.json')
        if j.exists(): d = json.loads(j.read_text()); W.update(d.get('cxx', {})); need |= set(d['need'])
    lib = set((H / 'gen/libc_host.txt').read_text().split()); missing = []; s = ['.data', '.balign 8']; text = ['.text']; ro = ['.section .rodata']; q = lambda n: '"%s"' % safe(n)
    if '__chkstk' in need: need.discard('__chkstk'); text.append('.globl __chkstk\n__chkstk: ret')
    for n in sorted(need):
        if n in ('f4_image', '__emutls_get_address') or n.startswith(('__emutls_v.', 'w_', 'f4_')) or n in LIBC: continue
        nm = n[6:] if n.startswith('__imp_') else n; to = W.get(nm) or {'wcslen': 'f4wlen', 'wcscmp': 'f4wcmp'}.get(nm)
        if nm in ('strlen', 'strcpy', 'strcat', 'memcpy', 'memset', 'memmove', 'memcmp') and (n == nm or not to): to = nm   # never over the C library's own
        if not to:
            i = len(missing); missing.append(nm); to = '.Lm%d' % i; text.append('.Lm%d: adrp x16, .Ln%d\n add x16, x16, :lo12:.Ln%d\n b f4_missing_import' % (i, i, i)); ro.append('.Ln%d: .asciz %s' % (i, json.dumps(nm)))
        if n.startswith('__imp_'): s.append('.globl %s\n%s: .quad %s' % (q(n), q(n), q(to) if to[0] != '.' else to))
        elif to != n: text.append('.globl %s\n.type %s, %%function\n%s: b %s' % (q(n), q(n), q(n), q(to) if to[0] != '.' else to))
    Path(t + '.S').write_text('\n'.join(s + text + ro) + '\n.section .note.GNU-stack,"",%progbits\n')
    if missing: print('not written:', ' '.join(missing))
    if notes.get('relocation') or notes.get('dropped'): print('left out:', dict(notes['relocation']), dict(notes['dropped']))
    objs = []; jobs = []
    for f in sorted((H / 'src').glob('f4_*.c')) + [H / 'tests/host.c', Path(t + '.S')]:
        if f.name in ('f4_image.c', 'f4_test.c') or f.name.startswith('f4_fixes'): continue   # they need the game
        o = '%s.%s.o' % (t, f.name); objs.append(o); jobs.append(subprocess.Popen(host(['-c', str(f), '-o', o])))
    if any(j.wait() for j in jobs): sys.exit(1)
    L = R / 'aarch64-linux-gnu/lib'; G = next((R / 'lib/gcc-cross/aarch64-linux-gnu').iterdir())
    subprocess.run(['ld.lld-19', '-z', 'muldefs', '-static', '-o', str(out), L / 'crt1.o', L / 'crti.o', G / 'crtbeginT.o', *objs, t + '.o', *more, '--start-group', L / 'libc.a', L / 'libm-2.41.a', L / 'libmvec.a', G / 'libgcc.a', G / 'libgcc_eh.a', '--end-group', G / 'crtend.o', L / 'crtn.o'], check=True)
    for f in out.parent.glob(out.name + '.tmp*'): f.unlink()
if __name__ == '__main__': main()
