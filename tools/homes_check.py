#!/usr/bin/env python3
"""homes_check.py [TEXT...]: the files of homes_data.py (those whose name has one of the texts), changed, through Microsoft's own compiler: do they still give the
game's bytes? Needs ../env.sh. Compares with what the unchanged file gives when something differs."""
import os, sys, tempfile
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import arm, homes_data, args
sys.path.insert(0, str(arm.DEC / 'tools')); import build_and_match as bm, msvc
def main():
    want = sys.argv[1:]; us = [u for u in arm.units() if Path(u['source']).name in homes_data.H and (not want or any(w in u['source'] for w in want))]; image = bm.Image(arm.FO4 / 'game/Fallout4.exe'); bad = 0
    for u in us:
        with tempfile.TemporaryDirectory(dir=arm.HERE / 'out') as t:
            root = Path(t); (root / 'include').symlink_to(arm.DEC / 'include'); src = root / u['source']; src.parent.mkdir(parents=True)
            for p in (arm.DEC / u['source']).parent.glob('*.h'): (src.parent / p.name).symlink_to(p)
            for x in u.get('include', []):
                if not (root / x).exists(): (root / x).parent.mkdir(parents=True, exist_ok=True); (root / x).symlink_to(arm.DEC / x)
            raw = (arm.DEC / u['source']).read_text('latin-1'); r = []
            for text in (args.add(raw, str(arm.DEC / u['source'])), None):
                if text is None: break
                src.write_text(homes_data.add(text, u['source']), 'latin-1'); obj, log = bm.compile_unit(u, root, msvc.prepare(u['compiler']))
                r.append((log[-1500:] if not obj else '', bm.compare(u, obj, image) if obj else {'all': 'does not compile'}, bm.tables(u, obj, image) if obj else {}))
        log, b, e = r[0]; bad += bool(b); mine = {'0x%x' % a for a in homes_data.H[Path(u['source']).name] if a}
        print(Path(u['source']).name, 'the same bytes, %d functions' % len(u['functions']) if not b else 'DIFFERS %s\n%s' % (b, log), 'exception data: %s' % {k: v for k, v in e.items() if not mine or k in mine} if e else '', flush=True)
    return bad
if __name__ == '__main__': sys.exit(main() != 0)
