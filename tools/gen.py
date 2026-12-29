#!/usr/bin/env python3
"""gen.py [--tests]: write gen/probes.h, gen/table.S (every function of the game and its ARM code), gen/stubs.S (what is not built yet stops with its
name). With --tests gen/sigs.txt: the functions whose arguments the test can make up, from their C++ names."""
import json, re, subprocess, sys, os
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm, have as have_
def safe(n): return n.replace('@', '.').replace('?', '$')
GEN = arm.HERE / 'gen'; BASE = 0x140000000
def probes():
    s = json.loads((arm.DEC / 'build/image_check.json').read_text())
    return '#define F4_PROBES_NEEDED %d\nstatic const struct { uint32_t rva, size; uint8_t sha[32]; } f4_probes[] = {\n%s};\n' % (s['need'], ''.join('{%#x, %d, {%s}},\n' % (int(p['address'], 16) - BASE, p['size'], ','.join('0x' + p['sha256'][i:i + 2] for i in range(0, 64, 2))) for p in s['probes']))
def tests():
    us = arm.units(); fs = [(int(f['address'], 16), f['symbol']) for u in us for f in u['functions'] if f['symbol'].startswith('?')]
    r = subprocess.run(['llvm-undname'], input='\n'.join(n for _, n in fs) + '\n', capture_output=True, text=True).stdout.split('\n'); names = {}; it = iter([x for x in r if x])
    for a in it: names[a] = next(it, '')
    INT = {'int': 'i', 'unsigned int': 'i', 'long': 'i', 'unsigned long': 'i', '__int64': 'q', 'unsigned __int64': 'q', 'short': 'h', 'unsigned short': 'h', 'wchar_t': 'h', 'char': 'b', 'signed char': 'b', 'unsigned char': 'b', 'bool': 'b'}; out = []
    def kind(t):
        t = re.sub(r'\b(const|volatile|__ptr64|__restrict)\b', '', t).strip(); t = re.sub(r'\s+', ' ', t)
        if '(' in t: return 'p' if '(__cdecl *' in t else None
        if t.endswith('*') or t.endswith('&'): return 'p'
        if t.startswith('enum '): return 'i'
        return {'float': 'f', 'double': 'd', 'void': 'v'}.get(t) or INT.get(t)
    for a, n in fs:
        d = names.get(n, ''); m = re.match(r'(?:(?:public|private|protected): )?((?:static|virtual) )*(.*?)\s?__cdecl (.*)$', d)
        if not m or not re.search(r'\)( const)?( volatile)?$', d): continue
        body = m[3]; e = body.rfind(')'); dep = 0
        for i in range(e, -1, -1):
            dep += (body[i] == ')') - (body[i] == '(')
            if dep == 0: break
        args, dep, cur = [], 0, ''
        for ch in body[i + 1:e]:
            dep += (ch in '<([') - (ch in '>)]')
            if ch == ',' and dep == 0: args.append(cur); cur = ''
            else: cur += ch
        args.append(cur); ret = kind(m[2]) if m[2] else 'v'
        k = [] if args == ['void'] else [kind(x) for x in args]
        if ': ' in d[:12] and 'static ' not in d[:20]: k = ['p'] + k
        if ret and len(k) <= 4 and all(k) and 'v' not in k: out.append('%x %s>%s' % (a - BASE, ''.join('i' if x in 'iqhb' else x for x in k), ret))
    (GEN / 'sigs.txt').write_text('\n'.join(out) + '\n'); print(len(out), 'functions to test of', sum(len(u['functions']) for u in us))
