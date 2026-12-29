// Small functions that f4_decomp only declares because Visual C++ had put them in place everywhere, and that clang's code calls; written after the code in place in
// the original (its address is named with each). tools/homes_data.py has the names that stand for a function of the game. A name is the C++ one with $ for ? and . for @.
#include "f4_win.h"
#ifdef __aarch64__
#define G(a) extern uint64_t f_##a()
#define NAMED(n) __asm__(n) __attribute__((used))
typedef uint64_t u; typedef uint32_t u4;
extern uint8_t f4_image[]; G(1420c6890); G(14212f360); G(141b41e60); G(141b111f0); G(141b10fc0); G(141b11250);
static void heap_free(void *p) { u h = *(u *)(f4_image + 0x6577eb0); (*(void (**)(u, void *))(*(u *)h + 0x60))(h, p); }   // Scaleform::Memory::Free

// Scaleform's counters: +0x20 of an object of the script machine (22 bits number, 3 bits state at 28), +0x18 of a text's node, +0 of a weak reference
void h_gc_increment(u4 *o) NAMED("$Increment.$$RefCountBaseGC.$0BEI..AS3.GFx.Scaleform.f4m_1420995d0..AEBAXXZ"); void h_gc_increment(u4 *o) { ++o[8]; }                                  // 1420a65c9
void h_gc_state(u4 *o, u4 s) NAMED("$SetState.$$RefCountBaseGC.$0BEI..AS3.GFx.Scaleform.f4m_1420995d0..AEBAXW4States.12345..Z"); void h_gc_state(u4 *o, u4 s) { o[8] = (o[8] & ~(7u << 28)) | (s & 7) << 28; }   // the same place
void h_text_addref(u4 *n) NAMED("$AddRef.ASStringNode.GFx.Scaleform.f4m_1420995d0..QEAAXXZ"); void h_text_addref(u4 *n) { ++n[6]; }                                                  // 1420a6495
void h_weak_addref(u4 *w) NAMED("$AddRef.WeakProxy.AS3.GFx.Scaleform.f4m_1420995d0..QEBAXXZ"); void h_weak_addref(u4 *w) { ++w[0]; }                                                  // counts down at 142c01132

// AS3::Value::Release, as in 142c01110: kinds above 9 hold something; bit 9 is a weak reference, whose value becomes undefined
void h_value_release(u v) NAMED("$Release.Value.AS3.GFx.Scaleform..AEAAXXZ");
void h_value_release(u v) {
    u4 f = *(u4 *)v;
    if ((f & 31) <= 9) return;
    if (!(f >> 9 & 1)) { f_1420c6890(v); return; }
    u4 *w = *(u4 **)(v + 8); if (!--*w) heap_free(w);
    *(u4 *)v &= 0xfffffde0; *(u *)(v + 8) = 0; *(u *)(v + 16) = 0; *(u *)(v + 24) = 0;
}
// Array<unsigned long>::Clear, as in 14212f660 (from 14212f71a on): the size becomes 0, and the memory goes when there was room for two or more
void h_array_clear(u *a) NAMED("$Clear.$$ArrayBase.U$$ArrayData.KU$$AllocatorGH.K$01.Scaleform..UArrayDefaultPolicy.2..Scaleform...Scaleform..QEAAXXZ");
void h_array_clear(u *a) { if (a[1] && a[2] >> 1) { if (a[0]) { heap_free((void *)a[0]); a[0] = 0; } a[2] = 0; } a[1] = 0; }
// HUDModes::~HUDModes, as in 142bc9900 (at the end of the program): an array of texts
void h_hudmodes(u a) NAMED("$$1HUDModes.f4m_140a4f110..QEAA.XZ");
void h_hudmodes(u a) {
    u p = *(u *)a;
    if (p) { for (u4 n = *(u4 *)(a + 16); n; --n, p += 8) f_141b41e60(p); f_141b111f0(a); *(u4 *)(a + 16) = 0; }
    f_141b10fc0(a + 16); f_141b11250(a);
}
// basic_ios's second filler function: `virtual void _Add_vtordisp2() { }' in Microsoft's <ios>, in the tables clang makes for string streams
void h_vtordisp2(u o) NAMED("$_Add_vtordisp2.$$basic_ios.DU$$char_traits.D.std...std..UEAAXXZ"); void h_vtordisp2(u o) {}
// bnet's StdAllocator<T>::deallocate, as at 142591658: the memory goes back through the function the game put in 1465a34c0. Used while an exception passes.
#define BNET_FREE(k, n) void h_bnet_free##k(u self, u p, u count) NAMED(n); void h_bnet_free##k(u self, u p, u count) { (*(void (**)(u))(f4_image + 0x65a34c0))(p); }
BNET_FREE(0, "$deallocate.$$StdAllocator.D._impl.bnet..QEAAXPEAD_K.Z")
BNET_FREE(1, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_1425d31e0..QEAAXPEAD_K.Z")
BNET_FREE(2, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_1425fe900..QEAAXPEAD_K.Z")
BNET_FREE(3, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_14261ad70..QEAAXPEAD_K.Z")
BNET_FREE(4, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_14261b0e0..QEAAXPEAD_K.Z")
BNET_FREE(5, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_14262bdc0..QEAAXPEAD_K.Z")
BNET_FREE(6, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_14263d000..QEAAXPEAD_K.Z")
BNET_FREE(7, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_14267d3f0..QEAAXPEAD_K.Z")
BNET_FREE(8, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_142693360..QEAAXPEAD_K.Z")
BNET_FREE(9, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_1426a8cc0..QEAAXPEAD_K.Z")
BNET_FREE(10, "$deallocate.$$StdAllocator.D._impl.bnet.f4m_1426a8e90..QEAAXPEAD_K.Z")
BNET_FREE(11, "$deallocate.$$StdAllocator.I._impl.bnet.f4m_1425f1a20..QEAAXPEAI_K.Z")
BNET_FREE(12, "$deallocate.$$StdAllocator._K._impl.bnet.f4m_1425f1a20..QEAAXPEA_K_K.Z")
BNET_FREE(13, "$deallocate.$$StdAllocator._W._impl.bnet..QEAAXPEA_W_K.Z")
#endif
