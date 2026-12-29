"""nans.py: what Visual C++ 2012 does with NaN in files compiled with /fp:fast (3,082 of them; measured with out/tri/t/q.cpp under wine). In an if, a?b:c and the
like it jumps by the carry flag alone: a < b, a <= b and a == b are true when one is NaN, a > b, a >= b and a != b are false. As a value (bool x = a < b) the order
comparisons are false as usual, but == is true and != false. With a number on the left side it turns the comparison around first. The files without /fp:fast follow the
usual rules, as clang does."""
import re
FCMP = re.compile(r'^(\s*(%[\w.]+) = fcmp )(olt|ole|ogt|oge|oeq|une)( (?:float|double) )(\S+), (\S+)$', re.M); XOR = re.compile(r'(%[\w.]+) = xor i1 (%[\w.]+), true')
BR = re.compile(r'\b(?:br|select) i1 (%[\w.]+),'); NUM = re.compile(r'-?\d|0x'); SW = dict(olt='ogt', ole='oge', ogt='olt', oge='ole', oeq='oeq', une='une')
def body(f):
    jump = set(BR.findall(f)); 
    for r, x in XOR.findall(f):
        if r in jump: jump.add(x)
    def one(m):
        k = m[3]; turned = bool(NUM.match(m[5])); q = SW[k] if turned else k
        if q == 'oeq': return m[1] + 'ueq' + m[4] + m[5] + ', ' + m[6]
        if q == 'une': return m[1] + 'one' + m[4] + m[5] + ', ' + m[6]
        if q in ('olt', 'ole') and m[2] in jump: return m[1] + 'u' + k[1:] + m[4] + m[5] + ', ' + m[6]
        return m[0]
    return FCMP.sub(one, f)
def nans(t): return re.sub(r'^define .*?^}', lambda f: body(f[0]), t, flags=re.M | re.S)
