#!/usr/bin/env python3
"""exe_check.py <Fallout4.exe>: is this the exe the port needs (Fallout 4 for PC, 1.10.163, not encrypted)? Compares a few places with the fingerprints of f4_decomp (build/image_check.json)."""
import hashlib, json, struct, sys
from pathlib import Path
S = Path(__file__).resolve().parent.parent.parent / 'f4_decomp/build/image_check.json'
if len(sys.argv) != 2: sys.exit(__doc__)
if not S.exists(): sys.exit('f4_decomp must sit next to this folder: %s is not there' % S)
b = Path(sys.argv[1]).read_bytes(); pe, = struct.unpack_from('<I', b, 60); n, = struct.unpack_from('<H', b, pe + 6); o = pe + 24 + struct.unpack_from('<H', b, pe + 20)[0]; base, = struct.unpack_from('<Q', b, pe + 48)
sec = [struct.unpack_from('<IIII', b, o + 40 * i + 8) for i in range(n)]
def read(a, k):
    for vs, va, rs, ro in sec:
        if va <= a - base < va + rs: return b[ro + a - base - va:ro + a - base - va + k]
    return b''
spec = json.loads(S.read_text()); hit = sum(hashlib.sha256(read(int(p['address'], 16), p['size'])).hexdigest() == p['sha256'] for p in spec['probes'])
print('%d of %d places match: %s' % (hit, len(spec['probes']), 'this is the right exe' if hit >= spec['need'] else 'this is NOT Fallout 4 1.10.163 with plain code')); sys.exit(hit < spec['need'])
