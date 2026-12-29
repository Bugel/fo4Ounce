// Calls one function of the game on prepared memory. Built twice: for x86-64, where it runs the original code of the player's exe and gives the
// expected results, and for ARM. A signature is one letter per argument (p pointer, i integer, f float, d double), '>' and the result (v p i b f d).
#include "f4_port.h"
#include <string.h>
enum { BLOCK = 4096, BLOCKS = 8, ARENA = 8 };   // the arena behind the blocks is what malloc gives during a test
// 64 KB: functions that read the low half of a pointer must see the same as the original did, whose memory had such addresses
static _Alignas(65536) unsigned char area[(BLOCKS + ARENA) * BLOCK]; static unsigned char (*mem)[BLOCK] = (void *)area; void (*f4_see)(int at, uint64_t v);   // when set: told the result (at -1) and every word the function changed
void f4_test_move(void *to) { mem = to; }   // a result that depends on where the memory is tells nothing
#ifdef __x86_64__
#define ABI __attribute__((ms_abi))
#else
#define ABI
#endif
int f4_testing; static size_t used;
void *f4_arena(size_t n, size_t al) { if (!f4_testing) return 0; if (al < 16) al = 16; used = (used + al - 1) & -al; if (n > ARENA * BLOCK || used + n > ARENA * BLOCK) return 0; void *p = (char *)mem + BLOCKS * BLOCK + used; used += n; return p; }
static uint64_t mix(uint64_t h, uint64_t v) { h ^= v; h *= 0x9e3779b97f4a7c15ull; return h ^ h >> 29; }
#ifdef __x86_64__
#define IMAGE F4_BASE
#else
#define IMAGE ((uint64_t)f4_image)
#endif
static uint64_t place(uint64_t v)   // pointers into our memory and into the game's data, whatever their address
{
    uint64_t o = v - (uint64_t)mem; if (o < (BLOCKS + ARENA) * BLOCK) return 0xf4f4000000000000ull + o;
#ifdef __x86_64__
    if (v - F4_BASE < 0x2c17000) return 0xf4f6000000000000ull + (v - F4_BASE);   // a function: the same one has another address on ARM
#else
    int64_t r = f4_rva_of(v); if (r >= 0) return 0xf4f6000000000000ull + r;
    if (v - F4_BASE < 0x2c17000) return 0xf4f6000000000000ull + (v - F4_BASE);   // no address here, but a number that is one in the original: marked there, so here too
#endif
    o = v - IMAGE; return o - 0x2c17000 < F4_SIZE - 0x2c17000 ? 0xf4f5000000000000ull + o : v;
}
uint64_t f4_run_test(void *fn, const char *sig, int variant)
{
    uint32_t s = 12345 + variant;
    for (int b = 0; b < BLOCKS; b++) for (int i = 0; i < BLOCK; i += 4) {   // variant 0: small floats and integers; 1: also pointers to the other blocks
        s = s * 1664525u + 1013904223u; uint32_t k = s >> 16; float x = (float)((int)(k & 1023) - 512) / 16.0f; uint32_t v;
        if (k & 1024) memcpy(&v, &x, 4); else v = k & 7;
        if (i % 8 == 4 && v == 1) { uint32_t l; memcpy(&l, mem[b] + i - 4, 4); if (l >= 0x40000000 && l < 0x40000000 + F4_SIZE) v = 2; }   // by chance an address in the exe
        memcpy(mem[b] + i, &v, 4);
        if (variant && i % 8 == 4 && (i / 8 % 3 != 2)) { uint64_t p = (uint64_t)mem[(b + 1 + i / 8 % 3) % BLOCKS] + 256 * (k & 3); memcpy(mem[b] + i - 4, &p, 8); }
    }
    static uint64_t was[(BLOCKS + ARENA) * BLOCK / 8];
    used = 0; f4_testing = 1; memset((char *)mem + BLOCKS * BLOCK, 0, ARENA * BLOCK); if (f4_see) memcpy(was, mem, sizeof was);
    uint64_t a[4] = {0}; double d[4] = {0}; int n = 0, nf = 0; float fl; const char *p;
    static const int ints[4] = {3, 1, 2, 5}; static const float fls[4] = {1.5f, -0.25f, 7.0f, 0.125f};
#ifdef __x86_64__
#define PUTF(v, sz) do { d[n] = 0; memcpy(&d[n], &v, sz); } while (0)
#define PUTI(v) a[n] = v
#else
#define PUTF(v, sz) do { d[nf] = 0; memcpy(&d[nf], &v, sz); } while (0)
#define PUTI(v) a[n - nf] = v
#endif
    for (p = sig; *p != '>'; p++, n++) {
        if (*p == 'p') PUTI((uint64_t)mem[n]);
        else if (*p == 'i') PUTI((uint64_t)ints[n]);
        else if (*p == 'f') { fl = fls[n]; PUTF(fl, 4); nf++; }
        else { double x = fls[n]; PUTF(x, 8); nf++; }
    }
    uint64_t ri = 0, h = 0x46414c4c4f555434ull; double rd = 0;
#ifdef __x86_64__   // each argument place has an integer and a vector register: fill both
    __asm__ volatile("movsd (%[d]), %%xmm0; movsd 8(%[d]), %%xmm1; movsd 16(%[d]), %%xmm2; movsd 24(%[d]), %%xmm3;"
        "movq (%[a]), %%rcx; movq 8(%[a]), %%rdx; movq 16(%[a]), %%r8; movq 24(%[a]), %%r9; movq %%rsp, %%rbx; subq $512, %%rsp; andq $-16, %%rsp; call *%%rax; movq %%rbx, %%rsp; movsd %%xmm0, (%[o])"
        : "=a"(ri) : "a"(fn), [a] "S"(a), [d] "D"(d), [o] "r"(&rd) : "rbx", "rcx", "rdx", "r8", "r9", "r10", "r11", "memory", "cc",
          "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15");
#else
    if (p[1] == 'f' || p[1] == 'd') rd = ((double (*)(uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double))fn)(a[0], a[1], a[2], a[3], d[0], d[1], d[2], d[3]);
    else ri = ((uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double))fn)(a[0], a[1], a[2], a[3], d[0], d[1], d[2], d[3]);
#endif
    f4_testing = 0; uint64_t bits; memcpy(&bits, &rd, 8);
    switch (p[1]) { case 'p': h = mix(h, place(ri)); break; case 'q': h = mix(h, ri); break; case 'i': h = mix(h, (uint32_t)ri); break; case 'h': h = mix(h, (uint16_t)ri); break; case 'b': h = mix(h, (uint8_t)ri); break; case 'f': h = mix(h, (uint32_t)bits); break; case 'd': h = mix(h, bits); }
    if (f4_see) { f4_see(-1, p[1] == 'f' || p[1] == 'd' ? bits : p[1] == 'v' ? 0 : p[1] == 'b' ? (uint8_t)ri : p[1] == 'i' ? (uint32_t)ri : place(ri)); for (int i = 0; i < (BLOCKS + ARENA) * BLOCK / 8; i++) { uint64_t v; memcpy(&v, (char *)mem + i * 8, 8); if (v != was[i]) f4_see(i * 8, place(v)); } }
    for (int b = 0; b < BLOCKS + ARENA && (b < BLOCKS || (b - BLOCKS) * BLOCK < used); b++) for (int i = 0; i < BLOCK; i += 8) { uint64_t v; memcpy(&v, mem[b] + i, 8); h = mix(h, place(v)); }
    return h;
}
