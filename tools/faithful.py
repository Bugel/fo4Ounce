"""faithful(text, names): arguments and results that f4_decomp's prototypes leave out, put back in clang's intermediate form. On x86 an argument that is not
named still arrives, because its register is untouched; here it is passed on by name. What is needed comes from the original's code (regs.py)."""
import re, pickle
from collections import Counter
from pathlib import Path
T = None; note = Counter(); OPEN = []; X = None
def table():
    global T
    if T is None: T = pickle.load(open(Path(__file__).resolve().parent.parent / 'gen/regs.pickle', 'rb'))
    return T
def extra():
    """results.py: void functions that give the result of their last call, also one through a pointer, or a float"""
    global X
    if X is None:
        p = Path(__file__).resolve().parent.parent / 'gen/results.pickle'; X = pickle.load(open(p, 'rb')) if p.exists() else dict(rax=set(), xmm0=set(), raxall=set(), xmm0all=set())
    return X
NAME = r'@(?:"((?:[^"\\]|\\.)*)"|([\w.$]+))\('
DEF = re.compile(r'^define (?P<a>[^@\n]*?)(?P<r>\S+|\{[^}\n]*\}|<[^>\n]*>|\[[^\]\n]*\]) ' + NAME); CALL = re.compile(r'^(\s*)(%\S+ = )?((?:tail |notail )?(?:call|invoke) (?:(?:fast|nnan|ninf|nsz|contract) )*(?:(?:noundef|zeroext|signext|nonnull|noalias|inreg|align \d+|dereferenceable(?:_or_null)?\(\d+\)) )*)(\S+|\{[^}\n]*\}|<[^>\n]*>|\[[^\]\n]*\]) ' + NAME)
ICALL = re.compile(CALL.pattern[:CALL.pattern.index('@(?:')] + r'(%[\w.]+)\(')   # through a pointer
def split(s, i):
    """The arguments from the bracket that opened before i: (their list, place of the closing bracket)"""
    r, d, b, q = [], 0, i, False
    for j in range(i, len(s)):
        c = s[j]
        if c == '"': q = not q
        elif q: continue
        elif c in '([{<': d += 1
        elif c == ')' and not d: r.append(s[b:j].strip()); return [x for x in r if x], j
        elif c in ')]}>': d -= 1
        elif c == ',' and not d: r.append(s[b:j].strip()); b = j + 1
    return None, 0
def value(p):   # "ptr noundef align 8 %0" -> "ptr %0", with what says how a small number is widened
    m = re.match(r'(\S+)((?: \S+(?:\([^)]*\))?)*?) (%\S+)$', p)
    return '%s %s%s' % (m[1], 'zeroext ' if ' zeroext' in m[2] else 'signext ' if ' signext' in m[2] else '', m[3]) if m else None
def count(need): return max((i + 1 for i in range(4) if need & 17 << i), default=0)
WAIT = {}
def keep(l, F, out):
    """the call l with what it gives stored as the function's result (F[2]: i64 or double); False when nothing was done"""
    m = ICALL.match(l) or CALL.match(l)
    if not m or 'sret(' in l: return False
    note['.'] += 1; r = m[2]; ty = m[4]
    if r and F[2] == 'i64' and ty in ('i32', 'i16', 'i8', 'i1'):   # the original hands on all of rax: a declared `bool' or `int' may be a pointer (141098250 gives a part of the request it is asked for: cut to 32 bits, the first fight crashed)
        w = '%%f4w.%d' % note['.']; out.append(m[1] + w + ' = ' + re.sub(r'(?:zeroext|signext) ', '', m[3]) + 'i64' + l[m.end(4):]); note['whole registers handed on'] += 1
        if 'invoke' in m[3]: note['results of an invoke'] += 1; out = []; WAIT['next'] = out
        out.append('  store i64 %s, ptr %%f4ret, align 8' % w)
        if ty == 'i1': out.append('  %%f4t.%d = trunc i64 %s to i8' % (note['.'], w)); out.append('  %sicmp ne i8 %%f4t.%d, 0' % (r, note['.']))
        else: out.append('  %strunc i64 %s to %s' % (r, w, ty))
        return True
    if ty == 'void': r = '%%f4c.%d = ' % note['.']; ty = F[2]; l = m[1] + r + m[3] + ty + l[m.end(4):]
    out.append(l)
    if not r: return True
    if 'invoke' in m[3]: note['results of an invoke'] += 1; out = []; WAIT['next'] = out   # clean-up for exceptions around it: the result is there in the block where it goes on (140422040)
    if F[2] == 'double':
        if ty in ('float', 'double'): out.append('  store %s %s, ptr %%f4ret, align 8' % (ty, r[:-3]))
    elif ty in ('i64', 'ptr'): out.append('  store %s %s, ptr %%f4ret, align 8' % (ty, r[:-3]))
    elif ty in ('i32', 'i16', 'i8', 'i1'): out.append('  %%f4z.%d = zext %s %s to i64' % (note['.'], ty, r[:-3])); out.append('  store i64 %%f4z.%d, ptr %%f4ret, align 8' % note['.'])
    return True
