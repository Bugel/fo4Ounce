// The game's two imports from d3d11.dll and dxgi.dll.
#include "f4_gfx.h"
#include <stdlib.h>
#include <string.h>
// DXVK's, when it is linked in (the archive needs -u for both names: nothing else asks for them)
__attribute__((weak)) HRESULT CreateDXGIFactory(REFIID iid, void **out);
__attribute__((weak)) HRESULT D3D11CreateDeviceAndSwapChain(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL *, UINT, UINT, const DXGI_SWAP_CHAIN_DESC *, IDXGISwapChain **, ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
static int null_device(void)
{
    static int n = -1; if (n < 0) { const char *e = getenv("F4_GFX"); n = !CreateDXGIFactory || !D3D11CreateDeviceAndSwapChain || (e && !strcmp(e, "null")); f4_log("graphics: %s\n", n ? "the null device, nothing is drawn" : "DXVK"); }
    return n;
}
API int32_t w_CreateDXGIFactory(const void *iid, void **out) { return null_device() ? f4_null_factory(iid, out) : CreateDXGIFactory(iid, out); }
// how many pictures the game has shown (for the log): Present is the ninth function of a swap chain
volatile uint32_t f4_frames; static HRESULT (STDMETHODCALLTYPE *present)(void *, UINT, UINT);
static HRESULT STDMETHODCALLTYPE counted(void *sc, UINT sync, UINT flags) { f4_frames++; return present(sc, sync, flags); }
static void count_frames(void *sc)   // its table with ours in it: all of it, with what stands before it (the type) and DXVK's own functions behind the ones of DXGI
{
    static void *t[2 + 96]; void **v = *(void ***)sc; if (present) return; memcpy(t, v - 2, sizeof t); present = (HRESULT (STDMETHODCALLTYPE *)(void *, UINT, UINT))v[8]; t[2 + 8] = (void *)counted; *(void ***)sc = t + 2;
}
API int32_t w_D3D11CreateDeviceAndSwapChain(void *ad, int type, void *sw, uint32_t flags, const int *levels, uint32_t nlevels, uint32_t sdk, const void *sd, void **sc, void **dev, int *fl, void **ctx)
{
    if (null_device()) return f4_null_device(ad, sd, (IDXGISwapChain **)sc, (ID3D11Device **)dev, (D3D_FEATURE_LEVEL *)fl, (ID3D11DeviceContext **)ctx);
    HRESULT r = D3D11CreateDeviceAndSwapChain(ad, type, sw, flags, (const D3D_FEATURE_LEVEL *)levels, nlevels, sdk, sd, (IDXGISwapChain **)sc, (ID3D11Device **)dev, (D3D_FEATURE_LEVEL *)fl, (ID3D11DeviceContext **)ctx);
    if (SUCCEEDED(r) && sc && *sc) count_frames(*sc); return r;
}
