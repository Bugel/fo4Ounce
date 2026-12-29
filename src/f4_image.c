// Loads the data of the player's own Fallout4.exe (1.10.163) into f4_image and corrects its pointers: those to data move with the image, those to
// code lead to the ARM build of the function. The x86 code itself is only read to check the exe's version and is never run.
#include "f4_port.h"
#include "f4_win.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../gen/probes.h"
unsigned char f4_image[F4_SIZE] __attribute__((aligned(4096)));

static uint32_t ror(uint32_t x, int n) { return x >> n | x << (32 - n); }
static void sha256(const uint8_t *d, size_t n, uint8_t out[32])
{
    static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    size_t total = (n + 9 + 63) / 64 * 64;
    for (size_t at = 0; at < total; at += 64) {
        uint32_t w[64], v[8];
        for (int i = 0; i < 64; i++) {
            size_t p = at + i; uint8_t c = p < n ? d[p] : p == n ? 0x80 : p >= total - 8 ? (uint8_t)((uint64_t)n * 8 >> 8 * (total - 1 - p)) : 0;
            if (i % 4 == 0) w[i / 4] = 0;
            w[i / 4] = w[i / 4] << 8 | c;
        }
        for (int i = 16; i < 64; i++) w[i] = w[i-16] + (ror(w[i-15],7) ^ ror(w[i-15],18) ^ w[i-15] >> 3) + w[i-7] + (ror(w[i-2],17) ^ ror(w[i-2],19) ^ w[i-2] >> 10);
        memcpy(v, h, 32);
        for (int i = 0; i < 64; i++) {
            uint32_t a = v[7] + (ror(v[4],6) ^ ror(v[4],11) ^ ror(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            uint32_t b = (ror(v[0],2) ^ ror(v[0],13) ^ ror(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            memmove(v + 1, v, 28); v[4] += a; v[0] = a + b;
        }
        for (int i = 0; i < 8; i++) h[i] += v[i];
    }
    for (int i = 0; i < 32; i++) out[i] = h[i / 4] >> (24 - 8 * (i % 4));
}

static const f4_fn *find(uint32_t rva)
{
    uint32_t lo = 0, hi = f4_function_count;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (f4_functions[m].rva < rva) lo = m + 1; else hi = m; }
    return lo < f4_function_count && f4_functions[lo].rva == rva ? &f4_functions[lo] : NULL;
}
void *f4_native(uint64_t a) { const f4_fn *f = a < F4_BASE ? NULL : find((uint32_t)(a - F4_BASE)); return f && f->rel ? (char *)&f->rel + f->rel : NULL; }

void f4_unknown_code(void) { f4_log("called a code address of the game that is not the start of a function (from %p)\n", __builtin_return_address(0)); f4_stop(); }
extern void f4_missing_code(void);

static struct back { uint64_t at; uint32_t rva; } *g_back_; static int by_at(const void *a, const void *b) { uint64_t x = ((const struct back *)a)->at, y = ((const struct back *)b)->at; return x < y ? -1 : x > y; }
int64_t f4_rva_of(uint64_t v)
{
    if (!g_back_) { g_back_ = malloc(sizeof *g_back_ * f4_function_count); if (!g_back_) return -1; for (uint32_t i = 0; i < f4_function_count; i++) g_back_[i].at = f4_functions[i].rel ? (uint64_t)((char *)&f4_functions[i].rel + f4_functions[i].rel) : 0, g_back_[i].rva = f4_functions[i].rva; qsort(g_back_, f4_function_count, sizeof *g_back_, by_at); }
    uint32_t lo = 0, hi = f4_function_count; if (v < 4096 || v > g_back_[hi - 1].at) return -1;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (g_back_[m].at < v) lo = m + 1; else hi = m; }
    return lo < f4_function_count && g_back_[lo].at == v ? (int64_t)g_back_[lo].rva : -1;
}

int f4_load(const char *path, f4_loaded *r)
{
    static uint8_t hd[4096]; int rc = -1; uint8_t *text = NULL; memset(r, 0, sizeof *r);
#define U32(p) (*(uint32_t *)(p))
#define U16(p) (*(uint16_t *)(p))
#define FAIL(m) do { r->error = m; goto out; } while (0)
    FILE *f = fopen(path, "rb"); if (!f) { r->error = "Fallout4.exe was not found"; return -1; }
    if (fread(hd, 1, sizeof hd, f) != sizeof hd || hd[0] != 'M' || hd[1] != 'Z' || U32(hd + 60) > 1024) FAIL("Fallout4.exe is not a Windows program");
    uint8_t *pe = hd + U32(hd + 60); int n = U16(pe + 6); uint8_t *sec = pe + 24 + U16(pe + 20);
    if (U32(pe) != 0x4550 || *(uint64_t *)(pe + 48) != F4_BASE || U32(pe + 80) != F4_SIZE || n > 16) FAIL("Fallout4.exe is not version 1.10.163");
    uint32_t reloc = U32(pe + 24 + 112 + 40), reloc_size = U32(pe + 24 + 112 + 44);
    for (int i = 0; i < n; i++) {
        uint8_t *s = sec + 40 * i; uint32_t va = U32(s + 12), raw = U32(s + 16), at = U32(s + 20), vs = U32(s + 8), size = raw < vs ? raw : vs;
        if ((uint64_t)va + size > F4_SIZE) FAIL("Fallout4.exe is damaged");
        int code = U32(s + 36) & 0x20; uint8_t *to = f4_image + va;
        if (i == 0) { text = to = malloc(size); if (!to) FAIL("not enough memory"); }
        else if (code) continue;
        if (fseek(f, at, SEEK_SET) || fread(to, 1, size, f) != size) FAIL("Fallout4.exe is cut short");
        if (i == 0) {
            r->probes = sizeof f4_probes / sizeof *f4_probes;
            for (int p = 0; p < r->probes; p++) { uint8_t h[32]; sha256(text + f4_probes[p].rva - va, f4_probes[p].size, h); r->probes_ok += !memcmp(h, f4_probes[p].sha, 32); }
            free(text); text = NULL;
            if (r->probes_ok < F4_PROBES_NEEDED) FAIL("Fallout4.exe is not version 1.10.163, or its code is encrypted (Steam)");
        }
    }
    uint32_t text_end = U32(sec + 40 * 2 + 12);   // .rdata follows the code sections
    for (uint32_t o = 0; o + 8 <= reloc_size;) {
        uint8_t *b = f4_image + reloc + o; uint32_t page = U32(b), size = U32(b + 4); if (size < 8) break;
        for (uint32_t k = 8; k + 2 <= size; k += 2) {
            uint16_t e = U16(b + k); if (e >> 12 != 10) continue;
            uint32_t rva = page + (e & 0xfff); if (rva < text_end || rva + 8 > F4_SIZE) continue;   // in the code: not used
            uint64_t *p = (uint64_t *)(f4_image + rva), t; memcpy(&t, p, 8); t -= F4_BASE; r->relocs++;
            void *to;
            if (t >= text_end) { to = f4_image + t; r->to_data++; }
            else { const f4_fn *fn = find((uint32_t)t); if (!fn) { to = (void *)f4_unknown_code; r->to_inside++; } else if (!fn->rel) { to = (void *)f4_missing_code; r->to_missing++; } else { to = (char *)&fn->rel + fn->rel; r->to_code++; } }
            memcpy(p, &to, 8);
        }
        o += size;
    }
    for (uint32_t i = 0; i < f4_import_stub_count; i++) *(void **)(f4_image + f4_import_stubs[i].rva) = (char *)(&f4_import_stubs[i].rel + 1) + f4_import_stubs[i].rel;   // one that is not written stops with its name
    for (uint32_t i = 0; i < f4_import_count; i++) if (f4_imports[i].fn) *(void **)(f4_image + f4_imports[i].rva) = f4_imports[i].fn;
    rc = 0;
out:
    free(text); fclose(f); return rc;
}