def addresses(text):
    """An address given as a small number, `f(list, item, (uint8_t)(&local))', is a whole register in the original (140c6dc70: lea r8,[rsp+0x38]): it goes on whole. Who really wants
    a byte reads one. Found by the widths in callkinds.py: 6 calls."""
    if not re.search(r' = ptrtoint ptr \S+ to i(?:8|16|32)\b| = trunc i64 ', text): return text
    out = []; P = {}
    for l in text.split('\n'):
        if l.startswith('define '): P = {}
        m = re.match(r'\s*(%\S+) = ptrtoint ptr (\S+) to i(?:8|16|32|64)$', l) or re.match(r'\s*(%\S+) = trunc i(?:64|32|16) (%\S+) to i(?:8|16|32)$', l)
        if m:
            q = m[2] if 'ptrtoint' in l else P.get(m[2])
            if q: P[m[1]] = q
        elif P and ('call ' in l or 'invoke ' in l) and 'llvm.' not in l:
            m = CALL.match(l) or ICALL.match(l)
            if m:
                a, e = split(l, m.end())
                if a:
                    b = ['ptr ' + P[x.split()[-1]] if re.match(r'i(?:8|16|32) ', x) and x.split()[-1] in P else x for x in a]
                    if b != a: note['addresses given whole'] += sum(x != y for x, y in zip(a, b)); l = l[:m.end()] + ', '.join(b) + l[e:]
        out.append(l)
    return '\n'.join(out)
def helpers(text, where, t):
    """An inline helper (no address of its own) calls a game function and leaves out what the original only hands on: ActiveEffect(actor, item, effect) from the constructor of GuideEffect is written as a base
    `ActiveEffect()'. Not only constructors: BSSimpleList's FreeNode (1405a6300), IsSame (140a75060), IsBusy (140a62870), make_empty (142611d20) did the same, and all go through here. The helper gets these as parameters of its own; faithful() fills them in at the calls. Gives (text, {helper: [(place, kind, function)]})."""
    need = t['need']; sure = t.get('sure', {}); fn = {}; cur = None; order = text.split('\n')
    for j, l in enumerate(order):
        if l.startswith('define '): m = DEF.match(l); cur = (m[3] or m[4]) if m else None; fn[cur] = [j, where(m[3] or m[4]) if m else 0, []]
        elif l == '}': cur = None
        elif cur and ('call ' in l or 'invoke ' in l):
            m = CALL.match(l)
            if m and '(' not in m[4] and 'llvm.' not in (m[5] or m[6] or ''): fn[cur][2].append((j, m[5] or m[6], m))
    own = {h for h, v in fn.items() if h and not v[1] and 'sret(' not in order[v[0]] and '...' not in order[v[0]]}; add = {}
    for h in own:
        for j, n, m in fn[h][2]:
            g = where(n) if n not in fn or fn[n][1] else None; as_, e = split(order[j], m.end())
            if not g or as_ is None or 'sret(' in order[j]: continue
            w = sure.get(g, need.get(g, 0)); q = [(i, 'double' if w & 16 << i and not w & 1 << i else 'i64', g) for i in range(len(as_), 4) if w & 17 << i]
            if q: add.setdefault(h, {}).update({(i, g): k for i, k, _ in q})
    todo = list(add)
    while todo:   # a helper inside a helper
        h = todo.pop()
        for c in own:
            if any(n == h for _, n, _ in fn[c][2]) and not set(add[h]) <= set(add.get(c, {})): add.setdefault(c, {}).update(add[h]); todo.append(c)
    if not add: return text, {}
    # only where every function that uses the helper is one of the game's, and hands the thing on untouched in the original
    calls = t['calls']; H = {}
    def tops(h, seen):
        if h in seen: return set()
        seen.add(h); r = set()
        for c, v in fn.items():
            if any(n == h for _, n, _ in v[2]): r |= {v[1]} if v[1] else tops(c, seen)
        return r
    for h, w in add.items():
        T = tops(h, set()); q = sorted((i, g, k) for (i, g), k in w.items() if T and all(calls.get(f, {}).get(g, 0) & 17 << i for f in T))
        if q: H[h] = q
    p = lambda i, g: '%%f4h.%x.%d' % (g, i)
    for h, q in H.items():
        j = fn[h][0]; l = order[j]; m = DEF.match(l); ps, e = split(l, m.end()); l = l[:e] + ', ' * bool(ps) + ', '.join('%s %s' % (k, p(i, g)) for i, g, k in q) + l[e:]
        order[j] = re.sub(r' comdat(?:\([^)]*\))?(?= )', '', re.sub(r'^define (?:linkonce_odr |weak_odr |internal )?(?:dso_local )?', 'define internal ', l)); note['helpers with more parameters'] += 1
        for j, n, m in fn[h][2]:
            l = order[j]; as_, e = split(l, m.end())
            if n in H: ex = ['%s %s' % (k, p(i, g)) if (i, g, k) in q else k + ' undef' for i, g, k in H[n]]
            else:
                w = {i: k for i, g, k in q if g == where(n)} if n not in fn or fn[n][1] else {}
                if not w or min(w) < len(as_): continue
                ex = ['%s %s' % (w[i], p(i, where(n))) if i in w else 'i64 undef' for i in range(len(as_), max(w) + 1)]
            order[j] = l[:e] + ', ' * bool(as_) + ', '.join(ex) + l[e:]
    return '\n'.join(order), H
