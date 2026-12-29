#!/usr/bin/env python3
"""sysregs.py <elf> [--fix]: the special instructions in an ARM program's code. With --fix the virtual counter (CNTVCT_EL0), which ends an app on the
Switch without a word, and the cycle counter (PMCCNTR_EL0) become the physical one (CNTPCT_EL0) that apps may read. Only for the Switch build: Linux allows just the first."""
import sys, struct, collections, array
p = sys.argv[1]; b = bytearray(open(p, 'rb').read()); so, = struct.unpack_from('<Q', b, 40); n, = struct.unpack_from('<H', b, 60); c = collections.Counter(); fixed = 0
NAME = {0xd53be040: 'mrs CNTVCT_EL0', 0xd53be020: 'mrs CNTPCT_EL0', 0xd53b9d00: 'mrs PMCCNTR_EL0', 0xd53be000: 'mrs CNTFRQ_EL0', 0xd53bd040: 'mrs TPIDR_EL0', 0xd53bd060: 'mrs TPIDRRO_EL0', 0xd51bd040: 'msr TPIDR_EL0', 0xd53b4400: 'mrs FPCR', 0xd51b4400: 'msr FPCR', 0xd53b4420: 'mrs FPSR', 0xd51b4420: 'msr FPSR', 0xd53b00e0: 'mrs DCZID_EL0', 0xd53b0020: 'mrs CTR_EL0', 0xd50b7420: 'dc zva'}
for i in range(n):
    _, ty, fl, _, off, size = struct.unpack_from('<IIQQQQ', b, so + 64 * i)
    if ty != 1 or not fl & 4: continue
    a = array.array('I'); a.frombytes(bytes(b[off:off + size // 4 * 4]))
    for k, w in enumerate(a):
        if w >> 20 in (0xd53, 0xd51) or w & 0xfff80000 == 0xd5080000:
            c[NAME.get(w & ~31, '%08x' % (w & ~31))] += 1
            if w & ~31 in (0xd53be040, 0xd53b9d00) and '--fix' in sys.argv: struct.pack_into('<I', b, off + 4 * k, w & 31 | 0xd53be020); fixed += 1
if '--fix' in sys.argv: open(p, 'wb').write(b); print('%d reads of counters that apps may not read changed' % fixed)
else: print(dict(c))
