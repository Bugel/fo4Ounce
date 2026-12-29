// Functions of the game written again, step by step after the original's code, because f4_decomp's C++ gives something else with clang. The linker takes these
// instead of the compiled ones (they come first). x64's rules: a result that does not fit a register goes to where the first argument points.
#include "f4_win.h"
#include <string.h>
#ifdef __aarch64__
#define G(a) extern uint64_t f_##a()
typedef uint64_t u; G(1420f13b0); G(142101df0); G(141b10fd0); G(141b10d00);
// BSGFxObject's constructors: the original makes the Value in its place, clang makes one beside it, copies and destroys it
u f_1420f0840(u self, u from, u path) { f_1420f13b0(self, from, path); f_141b10fd0(self + 0x20); f_141b10d00(self + 0x30); return self; }
u f_1420f07f0(u self, u from) { *(u *)self = 0; *(uint32_t *)(self + 8) = 0; f_142101df0(from, self); f_141b10fd0(self + 0x20); f_141b10d00(self + 0x30); return self; }
// A URL of bnet: the text for 142684600 is the second argument, which f4_decomp's inner class leaves out (tools/inner.py looks for more of the kind). As 142684270 does it.
extern uint64_t f_142684600();
uint64_t f_142684270(uint64_t o, uint64_t text) { memset((void *)o, 0, 33); *(uint64_t *)(o + 8) = *(uint64_t *)o; f_142684600(o, text); *(uint16_t *)(o + 0xfc0) = 0x3b00; return o; }
#endif
