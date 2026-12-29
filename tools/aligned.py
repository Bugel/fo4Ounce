#!/usr/bin/env python3
"""aligned.py DIR: in the finished objects, `ldar wzr/xzr, [x]` becomes `ldr wzr/xzr, [x]`. It is a volatile read whose value nobody uses; the original does it with a plain mov,
also at addresses that are not aligned (140363cb0: 8 bytes at +0xc), where ldar stops the program. The read itself stays, for it may fault."""
import struct, sys
from pathlib import Path
n = k = 0
for p in sorted(Path(sys.argv[1]).glob('*.o')):
    b = bytearray(p.read_bytes()); sho, = struct.unpack_from('<Q', b, 40); c = 0
    for i in range(struct.unpack_from('<H', b, 60)[0]):
        s = struct.unpack_from('<IIQQQQIIQQ', b, sho + 64 * i)
        if s[1] != 1 or not s[2] & 4: continue
        for sz, top in enumerate((0x08, 0x48, 0x88, 0xc8)):
            j = b.find(bytes((0xdf, top)), s[4], s[4] + s[5])
            while j >= 0:
                o = j - 2
                if (o - s[4]) % 4 == 0:
                    w, = struct.unpack_from('<I', b, o)
                    if w & 0xfffffc1f == 0x08dffc1f | sz << 30: struct.pack_into('<I', b, o, 0x3940001f | sz << 30 | w & 0x3e0); c += 1
                j = b.find(bytes((0xdf, top)), j + 1, s[4] + s[5])
    if c: p.write_bytes(b); n += c; k += 1
print(n, 'dead reads in', k, 'objects')
