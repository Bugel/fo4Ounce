// ole32 and oleaut32. The game makes three kinds of object this way: XAudio2 2.7 and its reverb (f4_audio.c, f4_reverb.c), Microsoft's picture library
// (WIC, only for saving and loading PNG and JPEG files through DirectXTex) and Windows Management (the computer's name for Bethesda.net). The last two are not here.
#include "f4_dev.h"
#include <stdlib.h>
#include <string.h>
static __thread int t_count;
API int32_t w_CoInitializeEx(void *r, uint32_t kind) { return t_count++ ? 1 : 0; }
API int32_t w_CoInitialize(void *r) { return t_count++ ? 1 : 0; }
API void w_CoUninitialize(void) { if (t_count) t_count--; }
API int32_t w_CoInitializeSecurity(void *a, int32_t b, void *c, void *d, uint32_t e, uint32_t f, void *g, uint32_t h, void *i) { return 0; }
API int32_t w_CoSetProxyBlanket(void *a, uint32_t b, uint32_t c, void *d, uint32_t e, uint32_t f, void *g, uint32_t h) { return HR(0x80004002); }
API void *w_CoTaskMemAlloc(size_t n) { return malloc(n ? n : 1); }
API void w_CoTaskMemFree(void *p) { free(p); }
API int32_t w_CoCreateGuid(f4_guid *g) { if (!g) return HR(0x80070057); f4_random(g, 16); g->c = (g->c & 0x0fff) | 0x4000; g->d[0] = (g->d[0] & 0x3f) | 0x80; return 0; }
API int32_t w_CreateStreamOnHGlobal(void *h, int del, void **out) { if (out) *out = NULL; return HR(0x80004001); }   // only for saving pictures through WIC
API int32_t w_CoCreateInstance(const f4_guid *cls, void *outer, uint32_t where, const f4_guid *iid, void **out)
{
    if (!cls || !out) return HR(0x80004003); *out = NULL;
    static const f4_guid xaudio[2] = {{0x5a508685, 0xa254, 0x4fba, {0x9b, 0x82, 0x9a, 0x24, 0xb0, 3, 6, 0xaf}}, {0xdb05ea35, 0x0329, 0x4d4b, {0xa5, 0x3a, 0x6d, 0xea, 0xd0, 0x3d, 0x38, 0x52}}};   // the usual one and the one for debugging
    static const f4_guid reverb[2] = {{0x6a93130e, 0x1d53, 0x41d1, {0xa9, 0xcf, 0xe7, 0x58, 0x80, 0x0b, 0xb1, 0x79}}, {0xc4f82dd4, 0xcb4e, 0x4ce1, {0x8b, 0xdb, 0xee, 0x32, 0xd4, 0x19, 0x82, 0x69}}};
    for (int i = 0; i < 2; i++) { if (!memcmp(cls, &xaudio[i], 16)) return f4_xaudio2_create(out); if (!memcmp(cls, &reverb[i], 16)) return f4_reverb_create(out); }
    f4_log("COM: no class %08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x (%s)\n", cls->a, cls->b, cls->c, cls->d[0], cls->d[1], cls->d[2], cls->d[3], cls->d[4], cls->d[5], cls->d[6], cls->d[7], cls->a == 0xcacaf262 ? "pictures: WIC" : cls->a == 0x4590f811 ? "computer details: WMI" : "?");
    return HR(0x80040154);   // class not registered
}
API int32_t w_oleaut32_9(uint8_t *v) { if (v) memset(v, 0, 24); return 0; }   // VariantClear; nothing here ever fills one