def faithful(text, names):
    t = table(); xr = extra(); need, calls, want, ends = t['need'], t['calls'], t['want'], t['ends']; icall = t['icall']; sure = t.get('sure', {}); out = []; F = None
    def where(m): n = (m[1] or m[2]); return names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), n).lstrip('\1'))
    WAIT.clear(); text = addresses(text); text, H = helpers(text, lambda n: names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), n).lstrip('\1')), t)
    for l in text.split('\n'):
        if WAIT:
            m = re.match(r'\s*to label %([\w.]+) unwind', l) if 'next' in WAIT else None
            if m: WAIT[m[1]] = WAIT.pop('next')
            m = re.match(r'([\w.]+):', l)
            if m and m[1] in WAIT: out.append(l); out += WAIT.pop(m[1]); continue
        if l.startswith('define '):
            m = DEF.match(l); F = None; WAIT.clear()
            if m:
                a = names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), m[3] or m[4]).lstrip('\1')); ps, e = split(l, m.end())
                if a and ps is not None and '...' not in ps:
                    n = need.get(a, 0); k = len(ps); add = ['%s %%f4a.%d' % ('double' if n & 16 << i and not n & 1 << i else 'i64', i) for i in range(k, count(n))]
                    if add: note['parameters'] += 1
                    F = [a, ps + add, m['r'] == 'void' and 'sret(' not in l and ('double' if a in xr['xmm0'] else 'i64' if a in xr['rax'] or a in want and any(type(x) is int for x in ends[a]) else False)]
                    l = l[:e] + ', ' * bool(ps and add) + ', '.join(add) + l[e:]
                    if F[2]: note['results'] += 1; q = l.index(' void @'); l = l[:q] + ' %s @' % F[2] + l[q + 7:]
                    out.append(l)
                    if F[2]:
                        v = value(F[1][0]) if F[1] and F[2] == 'i64' else None; out.append('  %f4ret = alloca i64, align 8'); out.append('  store %s, ptr %%f4ret, align 8' % (v.replace('zeroext ', '').replace('signext ', '') if v and v.split()[0] in ('ptr', 'i64') else 'i64 0'))
                    continue
        elif F and l == '}': F = None
        elif F and F[2] and re.match(r'\s*ret void', l):
            note['.'] += 1; out.append('  %%f4r.%d = load %s, ptr %%f4ret, align 8' % (note['.'], F[2])); l = '  ret %s %%f4r.%d' % (F[2], note['.'])
        elif F and ('call ' in l or 'invoke ' in l) and (icall.get(F[0]) or F[2] and (F[0] in xr['rax'] or F[2] == 'double')) and ICALL.match(l) and 'sret(' not in l:   # hand on what the original had not touched
            m = ICALL.match(l); as_, e = split(l, m.end()); n = icall.get(F[0], 0); add = []
            if as_ is not None:
                for i in range(len(as_), min(count(n), len(F[1]))):
                    v = value(F[1][i]) if n & 1 << i else 'i64 undef'
                    if v is None: break
                    add.append(v)
                if add: note['through a pointer'] += 1; l = l[:e] + ', ' * bool(as_) + ', '.join(add) + l[e:]
            if F[2] and (F[0] in xr['rax'] or F[2] == 'double') and keep(l, F, out): continue
        elif F and ('call ' in l or 'invoke ' in l):
            m = CALL.match(l)
            if m and '(' not in m[4] and 'llvm.' not in (m[5] or m[6] or ''):
                h = H.get(m[5] or m[6])
                if h:
                    as_, e = split(l, m.end()); ex = []
                    for i, g, k in h:
                        v = value(F[1][i]) if i < len(F[1]) else None; ty = v.split()[0] if v else ''
                        if v and ty != k:   # the helper takes a whole register
                            note['.'] += 1; r = '%%f4h.%d' % note['.']; o = {'ptr': 'ptrtoint', 'float': 'fpext'}.get(ty) or ('sext' if ' signext ' in v else 'zext'); v = '%s %s' % (k, r) if (ty in ('float', 'double')) == (k == 'double') else None
                            if v: out.append('  %s = %s %s %s to %s' % (r, o, ty, value(F[1][i]).split()[-1], k))
                        ex.append(v or k + ' undef')
                    l = l[:e] + ', ' * bool(as_) + ', '.join(ex) + l[e:]; out.append(l); note['through a helper'] += 1; continue
                g = names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), m[5] or m[6]).lstrip('\1')); as_, e = split(l, m.end())
                if g and as_ is not None:
                    n = need.get(g, 0); s_ = sure.get(g, n); k = len(as_); live = calls.get(F[0], {}).get(g, 0)
                    for i in range(min(k, 4)):   # on x64 the place decides the register: f4_decomp writes 0.0f where a pointer just stays in rcx (142265ec0), here all after it would shift
                        fl = bool(re.match(r'(?:float|double)\b', as_[i])); own = value(F[1][i]) if i < len(F[1]) else None; ofl = bool(own and re.match(r'(?:float|double)\b', own))
                        if fl and n & 1 << i and not n & 16 << i and not s_ & 1 << i: note['a float stays, the whole number was only a guess'] += 1; continue   # hknpVehicleInstance::updateWheels(float)
                        if fl and n & 1 << i and not n & 16 << i or not fl and n & 16 << i and not n & 1 << i:
                            if own and ofl != fl and live & (1 if fl else 16) << i: as_[i] = own; note['another kind of register'] += 1
                            elif fl: as_[i] = 'i64 0'; note['another kind, not known where from'] += 1
                            elif as_[i] == own: continue   # handed on in the same register, whatever it is called
                            else: note['a float is wanted, a number given'] += 1; OPEN.append((F[0], g, i)); continue
                            l = l[:m.end()] + ', '.join(as_) + l[e:]; as_, e = split(l, m.end())
                    if count(n) > k:
                        live = calls.get(F[0], {}).get(g); add = []
                        for i in range(k, count(n)):
                            v = value(F[1][i]) if i < len(F[1]) else None
                            if v is None or live is None or not live & 17 << i:
                                if n & 17 << i: note['not known where from'] += 1
                                v = 'i64 undef' if not n & 16 << i or n & 1 << i else 'double undef'   # whatever the register holds, as in the original
                            add.append(v)
                        note['arguments'] += 1; l = l[:e] + ', ' * bool(as_) + ', '.join(add) + l[e:]
                    if F[2] and (g in xr['xmm0all'] if F[2] == 'double' else g in ends or g in xr['raxall'] or g in ends.get(F[0], ())) and keep(l, F, out): continue
        out.append(l)
    return '\n'.join(out)

