"""states.py: for arm.cl. A state that a thread claims with a locked instruction and announces with a plain store (CellLoaderTask::Run: [task+0x58] = 2, "done"): on x86 everything written before is
visible to who sees the state, on ARM only with a barrier. gen/states.json has these functions of the original and the numbers they store (tools/tri/plainrel.py); a barrier goes before each such store."""
import json, re
from pathlib import Path
from faithful import DEF
S = None; n = [0]
def states(t, names):
    global S
    if S is None: f = Path(__file__).resolve().parent.parent / 'gen/states.json'; S = {int(a, 16): set(v) for a, v in json.loads(f.read_text()).items()} if f.exists() else {}
    if not S: return t
    nm = lambda x: names(re.sub(r'\\([0-9A-F]{2})', lambda k: chr(int(k[1], 16)), x).lstrip('\1'))
    def one(f):
        m = DEF.match(f[0]); v = S.get(nm(m[3] or m[4])) if m else None
        if not v: return f[0]
        own = set(re.findall(r'^\s*(%[\w.]+) = alloca ', f[0], re.M))
        def st(k):
            if int(k[3]) & 0xffffffffffffffff not in v and int(k[3]) & 0xffffffff not in v or k[4] in own: return k[0]
            n[0] += 1; return '%sfence release\n%s' % (k[1], k[0])
        return re.sub(r'^(\s*)store (i32|i64|i8) (-?\d+), ptr ([^,\n]+),[^\n]*$', st, f[0], flags=re.M)
    return re.sub(r'^define .*?^}', one, t, flags=re.M | re.S)