def tables(only=None):
    have, need, back = set(), set(), set(); idle, busy = set(), set()
    for p in sorted(Path(os.environ.get('F4_ELF', arm.HERE / 'out/elf')).glob('*.json')):
        d = json.loads(p.read_text()); have |= {int(x, 16) for x in d['have']}; need |= set(d['need']); idle |= set(d.get('notes', {}).get('passing', ())); busy |= set(d.get('notes', {}).get('direct', ())); back |= {int(x, 16) for x in d.get('back', [])}
    N = json.loads((GEN / 'names.json').read_text()); text_ = {int(f['address'], 16) for u in arm.units() for f in u['functions']}; ld = []; need -= set(N['got']) | set(N['bad'])
    IM = json.loads((GEN / 'imports.json').read_text()); jumps = {r + BASE: t for r, t in IM['jumps']}; small = {r + BASE: k for r, k in IM['small']}; small.update({r + BASE: k for r, k in IM.get('spare', []) if r + BASE not in have})   # spare: imports.py
    exact = {r + BASE: k for r, k in IM.get('exact', [])}; small.update(exact)
    for n, a in N['got'].items():
        if a in text_ or a in jumps or a in small: need.add('f_%x' % a); ld.append('"%s" = f_%x;' % (safe(n), a))
        else: ld.append('"%s" = f4_image + %#x;' % (safe(n), a - BASE))
    ld += ['"%s" = f4_image;' % safe(n) for n in N['bad']]; (GEN / 'names.ld').write_text('\n'.join(ld) + '\n'); have -= back
    have |= set(small)
    done_ = have_.written(os.environ.get('F4_ELF', arm.HERE / 'out/elf'))
    key = lambda d, n: '%s_%s' % (d.split('.')[0], n[1:]) if n[0] == '#' else n[1:n.index('@')] if n.startswith('?GFSDK') else n   # by number: w_ws2_32_23
    L = [(r, done_[key(d, n)]) for r, d, n in IM['imports'] if key(d, n) in done_]
    (GEN / 'imports.c').write_text('#include "../src/f4_win.h"\n' + ''.join('extern char %s[] __attribute__((weak));\n' % n for n in sorted({n for _, n in L})) + 'const f4_import f4_imports[] = {\n' + ''.join('{%#x, %s},\n' % x for x in L) + '{0, 0}};\nconst uint32_t f4_import_count = %d;\n' % len(L)); print(len(L), 'of', len(IM['imports']), 'system functions written')
    every = sorted({int(f['address'], 16) for u in arm.units() for f in u['functions']}); miss = [a for a in every if a not in have]
    s = ['.section .rodata', '.balign 8', '.globl f4_functions, f4_function_count, f4_missing_count, f4_listed_count, f4_import_stubs, f4_import_stub_count', 'f4_function_count: .long %d' % (len(every) + len(jumps) + len(small)), 'f4_listed_count: .long %d' % len(every), 'f4_import_stub_count: .long %d' % len(IM['imports']), 'f4_missing_count: .long %d' % len(miss), 'f4_functions:']
    s += ['.long %#x\n.long %s' % (a - BASE, 'f_%x - .' % a if a in have or a in jumps or a in small else '0') for a in sorted(set(every) | set(jumps) | set(small))]
    s += ['f4_import_stubs:'] + ['.long %#x, .Li%d - .Lb%d\n.Lb%d:' % (r, i, i, i) for i, (r, d, n) in enumerate(IM['imports'])]
    code = ['.text', '.balign 4'] + ['.Li%d: adrp x16, .Lin%d\n add x16, x16, :lo12:.Lin%d\n b f4_missing_import' % (i, i, i) for i in range(len(IM['imports']))]
    code += ['.globl f_%x\nf_%x: adrp x16, f4_image + %#x\n ldr x16, [x16, :lo12:f4_image + %#x]\n br x16' % (a, a, t, t) for a, t in jumps.items()]
    code += ['.globl f_%x\nf_%x: %s%s' % (a, a, '\n '.join(c), '\n b f_%x' % (t + BASE) if t else '') for a, (c, t) in small.items()]
    need |= {'f_%x' % (t + BASE) for c, t in small.values() if t}; need -= {'f_%x' % a for a in list(jumps) + list(small)}
    tail = ['.section .rodata'] + ['.Lin%d: .asciz %s' % (i, json.dumps(d + ' ' + n)) for i, (r, d, n) in enumerate(IM['imports'])]
    text = ['.text', '.balign 4']; data = ['.section .data', '.balign 8']; ro = ['.section .rodata']; ext = []
    for n in sorted(need):
        if n == 'f4_image': continue
        if re.match(r'f_14[0-9a-f]{7}$', n):
            r = int(n[2:], 16) - BASE
            if r + BASE not in have and r + BASE not in back: text.append('.globl %s\n%s: movz w16, #%d\n movk w16, #%d, lsl #16\n b f4_missing_entry' % (n, n, r & 0xffff, r >> 16))
        else: ext.append(n)
    (GEN / 'table.S').write_text('\n'.join(s + code + tail) + '\n.section .note.GNU-stack,"",%progbits\n')
    W = GEN / 'passing.json'; nothing = json.loads(W.read_text()) if W.exists() else {}   # tools/homes_passing.py: 0 = the original does nothing there
    q = lambda n: '"%s"' % safe(n)
    libc = set((GEN / 'libc_host.txt').read_text().split()) & set((GEN / 'libc_switch.txt').read_text().split()); done = {'__emutls_get_address'} | libc | set(re.findall(r'^\w[\w ]*?\*?(\w+)\(', (arm.HERE / 'src/f4_msvc.c').read_text(), re.M)); print('from the C library:', ' '.join(sorted({n[6:] if n.startswith('__imp_') else n for n in ext} & libc)))
    for i, n in enumerate(ext):   # a weak stub: the C library or our own runtime wins when it has the name
        nm = n[6:] if n.startswith('__imp_') else n
        if nm not in done:
            if nm in done_: done.add(nm); text.append('.weak %s\n%s: b %s' % (q(nm), q(nm), done_[nm]))
        if nm not in done:
            if n in idle and n not in busy and (n.startswith(('??1', '??_D')) or nothing.get(n) == 0): done.add(nm); text.append('.weak %s\n.type %s, %%function\n%s: ret' % (q(nm), q(nm), q(nm))); continue   # a destructor clang calls only while an exception passes, and the original not at all
            done.add(nm); ro.append('.Ln%d: .asciz %s' % (i, json.dumps(nm))); text.append('.weak %s\n.type %s, %%function\n%s: adrp x16, .Ln%d\n add x16, x16, :lo12:.Ln%d\n b f4_missing_import' % (q(nm), q(nm), q(nm), i, i))
        if n.startswith('__imp_'): data.append('.globl %s\n%s: .quad %s' % (q(n), q(n), q({'wcslen': 'f4wlen', 'wcscmp': 'f4wcmp'}.get(nm) or done_.get(nm) or nm)))
    (GEN / 'stubs.S').write_text('\n'.join(text + ro + data) + '\n.section .note.GNU-stack,"",%progbits\n'); (GEN / 'externs.txt').write_text('\n'.join(ext))
    print(len(every), 'functions,', len(have & set(every)), 'built for ARM,', len(miss), 'missing,', len(ext), 'other names')
GEN.mkdir(exist_ok=True); (GEN / 'probes.h').write_text(probes())
if '--tests' in sys.argv: tests()
else: tables()