P = None
def places(text, names):
    """kinds.py: an argument that the function never reads gets the kind it has in the function's family (float or whole number), so that those behind it are where the callers put them"""
    global P
    if P is None: import json; f = Path(__file__).resolve().parent.parent / 'gen/kinds.json'; P = {int(a, 16): {int(i): k for i, k in v.items()} for a, v in json.loads(f.read_text()).items()} if f.exists() else {}
    if not P: return text
    nm = lambda n: names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), n).lstrip('\1')); out = []; gone = {}; other = lambda x, k: (x.split()[0] in ('float', 'double')) != (k in ('float', 'double'))   # a pointer and a number are one kind
    for l in text.split('\n'):
        if l.startswith('define '):
            gone = {}; m = DEF.match(l); k = P.get(nm(m[3] or m[4])) if m else None
            if k and 'sret(' not in l:
                a, e = split(l, m.end())
                for i, t in k.items():
                    if a and i < len(a) and other(a[i], t): gone[a[i].split()[-1]] = 1; a[i] = '%s %s' % (t, a[i].split()[-1]); note['an unread argument of another kind'] += 1
                if a: l = l[:m.end()] + ', '.join(a) + l[e:]
        elif gone:
            for v in gone: l = re.sub(r'\b(ptr|i\d+|float|double) (?:noundef )?%s(?![\w.])' % re.escape(v), lambda x: x[1] + (' null' if x[1] == 'ptr' else ' 0.0' if x[1] in ('float', 'double') else ' 0'), l)
        if 'call ' in l or 'invoke ' in l:
            m = CALL.match(l); k = P.get(nm(m[5] or m[6])) if m else None
            if k and 'sret(' not in l:
                a, e = split(l, m.end())
                if a: l = l[:m.end()] + ', '.join('%s undef' % k[i] if i in k and other(x, k[i]) else x for i, x in enumerate(a)) + l[e:]
        out.append(l)
    return '\n'.join(out)
