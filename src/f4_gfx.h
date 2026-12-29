// Graphics: which Direct3D 11 the game gets. f4_gfx.c has the exports, f4_gfx_null.c the device that draws nothing, dxvk/ (built apart, tools/dxvk.py)
// the real one. The interfaces are DXVK's native headers in C form; test/abi shows that they match the game's in every method and structure.
#pragma once
#include "f4_win.h"
#include <d3d11.h>
#include <dxgi.h>
HRESULT f4_null_factory(REFIID iid, void **out);
HRESULT f4_null_device(IDXGIAdapter *ad, const DXGI_SWAP_CHAIN_DESC *sd, IDXGISwapChain **sc, ID3D11Device **dev, D3D_FEATURE_LEVEL *fl, ID3D11DeviceContext **ctx);
void f4_null_log_frames(uint32_t from, uint32_t count);   // every call of these frames goes to the log (also F4_GFX_LOG=from,count)
void f4_null_report(void);                                // calls per method, objects alive, memory, broken rules
extern uint32_t f4_null_frame, f4_null_bad;               // frames presented, rules broken so far
