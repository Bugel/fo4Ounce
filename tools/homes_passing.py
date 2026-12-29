#!/usr/bin/env python3
"""homes_passing.py [elf dir]: for each name nothing provides that our code calls only while an exception passes, what the original does then: its own cleanup code
(unwind map of __CxxFrameHandler3) in the functions that use the name. Writes gen/passing.json {name: address of the game's function, or 0 for "the original has
no cleanup there"}, used by names.py and gen.py. Run it after a build and names.py/gen.py, then link again."""
import bisect, collections, glob, json, os, re, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm; sys.path.insert(0, str(arm.DEC / 'tools')); import build_and_match as bm
B = 0x140000000; safe = lambda n: n.replace('@', '.').replace('?', '$'); FREE = {0x140003110, 0x140021bd0, 0x14018b190, 0x141b3d920, 0x1465a34c0}   # give memory back
def main():
    elf = Path(sys.argv[1] if len(sys.argv) > 1 else arm.HERE / 'out/elf'); I = bm.Image(arm.FO4 / 'game/Fallout4.exe'); exe = str(arm.FO4 / 'game/Fallout4.exe'); memo = {}
    def funclets(a):
        if a not in I.unwind: return []
        ui = I.unwind[a][1]
        for _ in range(8):
            h = I.read(ui, 4); fl = h[0] >> 3; o = ui + 4 + 2 * ((h[2] + 1) & ~1)
            if not fl & 4: break
            ui = B + struct.unpack('<III', I.read(o, 12))[2]
        if not fl & 3: return []
        fi, = struct.unpack('<I', I.read(o + 4, 4)); m = I.read(B + fi, 12)
        if len(m) < 12 or struct.unpack('<I', m[:4])[0] >> 4 != 0x1993052: return []
        n, um = struct.unpack('<II', m[4:]); return sorted({B + ac for i in range(n) for ac in [struct.unpack('<I', I.read(B + um + 8 * i + 4, 4))[0]] if ac})
    def calls(g):
        if g not in memo:
            n = I.unwind.get(g, (48, 0))[0]; r = subprocess.run(['objdump', '-d', '-M', 'intel', '--no-show-raw-insn', '--start-address=%#x' % g, '--stop-address=%#x' % (g + n), exe], capture_output=True, text=True).stdout; memo[g] = c = []
            for l in r.split('\n'):
                m = re.search(r'\t(?:rex\.W )?(call|jmp|ret)\b(?:.*?0x0*(14[0-9a-f]{7}))?', l)
                if not m: continue
                if m[2] and not g <= int(m[2], 16) < g + n: c.append(int(m[2], 16))
                if m[1] != 'call' and g not in I.unwind: break
        return memo[g]
    text = (arm.HERE / 'gen/stubs.S').read_text(); gone = set(re.findall(r'^"([^"]+)": adrp x16, \.Ln', text, re.M)); pas = set(); direct = set()
    P = arm.HERE / 'gen/passing.json'; old = json.loads(P.read_text()) if P.exists() else {}
    for p in elf.glob('*.json'): n = json.loads(p.read_text())['notes']; pas |= set(n.get('passing', ())); direct |= set(n.get('direct', ()))
    want = {safe(n): n for n in pas - direct if safe(n) in gone or n in old}; par = collections.defaultdict(set)
    for p in elf.glob('*.o'):
        b = p.read_bytes(); sho, = struct.unpack_from('<Q', b, 40); sec = [struct.unpack_from('<IIQQQQIIQQ', b, sho + 64 * i) for i in range(10)]; sym = []
        for i in range(sec[8][5] // 24): n, inf, oth, sh, val, size = struct.unpack_from('<IBBHQQ', b, sec[8][4] + 24 * i); z = sec[9][4] + n; sym.append((b[z:b.index(0, z)].decode('latin-1'), sh, val))
        if not any(s[0] in want for s in sym): continue
        f = sorted((v, int(n[2:], 16)) for n, sh, v in sym if sh == 1 and n.startswith('f_14')); at = [x[0] for x in f]
        for i in range(sec[5][5] // 24):
            off, ty, y, add = struct.unpack_from('<QIIq', b, sec[5][4] + 24 * i); k = bisect.bisect_right(at, off) - 1
            if sym[y][0] in want and k >= 0: par[want[sym[y][0]]].add(f[k][1])
    R = {}; open_ = []
    for n in sorted(par):
        m = re.search(r'f4m_(14[0-9a-f]{7})', n); own = par[n] | ({int(m[1], 16)} if m else set()); c = {t for a in own for g in funclets(a) for t in calls(g)}; any_ = any(funclets(a) for a in own)
        if not any_ or c == {0x14148a9c0}: R[n] = 0                                                # 14148a9c0 does nothing: placement delete
        elif n.startswith(('??3', '??_V')) and len(c & FREE) == 1: R[n] = (c & FREE).pop()
        else: open_.append((n, sorted('%x' % a for a in own), sorted('%x' % t for t in c)))
    P.write_text(json.dumps(R, indent=0)); (arm.HERE / 'out/passing.txt').write_text('\n'.join('%s\t%s\t%s' % (n, ' '.join(a), ' '.join(c)) for n, a, c in open_))
    print(len(want), 'names,', sum(not v for v in R.values()), 'where the original does nothing,', collections.Counter('%x' % v for v in R.values() if v), len(open_), 'open')
if __name__ == '__main__': main()
