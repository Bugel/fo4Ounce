// The null Direct3D 11 device: complete interfaces, resources in plain memory (maps, copies, updates and initial data work), queries that complete, every
// argument checked against D3D11's rules, every call counted, and nothing drawn. It lets the game run where there is no renderer (qemu on the PC) and
// shows wrong calls before they reach a real driver. What it does not do is marked STUB: draws, dispatches, clears, mips and resolves leave the memory as it is.
#include "f4_gfx.h"
#include "f4_gfx_rec.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <strings.h>
#include <time.h>
#define EXPORT_BAD(...) do { static uint32_t n_; bad(&n_, __func__, __VA_ARGS__); } while (0)
#define BAD EXPORT_BAD
uint32_t f4_null_frame, f4_null_bad;
static uint32_t log_from, log_count; static int64_t total_mem, peak_mem;
static int logging(void) { return log_count && f4_null_frame - log_from < log_count; }
void f4_null_log_frames(uint32_t from, uint32_t count) { log_from = from; log_count = count; }
static void bad(uint32_t *n, const char *fn, const char *fmt, ...)
{
    char b[300]; va_list a; __atomic_add_fetch(&f4_null_bad, 1, __ATOMIC_RELAXED); if (__atomic_add_fetch(n, 1, __ATOMIC_RELAXED) > 3) return;   // three times each
    va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); f4_log("d3d11: %s: %s (frame %u)\n", fn, b, f4_null_frame);
}
// ---- counting: one record per method, made on its first call
typedef struct cnt { const char *name; uint64_t n; struct cnt *next; int32_t known; } cnt;
static cnt *counts;
static void hit(cnt *c)
{
    __atomic_add_fetch(&c->n, 1, __ATOMIC_RELAXED);
    if (!__atomic_exchange_n(&c->known, 1, __ATOMIC_ACQ_REL)) { cnt *h = __atomic_load_n(&counts, __ATOMIC_ACQUIRE); do c->next = h; while (!__atomic_compare_exchange_n(&counts, &h, c, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)); }
}
#define IN(...) do { static cnt c_ = {__func__}; hit(&c_); if (logging()) { f4_log("  %s", __func__); f4_log(" " __VA_ARGS__); f4_log("\n"); } } while (0)
// ---- objects: pub is what AddRef and Release count, all has the uses inside the device on top
enum { T_DEVICE, T_CONTEXT, T_BUFFER, T_TEX1, T_TEX2, T_TEX3, T_SRV, T_UAV, T_RTV, T_DSV, T_LAYOUT, T_VS, T_HS, T_DS, T_GS, T_PS, T_CS, T_BLEND, T_DEPTH, T_RASTER, T_SAMPLER, T_QUERY, T_PREDICATE, T_LIST, T_LINKAGE, T_FACTORY, T_ADAPTER, T_OUTPUT, T_SWAP, T_DXGIDEV, T_COUNT };
static const char *const tname[] = {"device", "context", "buffer", "texture1D", "texture2D", "texture3D", "SRV", "UAV", "RTV", "DSV", "input layout", "VS", "HS", "DS", "GS", "PS", "CS", "blend state", "depth state", "rasterizer state", "sampler", "query", "predicate", "command list", "class linkage", "factory", "adapter", "output", "swap chain", "DXGI device"};
static int32_t alive[T_COUNT], made[T_COUNT];
typedef struct priv { struct priv *next; GUID id; uint32_t size; IUnknown *unk; uint8_t data[]; } priv;
typedef struct ob { const void *v; uint32_t magic, type; volatile int32_t pub, all; void (*end)(struct ob *); priv *priv; struct ob *parent; int owned; uint32_t id; void *blob; } ob;   // owned: the parent owns this one, not the other way round
#define MAGIC 0x31315844u
static volatile int32_t priv_lock;
static void hold(void *p) { ob *o = p; if (o) __atomic_add_fetch(&o->all, 1, __ATOMIC_RELAXED); }
static void rec_del(ob *o);
static void drop(void *p)
{
    ob *o = p; if (!o || __atomic_sub_fetch(&o->all, 1, __ATOMIC_ACQ_REL)) return;
    if (o->id) rec_del(o);
    if (o->end) o->end(o);
    for (priv *q = o->priv, *n; q; q = n) { n = q->next; if (q->unk) q->unk->lpVtbl->Release(q->unk); free(q); }
    __atomic_sub_fetch(&alive[o->type], 1, __ATOMIC_RELAXED); o->magic = 0; free(o->blob); ob *p2 = o->owned ? NULL : o->parent; free(o); drop(p2);
}
static void *make(const void *v, uint32_t type, size_t size, void *parent)
{
    ob *o = calloc(1, size); if (!o) return NULL;
    o->v = v; o->magic = MAGIC; o->type = type; o->pub = o->all = 1; o->parent = parent; hold(parent); __atomic_add_fetch(&alive[type], 1, __ATOMIC_RELAXED); __atomic_add_fetch(&made[type], 1, __ATOMIC_RELAXED); return o;
}
static ob *is(const char *fn, const void *p, uint32_t lo, uint32_t hi)   // an object of these types, or NULL
{
    ob *o = (ob *)p; if (!o) return NULL;
    if ((uintptr_t)o & 7 || o->magic != MAGIC || o->type < lo || o->type > hi) { static uint32_t n; bad(&n, fn, "%p is no %s", p, tname[lo]); return NULL; }
    return o;
}
#define IS(p, lo, hi) is(__func__, p, lo, hi)
static ULONG AddRef(void *p) { ob *o = p; hold(o); return __atomic_add_fetch(&o->pub, 1, __ATOMIC_RELAXED); }
static ULONG Release(void *p)
{
    ob *o = p; int32_t n = __atomic_sub_fetch(&o->pub, 1, __ATOMIC_ACQ_REL); if (n < 0) { BAD("one Release too many on a %s", tname[o->type]); __atomic_add_fetch(&o->pub, 1, __ATOMIC_RELAXED); return 0; }
    drop(o); return n;
}
static int same(const void *a, const void *b) { return !memcmp(a, b, 16); }
static const GUID *const iid_of[] = {&IID_ID3D11Device, &IID_ID3D11DeviceContext, &IID_ID3D11Buffer, &IID_ID3D11Texture1D, &IID_ID3D11Texture2D, &IID_ID3D11Texture3D, &IID_ID3D11ShaderResourceView, &IID_ID3D11UnorderedAccessView, &IID_ID3D11RenderTargetView, &IID_ID3D11DepthStencilView, &IID_ID3D11InputLayout, &IID_ID3D11VertexShader, &IID_ID3D11HullShader, &IID_ID3D11DomainShader, &IID_ID3D11GeometryShader, &IID_ID3D11PixelShader, &IID_ID3D11ComputeShader, &IID_ID3D11BlendState, &IID_ID3D11DepthStencilState, &IID_ID3D11RasterizerState, &IID_ID3D11SamplerState, &IID_ID3D11Query, &IID_ID3D11Predicate, &IID_ID3D11CommandList, &IID_ID3D11ClassLinkage, &IID_IDXGIFactory, &IID_IDXGIAdapter, &IID_IDXGIOutput, &IID_IDXGISwapChain, &IID_IDXGIDevice};
static HRESULT dxgi_device(ob *dev, void **out);
static HRESULT QueryInterface(void *p, REFIID i, void **out)
{
    ob *o = p; uint32_t t = o->type; if (!out) return E_POINTER; *out = NULL;
    int yes = same(i, &IID_IUnknown) || same(i, iid_of[t]) || (t >= T_CONTEXT && t <= T_LINKAGE && same(i, &IID_ID3D11DeviceChild)) || (t >= T_BUFFER && t <= T_TEX3 && same(i, &IID_ID3D11Resource)) || (t >= T_SRV && t <= T_DSV && same(i, &IID_ID3D11View))
        || ((t == T_QUERY || t == T_PREDICATE) && (same(i, &IID_ID3D11Asynchronous) || same(i, &IID_ID3D11Query))) || (t >= T_FACTORY && same(i, &IID_IDXGIObject)) || (t == T_SWAP && same(i, &IID_IDXGIDeviceSubObject));
    if (yes) { AddRef(o); *out = o; return S_OK; }
    if (t == T_DEVICE && same(i, &IID_IDXGIDevice)) return dxgi_device(o, out);
    const uint32_t *g = (const uint32_t *)i; f4_log("d3d11: %s has no interface %08x-%08x-%08x-%08x\n", tname[t], g[0], g[1], g[2], g[3]); return E_NOINTERFACE;
}
static priv **priv_find(ob *o, REFGUID g) { priv **q = &o->priv; while (*q && !same(&(*q)->id, g)) q = &(*q)->next; return q; }
static HRESULT priv_set(ob *o, REFGUID g, UINT n, const void *d, IUnknown *u)
{
    priv *x = NULL; if (d || u) { x = calloc(1, sizeof *x + n); if (!x) return E_OUTOFMEMORY; x->id = *g; x->size = n; x->unk = u; if (d) memcpy(x->data, d, n); if (u) u->lpVtbl->AddRef(u); }
    while (__atomic_exchange_n(&priv_lock, 1, __ATOMIC_ACQUIRE)); priv **q = priv_find(o, g), *old = *q; if (old) *q = old->next; if (x) { x->next = o->priv; o->priv = x; } __atomic_store_n(&priv_lock, 0, __ATOMIC_RELEASE);
    if (old) { if (old->unk) old->unk->lpVtbl->Release(old->unk); free(old); } return S_OK;
}
static HRESULT SetPrivateData(void *p, REFGUID g, UINT n, const void *d) { return priv_set(p, g, n, d, NULL); }
static HRESULT SetPrivateDataInterface(void *p, REFGUID g, const IUnknown *u) { return priv_set(p, g, 0, NULL, (IUnknown *)u); }
static HRESULT GetPrivateData(void *p, REFGUID g, UINT *n, void *d)
{
    if (!n) return E_INVALIDARG; HRESULT r = S_OK; while (__atomic_exchange_n(&priv_lock, 1, __ATOMIC_ACQUIRE)); priv *q = *priv_find(p, g); UINT need = q ? q->unk ? 8 : q->size : 0;
    if (!q) r = DXGI_ERROR_NOT_FOUND; else if (d && *n < need) r = DXGI_ERROR_MORE_DATA; else if (d) { if (q->unk) { q->unk->lpVtbl->AddRef(q->unk); memcpy(d, &q->unk, 8); } else memcpy(d, q->data, need); }
    *n = need; __atomic_store_n(&priv_lock, 0, __ATOMIC_RELEASE); return r;
}
#define GIVE(out, o) do { void *g_ = (o); if (g_) AddRef(g_); *(out) = g_; } while (0)   // what a Get method returns
// ---- formats: bytes per block, block width and height; 0 for what no texture of the game can have
static uint32_t fmt(DXGI_FORMAT f, uint32_t *bw)
{
    *bw = 1; uint32_t n = f;
    if (n >= 1 && n <= 4) return 16; if (n >= 5 && n <= 8) return 12; if (n >= 9 && n <= 22) return 8; if (n >= 23 && n <= 47) return 4; if (n >= 48 && n <= 59) return 2; if (n >= 60 && n <= 65) return 1;
    if (n == 67) return 4; if (n == 85 || n == 86 || n == 115) return 2; if (n >= 87 && n <= 93) return 4;
    if (n >= 70 && n <= 72 || n >= 79 && n <= 81) { *bw = 4; return 8; } if (n >= 73 && n <= 78 || n >= 82 && n <= 84 || n >= 94 && n <= 99) { *bw = 4; return 16; }
    return 0;
}
// ---- resources
typedef struct { uint8_t *mem; uint32_t w, h, d, row, slice; size_t size; volatile int32_t mapped; uint32_t how; uint8_t *old; } sub;   // old: as the recording knows it
typedef struct { ob o; uint32_t w, h, d, mips, array, format, usage, bind, cpu, misc, stride, samples, bw, bpb, nsub, prio; sub *s; } res;
static void res_end(ob *o) { res *r = (res *)o; for (uint32_t i = 0; i < r->nsub; i++) if (r->s[i].mem) { __atomic_sub_fetch(&total_mem, (int64_t)r->s[i].size, __ATOMIC_RELAXED); free(r->s[i].mem); } for (uint32_t i = 0; i < r->nsub; i++) free(r->s[i].old); free(r->s); }
static uint8_t *mem(res *r, uint32_t i)   // render targets get theirs only when somebody reads or writes them
{
    sub *s = &r->s[i]; uint8_t *m = __atomic_load_n(&s->mem, __ATOMIC_ACQUIRE); if (m) return m;
    m = calloc(1, s->size + 16); if (!m) { BAD("no memory for %zu bytes", s->size); f4_stop(); } uint8_t *none = NULL; if (!__atomic_compare_exchange_n(&s->mem, &none, m, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { free(m); return none; }
    int64_t t = __atomic_add_fetch(&total_mem, (int64_t)s->size, __ATOMIC_RELAXED); if (t > peak_mem) peak_mem = t; return m;
}
static uint32_t less(uint32_t v, uint32_t by) { v >>= by; return v ? v : 1; }
static int res_layout(res *r)
{
    uint32_t top = r->w > r->h ? r->w : r->h, all = 1; if (r->d > top) top = r->d; while (top >> all) all++; if (!r->mips) r->mips = r->samples > 1 ? 1 : all; if (r->mips > all) return 0;
    r->nsub = r->mips * r->array; r->s = calloc(r->nsub, sizeof(sub)); if (!r->s) return 0;
    for (uint32_t i = 0; i < r->nsub; i++) { sub *s = &r->s[i]; uint32_t m = i % r->mips; s->w = less(r->w, m); s->h = less(r->h, m); s->d = less(r->d, m); s->row = (s->w + r->bw - 1) / r->bw * r->bpb * r->samples; s->slice = s->row * ((s->h + r->bw - 1) / r->bw); s->size = (size_t)s->slice * s->d; }
    return 1;
}
static void fill(res *r, const D3D11_SUBRESOURCE_DATA *in)
{
    for (uint32_t i = 0; in && i < r->nsub; i++) {
        sub *s = &r->s[i]; if (!in[i].pSysMem) { BAD("initial data %u is missing", i); continue; } uint8_t *to = mem(r, i); const uint8_t *from = in[i].pSysMem;
        if (r->o.type == T_BUFFER) { memcpy(to, from, s->size); continue; }
        uint32_t rows = (s->h + r->bw - 1) / r->bw; if (rows > 1 && in[i].SysMemPitch < s->row) { BAD("row pitch %u, but a row has %u bytes", in[i].SysMemPitch, s->row); continue; }
        for (uint32_t z = 0; z < s->d; z++) for (uint32_t y = 0; y < rows; y++) memcpy(to + (size_t)z * s->slice + (size_t)y * s->row, from + (size_t)z * in[i].SysMemSlicePitch + (size_t)y * in[i].SysMemPitch, s->row);
    }
}
static int usage_ok(const char *fn, uint32_t usage, uint32_t bind, uint32_t cpu, int init)
{
    static uint32_t n; const char *e = NULL;
    if (usage > 3) e = "unknown usage"; else if (usage == D3D11_USAGE_IMMUTABLE && (!init || cpu)) e = "immutable without data, or with CPU access"; else if (usage == D3D11_USAGE_DYNAMIC && (cpu != D3D11_CPU_ACCESS_WRITE || !bind || bind & (D3D11_BIND_RENDER_TARGET | D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_STREAM_OUTPUT))) e = "dynamic needs CPU write and only input bindings";
    else if (usage == D3D11_USAGE_STAGING && (bind || !cpu)) e = "staging with bindings or without CPU access"; else if (usage == D3D11_USAGE_DEFAULT && cpu) e = "default with CPU access"; else if (bind & ~0x6ffu) e = "unknown bind flag";
    if (e) bad(&n, fn, "%s (usage %u bind %#x cpu %#x)", e, usage, bind, cpu); return !e;
}
// ---- the recording (f4_gfx_rec.h): F4_GFX_RECORD=<file>[,<first frame>[,<frames>]]. From frame 0 every call is there; from a later one it begins with all objects, their
// contents and the state, but what the graphics card itself made before (targets, mips, compute results) is missing.
static FILE *rec_file; static int rec_on, rec_live; static uint32_t rec_from, rec_count, rec_ids; static ob **rec_all; static uint32_t rec_cap; static pthread_mutex_t rec_lock = PTHREAD_MUTEX_INITIALIZER; static uint64_t rec_bytes;
#define ID(p) ((p) ? ((ob *)(p))->id : 0)
static void rec_head(uint32_t op, const uint32_t *w, uint32_t n, uint64_t bytes) { uint32_t h[2] = {op, n}; fwrite(h, 4, 2, rec_file); fwrite(&bytes, 8, 1, rec_file); fwrite(w, 4, n, rec_file); rec_bytes += 16 + 4 * n + bytes; }
static void rec(uint32_t op, const uint32_t *w, uint32_t n, const void *d, uint64_t bytes) { pthread_mutex_lock(&rec_lock); if (rec_live) { rec_head(op, w, n, bytes); if (bytes) fwrite(d, 1, bytes, rec_file); } pthread_mutex_unlock(&rec_lock); }
#define REC(op, ...) do { if (__builtin_expect(rec_live, 0)) { uint32_t w_[] = {__VA_ARGS__}; rec(op, w_, sizeof w_ / 4, NULL, 0); } } while (0)
#define RECD(op, d, bytes, ...) do { if (__builtin_expect(rec_live, 0)) { uint32_t w_[] = {__VA_ARGS__}; rec(op, w_, sizeof w_ / 4, d, bytes); } } while (0)
static uint32_t bits(FLOAT f) { uint32_t v; memcpy(&v, &f, 4); return v; }
typedef struct { ob o; res *r; union { D3D11_SHADER_RESOURCE_VIEW_DESC s; D3D11_UNORDERED_ACCESS_VIEW_DESC u; D3D11_RENDER_TARGET_VIEW_DESC t; D3D11_DEPTH_STENCIL_VIEW_DESC d; } x; } view;
typedef struct { ob o; uint32_t size, hash; uint8_t *code; } shader;
typedef struct { ob o; union { D3D11_BLEND_DESC b; D3D11_DEPTH_STENCIL_DESC d; D3D11_RASTERIZER_DESC r; D3D11_SAMPLER_DESC s; } x; } state;
static void rec_object(ob *o)   // with the lock held
{
    uint32_t t = o->type; res *r = (res *)o; uint64_t all = 0; int data = 0;
    if (t >= T_BUFFER && t <= T_TEX3) {
        for (uint32_t i = 0; i < r->nsub; i++) data |= r->s[i].mem != NULL, all += r->s[i].size; if (!data) all = 0;
        if (t == T_BUFFER) rec_head(R_BUFFER, (uint32_t[]){o->id, r->w, r->usage, r->bind, r->cpu, r->misc, r->stride, data}, 8, all); else rec_head(R_TEXTURE, (uint32_t[]){o->id, t - T_BUFFER, r->w, r->h, r->d, r->mips, r->array, r->format, r->samples, r->usage, r->bind, r->cpu, r->misc, data}, 14, all);
        for (uint32_t i = 0; data && i < r->nsub; i++) { uint8_t *m = mem(r, i); fwrite(m, 1, r->s[i].size, rec_file); if (r->cpu & D3D11_CPU_ACCESS_WRITE) { if (!r->s[i].old) r->s[i].old = malloc(r->s[i].size); memcpy(r->s[i].old, m, r->s[i].size); } }
    }
    else if (t >= T_SRV && t <= T_DSV) { static const uint8_t n[] = {sizeof(D3D11_SHADER_RESOURCE_VIEW_DESC), sizeof(D3D11_UNORDERED_ACCESS_VIEW_DESC), sizeof(D3D11_RENDER_TARGET_VIEW_DESC), sizeof(D3D11_DEPTH_STENCIL_VIEW_DESC)}; view *v = (view *)o; rec_head(R_VIEW, (uint32_t[]){o->id, t - T_SRV, ID(v->r)}, 3, n[t - T_SRV]); fwrite(&v->x, 1, n[t - T_SRV], rec_file); }
    else if (t >= T_VS && t <= T_CS) { shader *s = (shader *)o; rec_head(R_SHADER, (uint32_t[]){o->id, t - T_VS}, 2, s->size); fwrite(s->code, 1, s->size, rec_file); }
    else if (t == T_LAYOUT) { uint32_t *b = o->blob; rec_head(R_LAYOUT, (uint32_t[]){o->id, b[0]}, 2, b[1]); fwrite(b + 2, 1, b[1], rec_file); }
    else if (t >= T_BLEND && t <= T_SAMPLER) { static const uint16_t n[] = {sizeof(D3D11_BLEND_DESC), sizeof(D3D11_DEPTH_STENCIL_DESC), sizeof(D3D11_RASTERIZER_DESC), sizeof(D3D11_SAMPLER_DESC)}; rec_head(R_STATE, (uint32_t[]){o->id, t - T_BLEND}, 2, n[t - T_BLEND]); fwrite(&((state *)o)->x, 1, n[t - T_BLEND], rec_file); }
}
static void *rec_new(void *p)   // a finished object gets its number
{
    ob *o = p; if (!rec_on || !o) return p; pthread_mutex_lock(&rec_lock); if (++rec_ids >= rec_cap) { rec_cap = rec_cap ? rec_cap * 2 : 65536; rec_all = realloc(rec_all, rec_cap * sizeof *rec_all); } rec_all[rec_ids] = o; o->id = rec_ids; if (rec_live) rec_object(o); pthread_mutex_unlock(&rec_lock); return p;
}
static void rec_del(ob *o) { pthread_mutex_lock(&rec_lock); rec_all[o->id] = NULL; if (rec_live) rec_head(R_DESTROY, &o->id, 1, 0); pthread_mutex_unlock(&rec_lock); }
static void rec_slots(uint32_t what, uint32_t stage, void **slots, uint32_t max, uint32_t f, uint32_t n) { uint32_t w[4 + 128] = {what, stage, f, n}; if (f + (uint64_t)n > max) return; for (uint32_t i = 0; i < n; i++) w[4 + i] = ID(slots[f + i]); rec(R_SET, w, 4 + n, NULL, 0); }
static void rec_write(res *r, uint32_t i)   // at Unmap: the part that differs from what the recording has
{
    sub *s = &r->s[i]; size_t a = 0, b = s->size; uint8_t *m = s->mem; if (!s->old) { s->old = malloc(b); if (!s->old) return; } else { while (a + 4096 <= b && !memcmp(m + a, s->old + a, 4096)) a += 4096; while (a < b && m[a] == s->old[a]) a++; while (b >= a + 4096 && !memcmp(m + b - 4096, s->old + b - 4096, 4096)) b -= 4096; while (b > a && m[b - 1] == s->old[b - 1]) b--; }
    memcpy(s->old + a, m + a, b - a); RECD(R_WRITE, m + a, b - a, ID(r), i, s->how, (uint32_t)a, (uint32_t)(b - a));
}
static void rec_open(void)
{
    const char *e = getenv("F4_GFX_RECORD"); if (!e || rec_on) return; char p[512]; snprintf(p, sizeof p, "%s", e); char *k = strchr(p, ','); if (k) { *k = 0; sscanf(k + 1, "%u,%u", &rec_from, &rec_count); }
    if (!(rec_file = fopen(p, "wb"))) { f4_log("d3d11: cannot write %s\n", p); return; } setvbuf(rec_file, NULL, _IOFBF, 4 << 20); fwrite("F4GFXR1\n", 1, 8, rec_file); rec_on = 1; if (!rec_from) rec_live = 1; f4_log("d3d11: recording to %s from frame %u\n", p, rec_from);
}
static void GetDevice(void *p, ID3D11Device **out) { ob *o = p; while (o && o->type != T_DEVICE) o = o->parent; GIVE(out, o); }
#define CHILD (void *)QueryInterface, (void *)AddRef, (void *)Release, (void *)GetDevice, (void *)GetPrivateData, (void *)SetPrivateData, (void *)SetPrivateDataInterface
static void res_type(res *r, D3D11_RESOURCE_DIMENSION *out) { *out = r->o.type == T_BUFFER ? 1 : r->o.type - T_TEX1 + 2; }
static void res_setprio(res *r, UINT p) { r->prio = p; }
static UINT res_prio(res *r) { return r->prio; }
static void buf_desc(res *r, D3D11_BUFFER_DESC *d) { *d = (D3D11_BUFFER_DESC){r->w, r->usage, r->bind, r->cpu, r->misc, r->stride}; }
static void tex1_desc(res *r, D3D11_TEXTURE1D_DESC *d) { *d = (D3D11_TEXTURE1D_DESC){r->w, r->mips, r->array, r->format, r->usage, r->bind, r->cpu, r->misc}; }
static void tex2_desc(res *r, D3D11_TEXTURE2D_DESC *d) { *d = (D3D11_TEXTURE2D_DESC){r->w, r->h, r->mips, r->array, r->format, {r->samples, 0}, r->usage, r->bind, r->cpu, r->misc}; }
static void tex3_desc(res *r, D3D11_TEXTURE3D_DESC *d) { *d = (D3D11_TEXTURE3D_DESC){r->w, r->h, r->d, r->mips, r->format, r->usage, r->bind, r->cpu, r->misc}; }
#define RESV CHILD, (void *)res_type, (void *)res_setprio, (void *)res_prio
static void *const v_buf[] = {RESV, (void *)buf_desc}, *const v_tex1[] = {RESV, (void *)tex1_desc}, *const v_tex2[] = {RESV, (void *)tex2_desc}, *const v_tex3[] = {RESV, (void *)tex3_desc};
static HRESULT CreateBuffer(ob *dev, const D3D11_BUFFER_DESC *d, const D3D11_SUBRESOURCE_DATA *in, res **out)
{
    if (out) *out = NULL; if (!d) return E_INVALIDARG; IN("%u bytes usage %u bind %#x cpu %#x misc %#x stride %u%s", d->ByteWidth, d->Usage, d->BindFlags, d->CPUAccessFlags, d->MiscFlags, d->StructureByteStride, in ? " data" : "");
    if (!d->ByteWidth || !usage_ok(__func__, d->Usage, d->BindFlags, d->CPUAccessFlags, in && in->pSysMem)) { if (!d->ByteWidth) BAD("0 bytes"); return E_INVALIDARG; }
    if (d->BindFlags & D3D11_BIND_CONSTANT_BUFFER && (d->ByteWidth & 15 || d->ByteWidth > 65536 || d->BindFlags != D3D11_BIND_CONSTANT_BUFFER)) { BAD("constant buffer of %u bytes, bind %#x", d->ByteWidth, d->BindFlags); return E_INVALIDARG; }
    if (d->MiscFlags & D3D11_RESOURCE_MISC_BUFFER_STRUCTURED && (!d->StructureByteStride || d->StructureByteStride & 3 || d->StructureByteStride > 2048 || d->ByteWidth % d->StructureByteStride)) { BAD("structured buffer: %u bytes in steps of %u", d->ByteWidth, d->StructureByteStride); return E_INVALIDARG; }
    if (!out) return S_FALSE; res *r = make(v_buf, T_BUFFER, sizeof *r, dev); if (!r) return E_OUTOFMEMORY; r->o.end = res_end; r->w = d->ByteWidth; r->h = r->d = r->mips = r->array = r->samples = r->bw = r->bpb = 1; r->usage = d->Usage; r->bind = d->BindFlags; r->cpu = d->CPUAccessFlags; r->misc = d->MiscFlags; r->stride = d->StructureByteStride;
    r->nsub = 1; r->s = calloc(1, sizeof(sub)); r->s->w = d->ByteWidth; r->s->h = r->s->d = 1; r->s->row = r->s->slice = d->ByteWidth; r->s->size = d->ByteWidth; fill(r, in); *out = rec_new(r); return S_OK;
}
static HRESULT texture(const char *fn, ob *dev, uint32_t type, const void *v, uint32_t w, uint32_t h, uint32_t dep, uint32_t mips, uint32_t array, uint32_t format, uint32_t samples, uint32_t usage, uint32_t bind, uint32_t cpu, uint32_t misc, const D3D11_SUBRESOURCE_DATA *in, res **out)
{
    static uint32_t n; uint32_t bw, bpb = fmt(format, &bw); if (out) *out = NULL;
    if (!bpb) { bad(&n, fn, "format %u is unknown", format); return E_INVALIDARG; }
    if (!w || !h || !dep || !array || w > 16384 || h > 16384 || dep > 2048 || array > 2048 || !samples || samples > 8) { bad(&n, fn, "size %ux%ux%u, %u layers, %u samples", w, h, dep, array, samples); return E_INVALIDARG; }
    if (bw == 4 && (w & 3 || h & 3)) { bad(&n, fn, "a block format of %ux%u", w, h); return E_INVALIDARG; }
    if (misc & D3D11_RESOURCE_MISC_TEXTURECUBE && (array % 6 || w != h)) { bad(&n, fn, "cube map of %ux%u with %u layers", w, h, array); return E_INVALIDARG; }
    if (misc & D3D11_RESOURCE_MISC_GENERATE_MIPS && (bind & 0x28) != 0x28) { bad(&n, fn, "mip generation needs to be a shader resource and a target (bind %#x)", bind); return E_INVALIDARG; }
    if (bind & D3D11_BIND_DEPTH_STENCIL && bind & (D3D11_BIND_RENDER_TARGET | D3D11_BIND_UNORDERED_ACCESS)) { bad(&n, fn, "depth target with bind %#x", bind); return E_INVALIDARG; }
    if (!usage_ok(fn, usage, bind, cpu, in != NULL)) return E_INVALIDARG; if (!out) return S_FALSE;
    res *r = make(v, type, sizeof *r, dev); if (!r) return E_OUTOFMEMORY; r->o.end = res_end; r->w = w; r->h = h; r->d = dep; r->mips = mips; r->array = array; r->format = format; r->samples = samples; r->usage = usage; r->bind = bind; r->cpu = cpu; r->misc = misc; r->bw = bw; r->bpb = bpb;
    if (!res_layout(r)) { bad(&n, fn, "%u mips for %ux%ux%u", mips, w, h, dep); Release(r); return E_INVALIDARG; }
    fill(r, in); *out = rec_new(r); return S_OK;
}
static HRESULT CreateTexture1D(ob *dev, const D3D11_TEXTURE1D_DESC *d, const D3D11_SUBRESOURCE_DATA *in, res **out) { IN("%u format %u mips %u array %u", d->Width, d->Format, d->MipLevels, d->ArraySize); return texture(__func__, dev, T_TEX1, v_tex1, d->Width, 1, 1, d->MipLevels, d->ArraySize, d->Format, 1, d->Usage, d->BindFlags, d->CPUAccessFlags, d->MiscFlags, in, out); }
static HRESULT CreateTexture2D(ob *dev, const D3D11_TEXTURE2D_DESC *d, const D3D11_SUBRESOURCE_DATA *in, res **out) { IN("%ux%u format %u mips %u array %u samples %u usage %u bind %#x cpu %#x misc %#x", d->Width, d->Height, d->Format, d->MipLevels, d->ArraySize, d->SampleDesc.Count, d->Usage, d->BindFlags, d->CPUAccessFlags, d->MiscFlags); return texture(__func__, dev, T_TEX2, v_tex2, d->Width, d->Height, 1, d->MipLevels, d->ArraySize, d->Format, d->SampleDesc.Count, d->Usage, d->BindFlags, d->CPUAccessFlags, d->MiscFlags, in, out); }
static HRESULT CreateTexture3D(ob *dev, const D3D11_TEXTURE3D_DESC *d, const D3D11_SUBRESOURCE_DATA *in, res **out) { IN("%ux%ux%u format %u mips %u", d->Width, d->Height, d->Depth, d->Format, d->MipLevels); return texture(__func__, dev, T_TEX3, v_tex3, d->Width, d->Height, d->Depth, d->MipLevels, 1, d->Format, 1, d->Usage, d->BindFlags, d->CPUAccessFlags, d->MiscFlags, in, out); }
// ---- views
static void view_end(ob *o) { drop(((view *)o)->r); }
static void view_res(view *v, ID3D11Resource **out) { GIVE(out, v->r); }
static void srv_desc(view *v, D3D11_SHADER_RESOURCE_VIEW_DESC *d) { *d = v->x.s; }
static void uav_desc(view *v, D3D11_UNORDERED_ACCESS_VIEW_DESC *d) { *d = v->x.u; }
static void rtv_desc(view *v, D3D11_RENDER_TARGET_VIEW_DESC *d) { *d = v->x.t; }
static void dsv_desc(view *v, D3D11_DEPTH_STENCIL_VIEW_DESC *d) { *d = v->x.d; }
static void *const v_srv[] = {CHILD, (void *)view_res, (void *)srv_desc}, *const v_uav[] = {CHILD, (void *)view_res, (void *)uav_desc}, *const v_rtv[] = {CHILD, (void *)view_res, (void *)rtv_desc}, *const v_dsv[] = {CHILD, (void *)view_res, (void *)dsv_desc};
static view *view_make(const char *fn, uint32_t type, const void *v, res *r, uint32_t bind, const void *desc, size_t n, HRESULT *hr)
{
    static uint32_t c; *hr = E_INVALIDARG; if (!is(fn, r, T_BUFFER, T_TEX3)) { if (!r) bad(&c, fn, "no resource"); return NULL; }
    if (!(r->bind & bind)) { bad(&c, fn, "the %s was made with bind %#x, which lacks %#x", tname[r->o.type], r->bind, bind); return NULL; }
    if (!desc && r->o.type == T_BUFFER && !(r->misc & D3D11_RESOURCE_MISC_BUFFER_STRUCTURED)) { bad(&c, fn, "a plain buffer needs a description"); return NULL; }
    view *x = make(v, type, sizeof *x, r->o.parent); if (!x) { *hr = E_OUTOFMEMORY; return NULL; } x->r = r; hold(r); x->o.end = view_end; if (desc) memcpy(&x->x, desc, n); *hr = S_OK; return x;
}
static void mips_ok(const char *fn, res *r, uint32_t mip, uint32_t n, uint32_t first, uint32_t layers)
{
    static uint32_t c; if (r->o.type == T_BUFFER) return; if (mip >= r->mips || (n != ~0u && (n == 0 || mip + n > r->mips))) bad(&c, fn, "mips %u+%d of %u", mip, (int)n, r->mips); if (first >= r->array || (layers != ~0u && first + layers > r->array)) bad(&c, fn, "layers %u+%d of %u", first, (int)layers, r->array);
}
static void elems_ok(const char *fn, res *r, uint32_t first, uint32_t n, uint32_t format, int raw)
{
    static uint32_t c; uint32_t bw, sz = raw ? 4 : r->misc & D3D11_RESOURCE_MISC_BUFFER_STRUCTURED ? r->stride : fmt(format, &bw); if (r->o.type != T_BUFFER) { bad(&c, fn, "a buffer view of a %s", tname[r->o.type]); return; }
    if (raw && !(r->misc & D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS)) bad(&c, fn, "a raw view, but the buffer does not allow it"); if (!sz || !n || (uint64_t)(first + (uint64_t)n) * sz > r->w) bad(&c, fn, "elements %u+%u of %u bytes in a buffer of %u", first, n, sz, r->w);
}
static HRESULT CreateShaderResourceView(ob *dev, res *r, const D3D11_SHADER_RESOURCE_VIEW_DESC *d, view **out)
{
    IN("%p format %d dim %d", (void *)r, d ? (int)d->Format : -1, d ? (int)d->ViewDimension : -1); HRESULT h; if (out) *out = NULL; view *v = view_make(__func__, T_SRV, v_srv, r, D3D11_BIND_SHADER_RESOURCE, d, sizeof *d, &h); if (!v) return h; D3D11_SHADER_RESOURCE_VIEW_DESC *x = &v->x.s;
    if (!d) { x->Format = r->format; if (r->o.type == T_BUFFER) { x->ViewDimension = D3D11_SRV_DIMENSION_BUFFER; x->Buffer.NumElements = r->w / r->stride; } else { int arr = r->array > 1; x->ViewDimension = r->o.type == T_TEX1 ? arr ? D3D11_SRV_DIMENSION_TEXTURE1DARRAY : D3D11_SRV_DIMENSION_TEXTURE1D : r->o.type == T_TEX3 ? D3D11_SRV_DIMENSION_TEXTURE3D : r->misc & 4 ? D3D11_SRV_DIMENSION_TEXTURECUBE : arr ? D3D11_SRV_DIMENSION_TEXTURE2DARRAY : D3D11_SRV_DIMENSION_TEXTURE2D; x->Texture2DArray.MipLevels = r->mips; if (arr && !(r->misc & 4)) x->Texture2DArray.ArraySize = r->array; } }
    else {
        if (!x->Format) x->Format = r->format;
        switch (d->ViewDimension) {
        case D3D11_SRV_DIMENSION_BUFFER: elems_ok(__func__, r, d->Buffer.FirstElement, d->Buffer.NumElements, d->Format, 0); break; case D3D11_SRV_DIMENSION_BUFFEREX: elems_ok(__func__, r, d->BufferEx.FirstElement, d->BufferEx.NumElements, d->Format, d->BufferEx.Flags & 1); break;
        case D3D11_SRV_DIMENSION_TEXTURE1D: case D3D11_SRV_DIMENSION_TEXTURE2D: case D3D11_SRV_DIMENSION_TEXTURE3D: mips_ok(__func__, r, d->Texture2D.MostDetailedMip, d->Texture2D.MipLevels, 0, ~0u); break;
        case D3D11_SRV_DIMENSION_TEXTURECUBE: mips_ok(__func__, r, d->TextureCube.MostDetailedMip, d->TextureCube.MipLevels, 0, ~0u); if (!(r->misc & 4)) BAD("a cube view of a texture that is no cube map"); break;
        case D3D11_SRV_DIMENSION_TEXTURE1DARRAY: case D3D11_SRV_DIMENSION_TEXTURE2DARRAY: mips_ok(__func__, r, d->Texture2DArray.MostDetailedMip, d->Texture2DArray.MipLevels, d->Texture2DArray.FirstArraySlice, d->Texture2DArray.ArraySize); break;
        case D3D11_SRV_DIMENSION_TEXTURECUBEARRAY: mips_ok(__func__, r, d->TextureCubeArray.MostDetailedMip, d->TextureCubeArray.MipLevels, d->TextureCubeArray.First2DArrayFace, d->TextureCubeArray.NumCubes * 6); break; case D3D11_SRV_DIMENSION_TEXTURE2DMS: case D3D11_SRV_DIMENSION_TEXTURE2DMSARRAY: break; default: BAD("dimension %d", d->ViewDimension); } }
    if (out) *out = rec_new(v); else Release(v); return out ? S_OK : S_FALSE;
}
static HRESULT CreateUnorderedAccessView(ob *dev, res *r, const D3D11_UNORDERED_ACCESS_VIEW_DESC *d, view **out)
{
    IN("%p format %d dim %d", (void *)r, d ? (int)d->Format : -1, d ? (int)d->ViewDimension : -1); HRESULT h; if (out) *out = NULL; view *v = view_make(__func__, T_UAV, v_uav, r, D3D11_BIND_UNORDERED_ACCESS, d, sizeof *d, &h); if (!v) return h; D3D11_UNORDERED_ACCESS_VIEW_DESC *x = &v->x.u;
    if (!d) { x->Format = r->format; x->ViewDimension = r->o.type == T_BUFFER ? D3D11_UAV_DIMENSION_BUFFER : r->o.type == T_TEX3 ? D3D11_UAV_DIMENSION_TEXTURE3D : r->array > 1 ? D3D11_UAV_DIMENSION_TEXTURE2DARRAY : D3D11_UAV_DIMENSION_TEXTURE2D; if (r->o.type == T_BUFFER) x->Buffer.NumElements = r->w / r->stride; else if (r->o.type == T_TEX3) x->Texture3D.WSize = r->d; else if (r->array > 1) x->Texture2DArray.ArraySize = r->array; }
    else if (d->ViewDimension == D3D11_UAV_DIMENSION_BUFFER) elems_ok(__func__, r, d->Buffer.FirstElement, d->Buffer.NumElements, d->Format, d->Buffer.Flags & 1); else mips_ok(__func__, r, d->Texture2D.MipSlice, 1, 0, ~0u);
    if (out) *out = rec_new(v); else Release(v); return out ? S_OK : S_FALSE;
}
static HRESULT CreateRenderTargetView(ob *dev, res *r, const D3D11_RENDER_TARGET_VIEW_DESC *d, view **out)
{
    IN("%p format %d dim %d", (void *)r, d ? (int)d->Format : -1, d ? (int)d->ViewDimension : -1); HRESULT h; if (out) *out = NULL; view *v = view_make(__func__, T_RTV, v_rtv, r, D3D11_BIND_RENDER_TARGET, d, sizeof *d, &h); if (!v) return h; D3D11_RENDER_TARGET_VIEW_DESC *x = &v->x.t;
    if (!d) { x->Format = r->format; x->ViewDimension = r->o.type == T_TEX3 ? D3D11_RTV_DIMENSION_TEXTURE3D : r->array > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DARRAY : r->samples > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D; if (r->o.type == T_TEX3) x->Texture3D.WSize = r->d; else if (r->array > 1) x->Texture2DArray.ArraySize = r->array; }
    else if (d->ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2DARRAY) mips_ok(__func__, r, d->Texture2DArray.MipSlice, 1, d->Texture2DArray.FirstArraySlice, d->Texture2DArray.ArraySize); else if (d->ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2DMS) mips_ok(__func__, r, d->Texture2D.MipSlice, 1, 0, ~0u);
    if (out) *out = rec_new(v); else Release(v); return out ? S_OK : S_FALSE;
}
static HRESULT CreateDepthStencilView(ob *dev, res *r, const D3D11_DEPTH_STENCIL_VIEW_DESC *d, view **out)
{
    IN("%p format %d dim %d flags %d", (void *)r, d ? (int)d->Format : -1, d ? (int)d->ViewDimension : -1, d ? (int)d->Flags : 0); HRESULT h; if (out) *out = NULL; view *v = view_make(__func__, T_DSV, v_dsv, r, D3D11_BIND_DEPTH_STENCIL, d, sizeof *d, &h); if (!v) return h; D3D11_DEPTH_STENCIL_VIEW_DESC *x = &v->x.d;
    if (!d) { x->Format = r->format; x->ViewDimension = r->array > 1 ? D3D11_DSV_DIMENSION_TEXTURE2DARRAY : D3D11_DSV_DIMENSION_TEXTURE2D; if (r->array > 1) x->Texture2DArray.ArraySize = r->array; } else if (d->ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2DARRAY) mips_ok(__func__, r, d->Texture2DArray.MipSlice, 1, d->Texture2DArray.FirstArraySlice, d->Texture2DArray.ArraySize);
    uint32_t f = x->Format; if (f != 20 && f != 40 && f != 45 && f != 55) BAD("format %u is no depth format", f);
    if (out) *out = rec_new(v); else Release(v); return out ? S_OK : S_FALSE;
}
// ---- shaders and input layouts
static void shader_end(ob *o) { free(((shader *)o)->code); }
static void *const v_shader[] = {CHILD};
static const uint8_t *chunk(const uint8_t *c, size_t n, const char *t1, const char *t2)
{
    uint32_t k, o; if (n < 32) return NULL; memcpy(&k, c + 28, 4); if (k > 64 || 32 + 4 * (size_t)k > n) return NULL;
    for (uint32_t i = 0; i < k; i++) { memcpy(&o, c + 32 + 4 * i, 4); if ((size_t)o + 8 > n) return NULL; if (!memcmp(c + o, t1, 4) || (t2 && !memcmp(c + o, t2, 4))) return c + o; }
    return NULL;
}
static HRESULT shader_make(const char *fn, ob *dev, uint32_t type, uint32_t stage, const void *code, size_t n, void **out)
{
    static uint32_t b; const uint8_t *c = code, *x; uint32_t sz = 0, v = 0; if (out) *out = NULL; if (c && n >= 32) memcpy(&sz, c + 24, 4);
    if (!c || n < 32 || memcmp(c, "DXBC", 4) || sz > n || !(x = chunk(c, sz, "SHEX", "SHDR"))) { bad(&b, fn, "this is no compiled shader (%zu bytes)", n); return E_INVALIDARG; }
    memcpy(&v, x + 8, 4); if (v >> 16 != stage) { bad(&b, fn, "a shader of stage %u, not %u", v >> 16, stage); return E_INVALIDARG; } if (!out) return S_FALSE;
    shader *s = make(v_shader, type, sizeof *s, dev); if (!s) return E_OUTOFMEMORY; s->o.end = shader_end; s->size = sz; s->code = malloc(sz); memcpy(s->code, c, sz); memcpy(&s->hash, c + 4, 4); *out = rec_new(s); return S_OK;
}
#define SHADER(N, T, S) static HRESULT Create##N##Shader(ob *dev, const void *c, SIZE_T n, void *link, void **out) { IN("%zu bytes", (size_t)n); return shader_make(__func__, dev, T, S, c, n, out); }
SHADER(Vertex, T_VS, 1) SHADER(Geometry, T_GS, 2) SHADER(Pixel, T_PS, 0) SHADER(Hull, T_HS, 3) SHADER(Domain, T_DS, 4) SHADER(Compute, T_CS, 5)
static HRESULT CreateGeometryShaderWithStreamOutput(ob *dev, const void *c, SIZE_T n, const void *so, UINT ne, const UINT *st, UINT ns, UINT ras, void *link, void **out) { IN("%zu bytes", (size_t)n); if (out) *out = NULL; BAD("stream output is not there"); return E_NOTIMPL; }   // STUB: the game never asks
static HRESULT CreateClassLinkage(ob *dev, void **out) { IN(); static void *const v[] = {CHILD, NULL, NULL}; *out = make(v, T_LINKAGE, sizeof(ob), dev); return S_OK; }
typedef struct { ob o; uint32_t n; D3D11_INPUT_ELEMENT_DESC e[32]; } layout;
static HRESULT CreateInputLayout(ob *dev, const D3D11_INPUT_ELEMENT_DESC *e, UINT n, const void *code, SIZE_T size, layout **out)
{
    IN("%u elements", n); if (out) *out = NULL; if (n > 32 || (n && !e)) { BAD("%u elements", n); return E_INVALIDARG; } const uint8_t *c = code, *sg = c && size >= 32 ? chunk(c, size, "ISGN", "ISG1") : NULL; if (!sg) { BAD("no input signature"); return E_INVALIDARG; }
    uint32_t k; memcpy(&k, sg + 8, 4);
    for (uint32_t i = 0; i < k; i++) {
        uint32_t q[6]; memcpy(q, sg + 16 + 24 * i, 24); const char *nm = (const char *)sg + 8 + q[0]; int got = q[2] != 0; for (uint32_t j = 0; j < n; j++) got |= e[j].SemanticIndex == q[1] && !strcasecmp(e[j].SemanticName, nm);   // q[2]: a system value
        if (!got) { BAD("the shader reads %s%u, which is not in the layout", nm, q[1]); return E_INVALIDARG; }
    }
    for (uint32_t j = 0; j < n; j++) { uint32_t bw; if (!fmt(e[j].Format, &bw) || bw > 1 || e[j].InputSlot > 31) { BAD("%s: format %u, slot %u", e[j].SemanticName, e[j].Format, e[j].InputSlot); return E_INVALIDARG; } }
    if (!out) return S_FALSE; layout *l = make(v_shader, T_LAYOUT, sizeof *l, dev); if (!l) return E_OUTOFMEMORY; l->n = n; if (n) memcpy(l->e, e, n * sizeof *e);
    if (rec_on) { uint32_t z; memcpy(&z, c + 24, 4); uint32_t *b = l->o.blob = calloc(1, 8 + 56 * n + z); b[0] = n; b[1] = 56 * n + z; for (uint32_t j = 0; j < n; j++) { char *q = (char *)(b + 2) + 56 * j; strncpy(q, e[j].SemanticName, 31); uint32_t w[6] = {e[j].SemanticIndex, e[j].Format, e[j].InputSlot, e[j].AlignedByteOffset, e[j].InputSlotClass, e[j].InstanceDataStepRate}; memcpy(q + 32, w, 24); } memcpy((char *)(b + 2) + 56 * n, c, z); }
    *out = rec_new(l); return S_OK;
}
// ---- states and queries
static void blend_desc(state *s, D3D11_BLEND_DESC *d) { *d = s->x.b; }
static void depth_desc(state *s, D3D11_DEPTH_STENCIL_DESC *d) { *d = s->x.d; }
static void raster_desc(state *s, D3D11_RASTERIZER_DESC *d) { *d = s->x.r; }
static void sampler_desc(state *s, D3D11_SAMPLER_DESC *d) { *d = s->x.s; }
#define STATE(N, T, D, G, CHECK) static HRESULT Create##N##State(ob *dev, const D *d, state **out) { static void *const v[] = {CHILD, (void *)G}; IN(); if (out) *out = NULL; if (!d) return E_INVALIDARG; if (!(CHECK)) { BAD("a value is out of range"); return E_INVALIDARG; } if (!out) return S_FALSE; state *s = make(v, T, sizeof *s, dev); if (!s) return E_OUTOFMEMORY; memcpy(&s->x, d, sizeof *d); *out = rec_new(s); return S_OK; }
static int blend_ok(const D3D11_BLEND_DESC *d) { for (int i = 0; i < (d->IndependentBlendEnable ? 8 : 1); i++) { const D3D11_RENDER_TARGET_BLEND_DESC *t = &d->RenderTarget[i]; if (t->BlendEnable && (t->SrcBlend - 1u > 18 || t->DestBlend - 1u > 18 || t->BlendOp - 1u > 4 || t->SrcBlendAlpha - 1u > 18 || t->DestBlendAlpha - 1u > 18 || t->BlendOpAlpha - 1u > 4)) return 0; if (t->RenderTargetWriteMask > 15) return 0; } return 1; }
static int stencil_ok(const D3D11_DEPTH_STENCILOP_DESC *s) { return s->StencilFailOp - 1u < 8 && s->StencilDepthFailOp - 1u < 8 && s->StencilPassOp - 1u < 8 && s->StencilFunc - 1u < 8; }
STATE(Blend, T_BLEND, D3D11_BLEND_DESC, blend_desc, blend_ok(d))
STATE(DepthStencil, T_DEPTH, D3D11_DEPTH_STENCIL_DESC, depth_desc, d->DepthWriteMask < 2u && (!d->DepthEnable || d->DepthFunc - 1u < 8) && (!d->StencilEnable || (stencil_ok(&d->FrontFace) && stencil_ok(&d->BackFace))))
STATE(Rasterizer, T_RASTER, D3D11_RASTERIZER_DESC, raster_desc, (d->FillMode == 2 || d->FillMode == 3) && d->CullMode - 1u < 3)
STATE(Sampler, T_SAMPLER, D3D11_SAMPLER_DESC, sampler_desc, d->AddressU - 1u < 5 && d->AddressV - 1u < 5 && d->AddressW - 1u < 5 && d->MaxAnisotropy <= 16 && (!(d->Filter & 0x80) || d->ComparisonFunc - 1u < 8))
typedef struct { ob o; D3D11_QUERY_DESC d; int begun, ended; uint64_t at; } query;
static uint64_t now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000u + t.tv_nsec; }
static const uint8_t query_size[] = {4, 8, 8, 16, 88, 4, 16, 4, 16, 4, 16, 4, 16, 4, 16, 4};
static UINT query_bytes(query *q) { return query_size[q->d.Query]; }
static void query_desc(query *q, D3D11_QUERY_DESC *d) { *d = q->d; }
static void *const v_query[] = {CHILD, (void *)query_bytes, (void *)query_desc};
static HRESULT query_make(const char *fn, ob *dev, uint32_t type, const D3D11_QUERY_DESC *d, query **out) { static uint32_t n; if (out) *out = NULL; if (!d || d->Query >= sizeof query_size) { bad(&n, fn, "query %d", d ? (int)d->Query : -1); return E_INVALIDARG; } if (!out) return S_FALSE; query *q = make(v_query, type, sizeof *q, dev); if (!q) return E_OUTOFMEMORY; q->d = *d; *out = q; return S_OK; }
static HRESULT CreateQuery(ob *dev, const D3D11_QUERY_DESC *d, query **out) { IN("%d", d ? (int)d->Query : -1); return query_make(__func__, dev, T_QUERY, d, out); }
static HRESULT CreatePredicate(ob *dev, const D3D11_QUERY_DESC *d, query **out) { IN("%d", d ? (int)d->Query : -1); return query_make(__func__, dev, T_PREDICATE, d, out); }
// ---- the context
enum { S_VS, S_HS, S_DS, S_GS, S_PS, S_CS, STAGES };
typedef struct { ob o; int deferred; void *cb[STAGES][14], *srv[STAGES][128], *smp[STAGES][16], *sh[STAGES], *uav[64], *omuav[64], *vb[32], *so[4], *rtv[8], *dsv, *il, *ib, *blend, *depth, *raster, *pred; int predv;
    UINT stride[32], off[32], iboff, ibfmt, topo, ref, mask, nrtv, nvp, nsc; FLOAT factor[4]; D3D11_VIEWPORT vp[16]; D3D11_RECT sc[16]; } ctx;
static void set(void **slot, void *o) { hold(o); void *old = *slot; *slot = o; drop(old); }
static void sets(const char *fn, void **slots, uint32_t max, uint32_t first, uint32_t n, void *const *in, uint32_t lo, uint32_t hi, uint32_t bind)
{
    static uint32_t b; if (first > max || n > max - first) { bad(&b, fn, "slots %u+%u of %u", first, n, max); return; } if (n && !in) { if (lo != T_BUFFER) bad(&b, fn, "no list"); for (uint32_t i = 0; i < n; i++) set(&slots[first + i], NULL); return; }
    for (uint32_t i = 0; i < n; i++) { ob *o = is(fn, in[i], lo, hi); if (o && bind && !(((res *)o)->bind & bind)) bad(&b, fn, "slot %u: the buffer has bind %#x, which lacks %#x", first + i, ((res *)o)->bind, bind); set(&slots[first + i], o); }
}
static void bound(void **slots, uint32_t max, uint32_t first, uint32_t n, void **out) { for (uint32_t i = 0; out && i < n; i++) { void *o = first + i < max ? slots[first + i] : NULL; GIVE(&out[i], o); } }
#define STAGE(X) \
static void X##SetConstantBuffers(ctx *c, UINT f, UINT n, void *const *p) { IN("%u+%u %p", f, n, n && p ? p[0] : NULL); sets(__func__, c->cb[S_##X], 14, f, n, p, T_BUFFER, T_BUFFER, D3D11_BIND_CONSTANT_BUFFER); if (rec_live) rec_slots(0, S_##X, c->cb[S_##X], 14, f, n); } \
static void X##SetShaderResources(ctx *c, UINT f, UINT n, void *const *p) { IN("%u+%u %p", f, n, n && p ? p[0] : NULL); sets(__func__, c->srv[S_##X], 128, f, n, p, T_SRV, T_SRV, 0); if (rec_live) rec_slots(1, S_##X, c->srv[S_##X], 128, f, n); } \
static void X##SetSamplers(ctx *c, UINT f, UINT n, void *const *p) { IN("%u+%u %p", f, n, n && p ? p[0] : NULL); sets(__func__, c->smp[S_##X], 16, f, n, p, T_SAMPLER, T_SAMPLER, 0); if (rec_live) rec_slots(2, S_##X, c->smp[S_##X], 16, f, n); } \
static void X##SetShader(ctx *c, void *s, void *const *ci, UINT nci) { IN("%p %08x", s, s ? ((shader *)s)->hash : 0); set(&c->sh[S_##X], IS(s, T_##X, T_##X)); if (nci) BAD("class instances"); REC(R_SETSHADER, S_##X, ID(c->sh[S_##X])); } \
static void X##GetConstantBuffers(ctx *c, UINT f, UINT n, void **p) { IN(); bound(c->cb[S_##X], 14, f, n, p); } \
static void X##GetShaderResources(ctx *c, UINT f, UINT n, void **p) { IN(); bound(c->srv[S_##X], 128, f, n, p); } \
static void X##GetSamplers(ctx *c, UINT f, UINT n, void **p) { IN(); bound(c->smp[S_##X], 16, f, n, p); } \
static void X##GetShader(ctx *c, void **s, void **ci, UINT *nci) { IN(); if (s) GIVE(s, c->sh[S_##X]); if (nci) *nci = 0; }
STAGE(VS) STAGE(HS) STAGE(DS) STAGE(GS) STAGE(PS) STAGE(CS)
static void IASetInputLayout(ctx *c, void *l) { IN("%p", l); set(&c->il, IS(l, T_LAYOUT, T_LAYOUT)); REC(R_LAYOUT_SET, ID(c->il)); }
static void IASetVertexBuffers(ctx *c, UINT f, UINT n, void *const *p, const UINT *st, const UINT *of) { IN("%u+%u %p stride %u offset %u", f, n, n && p ? p[0] : NULL, n && st ? *st : 0, n && of ? *of : 0); sets(__func__, c->vb, 32, f, n, p, T_BUFFER, T_BUFFER, D3D11_BIND_VERTEX_BUFFER); for (UINT i = 0; i < n && f + i < 32; i++) { c->stride[f + i] = st ? st[i] : 0; c->off[f + i] = of ? of[i] : 0; if (c->stride[f + i] > 2048) BAD("stride %u", st[i]); } if (rec_live && n <= 32 && f + n <= 32) { uint32_t w[2 + 96] = {f, n}; for (UINT i = 0; i < n; i++) { w[2 + 3 * i] = ID(c->vb[f + i]); w[3 + 3 * i] = c->stride[f + i]; w[4 + 3 * i] = c->off[f + i]; } rec(R_VERTEX, w, 2 + 3 * n, NULL, 0); } }
static void IASetIndexBuffer(ctx *c, void *b, DXGI_FORMAT f, UINT o) { IN("%p format %u offset %u", b, f, o); res *r = (res *)IS(b, T_BUFFER, T_BUFFER); if (r && (!(r->bind & D3D11_BIND_INDEX_BUFFER) || (f != DXGI_FORMAT_R16_UINT && f != DXGI_FORMAT_R32_UINT) || o >= r->w)) BAD("bind %#x, format %u, offset %u of %u", r->bind, f, o, r->w); set(&c->ib, r); c->ibfmt = f; c->iboff = o; REC(R_INDEX, ID(r), f, o); }
static void IASetPrimitiveTopology(ctx *c, D3D11_PRIMITIVE_TOPOLOGY t) { IN("%u", t); if (t > 64 || (t > 5 && t < 10) || (t > 13 && t < 33)) BAD("topology %u", t); c->topo = t; REC(R_TOPOLOGY, t); }
static int map_free(ctx *c, const char *fn, void *p, const char *what) { static uint32_t n; res *r = p; if (r && r->s[0].mapped) { bad(&n, fn, "a %s in use is still mapped", what); return 0; } return 1; }
static void draw_ok(ctx *c, const char *fn, uint32_t indices, uint32_t first, int indexed, int patches)
{
    static uint32_t b; int any = c->dsv != NULL || c->so[0] || c->omuav[0]; for (int i = 0; i < 8; i++) any |= c->rtv[i] != NULL;
    if (!c->sh[S_VS]) bad(&b, fn, "no vertex shader"); if (!any) bad(&b, fn, "no target"); if (!c->topo) bad(&b, fn, "no topology"); if (!c->nvp) bad(&b, fn, "no viewport"); if (!c->sh[S_HS] != !c->sh[S_DS]) bad(&b, fn, "a hull shader without a domain shader, or the other way round"); if (c->sh[S_HS] && c->topo < 33) bad(&b, fn, "tessellation with topology %u", c->topo);
    if (indexed) { res *r = c->ib; if (!r) bad(&b, fn, "no index buffer"); else { uint32_t z = c->ibfmt == DXGI_FORMAT_R32_UINT ? 4 : 2; if (c->iboff + (uint64_t)(first + (uint64_t)indices) * z > r->w) bad(&b, fn, "indices %u+%u at %u in a buffer of %u bytes", first, indices, c->iboff, r->w); map_free(c, fn, r, "index buffer"); } }
    if (c->il) { layout *l = c->il; for (uint32_t i = 0; i < l->n; i++) { res *r = c->vb[l->e[i].InputSlot]; if (!r) { bad(&b, fn, "%s%u reads vertex buffer %u, which is not set", l->e[i].SemanticName, l->e[i].SemanticIndex, l->e[i].InputSlot); break; } map_free(c, fn, r, "vertex buffer"); } }
    for (int i = 0; i < 14; i++) { map_free(c, fn, c->cb[S_VS][i], "constant buffer"); map_free(c, fn, c->cb[S_PS][i], "constant buffer"); }
}
// STUB: the draws and dispatches only check their arguments; the game sees no picture, and compute shaders leave their buffers unchanged
// F4_GFX_OFFSCREEN=1: draws into square targets (composed textures: faces, shadows, cube maps) are counted, one line for each target and shader when a new one appears and when the count of an old one has grown (once in 600 frames)
static void offscreen(ctx *c)
{
    static int on = -1; if (on < 0) on = getenv("F4_GFX_OFFSCREEN") != NULL; if (!on) return; view *v = c->rtv[0]; if (!v || !v->r || v->r->w != v->r->h || v->r->w < 64) return; res *r = v->r;
    static struct { uint32_t id; void *ps; uint32_t w, fmt, mips, n, first, last, told, lines; res *tex; } t[4096]; static int nt; static pthread_mutex_t l = PTHREAD_MUTEX_INITIALIZER; pthread_mutex_lock(&l); int i = 0; while (i < nt && (t[i].tex != r || t[i].ps != c->sh[S_PS] || t[i].w != r->w || t[i].fmt != r->format)) i++;
    if (i == nt && nt < 4096) { t[nt].tex = r; t[nt].ps = c->sh[S_PS]; t[nt].w = r->w; t[nt].fmt = r->format; t[nt].mips = r->mips; t[nt].first = f4_null_frame; nt++; }
    if (i < 4096) { t[i].n++; if (t[i].n < 13 || t[i].last != f4_null_frame && t[i].lines++ < 12) { t[i].told = f4_null_frame; uint32_t h = c->sh[S_PS] ? ((shader *)c->sh[S_PS])->hash : 0; f4_log("offscreen: frame %u target %p %ux%u format %u mips %u shader %08x: draw %u (first in frame %u), textures %p %p %p\n", f4_null_frame, (void *)r, r->w, r->h, r->format, r->mips, h, t[i].n, t[i].first, c->srv[S_PS][0], c->srv[S_PS][1], c->srv[S_PS][2]); } t[i].last = f4_null_frame; }
    pthread_mutex_unlock(&l);
}
static void DrawIndexed(ctx *c, UINT n, UINT f, INT b) { IN("%u from %u base %d", n, f, b); offscreen(c); draw_ok(c, __func__, n, f, 1, 0); REC(R_DRAW, 1, n, 1, f, b, 0); }
static void Draw(ctx *c, UINT n, UINT f) { IN("%u from %u", n, f); offscreen(c); draw_ok(c, __func__, n, f, 0, 0); REC(R_DRAW, 0, n, 1, f, 0, 0); }
static void DrawIndexedInstanced(ctx *c, UINT n, UINT k, UINT f, INT b, UINT fi) { IN("%u x %u from %u base %d", n, k, f, b); offscreen(c); draw_ok(c, __func__, n, f, 1, 0); REC(R_DRAW, 3, n, k, f, b, fi); }
static void DrawInstanced(ctx *c, UINT n, UINT k, UINT f, UINT fi) { IN("%u x %u from %u", n, k, f); draw_ok(c, __func__, n, f, 0, 0); REC(R_DRAW, 2, n, k, f, 0, fi); }
static void DrawAuto(ctx *c) { IN(); draw_ok(c, __func__, 0, 0, 0, 0); }
static void indirect(const char *fn, void *p, UINT o, uint32_t n) { static uint32_t b; res *r = (res *)is(fn, p, T_BUFFER, T_BUFFER); if (!r || !(r->misc & D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS) || o & 3 || o + n > r->w) bad(&b, fn, "arguments at %u", o); }
static void DrawIndexedInstancedIndirect(ctx *c, void *p, UINT o) { IN("%p+%u", p, o); indirect(__func__, p, o, 20); draw_ok(c, __func__, 0, 0, 1, 0); }
static void DrawInstancedIndirect(ctx *c, void *p, UINT o) { IN("%p+%u", p, o); indirect(__func__, p, o, 16); draw_ok(c, __func__, 0, 0, 0, 0); }
static void Dispatch(ctx *c, UINT x, UINT y, UINT z) { IN("%u %u %u", x, y, z); if (!c->sh[S_CS]) BAD("no compute shader"); if (x > 65535 || y > 65535 || z > 65535) BAD("%u %u %u groups", x, y, z); REC(R_DISPATCH, x, y, z); for (int i = 0; i < 14; i++) map_free(c, __func__, c->cb[S_CS][i], "constant buffer"); }
static void DispatchIndirect(ctx *c, void *p, UINT o) { IN("%p+%u", p, o); if (!c->sh[S_CS]) BAD("no compute shader"); indirect(__func__, p, o, 12); }
static HRESULT Map(ctx *c, void *p, UINT i, D3D11_MAP t, UINT fl, D3D11_MAPPED_SUBRESOURCE *out)
{
    IN("%p %u type %u flags %#x", p, i, t, fl); if (out) memset(out, 0, sizeof *out); res *r = (res *)IS(p, T_BUFFER, T_TEX3); if (!r || i >= r->nsub) { BAD("resource %p, part %u", p, i); return E_INVALIDARG; }
    int rd = t == D3D11_MAP_READ || t == D3D11_MAP_READ_WRITE, wr = t >= D3D11_MAP_WRITE && t <= D3D11_MAP_WRITE_NO_OVERWRITE, dis = t == D3D11_MAP_WRITE_DISCARD || t == D3D11_MAP_WRITE_NO_OVERWRITE; if (t < 1 || t > 5) { BAD("type %u", t); return E_INVALIDARG; }
    if ((rd && !(r->cpu & D3D11_CPU_ACCESS_READ)) || (wr && !(r->cpu & D3D11_CPU_ACCESS_WRITE)) || (dis && r->usage != D3D11_USAGE_DYNAMIC) || (!dis && r->usage != D3D11_USAGE_STAGING)) { BAD("type %u on usage %u cpu %#x", t, r->usage, r->cpu); return E_INVALIDARG; }
    if (t == D3D11_MAP_WRITE_NO_OVERWRITE && !(r->bind & 3) && r->bind) { BAD("no-overwrite on bind %#x needs Direct3D 11.1", r->bind); return E_INVALIDARG; }
    if (__atomic_exchange_n(&r->s[i].mapped, 1, __ATOMIC_ACQ_REL)) { BAD("%s %p part %u is mapped already", tname[r->o.type], p, i); return E_INVALIDARG; }
    r->s[i].how = t; uint8_t *m = mem(r, i); if (out) { out->pData = m; out->RowPitch = r->s[i].row; out->DepthPitch = r->s[i].slice; } return S_OK;
}
static void Unmap(ctx *c, void *p, UINT i) { IN("%p %u", p, i); res *r = (res *)IS(p, T_BUFFER, T_TEX3); if (!r || i >= r->nsub || !__atomic_exchange_n(&r->s[i].mapped, 0, __ATOMIC_ACQ_REL)) BAD("%p part %u was not mapped", p, i); else if (rec_live && r->s[i].how != D3D11_MAP_READ) rec_write(r, i); }
static void Begin(ctx *c, query *q) { IN("%p", (void *)q); if (!IS(q, T_QUERY, T_PREDICATE)) return; if (q->d.Query == D3D11_QUERY_EVENT || q->d.Query == D3D11_QUERY_TIMESTAMP) BAD("query type %u has no beginning", q->d.Query); q->begun = 1; q->ended = 0; }
static void End(ctx *c, query *q) { IN("%p", (void *)q); if (!IS(q, T_QUERY, T_PREDICATE)) return; if (q->d.Query != D3D11_QUERY_EVENT && q->d.Query != D3D11_QUERY_TIMESTAMP && !q->begun) BAD("a query of type %u that was not begun", q->d.Query); q->begun = 0; q->ended = 1; q->at = now_ns(); }
static HRESULT GetData(ctx *c, query *q, void *d, UINT n, UINT fl)
{
    IN("%p %u bytes flags %u", (void *)q, n, fl); if (!IS(q, T_QUERY, T_PREDICATE)) return E_INVALIDARG; if (!q->ended) { BAD("a query of type %u that was not ended", q->d.Query); return DXGI_ERROR_INVALID_CALL; } if (d && n != query_size[q->d.Query]) { BAD("%u bytes for a query of type %u", n, q->d.Query); return E_INVALIDARG; }
    if (!d) return S_OK; memset(d, 0, n); switch (q->d.Query) { case D3D11_QUERY_EVENT: case D3D11_QUERY_OCCLUSION_PREDICATE: *(int32_t *)d = 1; break; case D3D11_QUERY_OCCLUSION: *(uint64_t *)d = 10000; break;   // everything counts as visible
    case D3D11_QUERY_TIMESTAMP: *(uint64_t *)d = q->at; break; case D3D11_QUERY_TIMESTAMP_DISJOINT: *(uint64_t *)d = 1000000000u; break; default: break; } return S_OK;
}
static void SetPredication(ctx *c, void *p, BOOL v) { IN("%p", p); set(&c->pred, IS(p, T_PREDICATE, T_PREDICATE)); c->predv = v; }
static void targets(const char *fn, ctx *c, UINT n, void *const *p, void *ds)
{
    static uint32_t b; if (n > 8) { bad(&b, fn, "%u targets", n); return; } uint32_t w = 0, h = 0;
    for (UINT i = 0; i < 8; i++) { view *v = i < n && p ? (view *)is(fn, p[i], T_RTV, T_RTV) : NULL; if (v) { uint32_t m = v->x.t.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2DMS ? 0 : v->x.t.Texture2D.MipSlice, vw = less(v->r->w, m), vh = less(v->r->h, m); if (w && (vw != w || vh != h)) bad(&b, fn, "targets of %ux%u and %ux%u together", w, h, vw, vh); w = vw; h = vh; } set(&c->rtv[i], v); }
    view *d = (view *)is(fn, ds, T_DSV, T_DSV); if (d && w && (d->r->w < w || d->r->h < h)) bad(&b, fn, "a depth target of %ux%u for %ux%u", d->r->w, d->r->h, w, h); set(&c->dsv, d); c->nrtv = n; REC(R_TARGETS, n, ID(c->rtv[0]), ID(c->rtv[1]), ID(c->rtv[2]), ID(c->rtv[3]), ID(c->rtv[4]), ID(c->rtv[5]), ID(c->rtv[6]), ID(c->rtv[7]), ID(d));
}
static void OMSetRenderTargets(ctx *c, UINT n, void *const *p, void *ds) { IN("%u %p depth %p", n, n && p ? p[0] : NULL, ds); targets(__func__, c, n, p, ds); for (int i = 0; i < 64; i++) if (c->omuav[i]) set(&c->omuav[i], NULL); }
static void OMSetRenderTargetsAndUnorderedAccessViews(ctx *c, UINT n, void *const *p, void *ds, UINT f, UINT nu, void *const *u, const UINT *ic) { IN("%u depth %p uav %u+%u", n, ds, f, nu); if (n != ~0u) targets(__func__, c, n, p, ds); if (nu != ~0u) sets(__func__, c->omuav, 64, f, nu, u, T_UAV, T_UAV, 0); }
static void OMSetBlendState(ctx *c, void *s, const FLOAT f[4], UINT m) { IN("%p mask %#x", s, m); set(&c->blend, IS(s, T_BLEND, T_BLEND)); for (int i = 0; i < 4; i++) c->factor[i] = f ? f[i] : 1; c->mask = m; REC(R_BLEND, ID(c->blend), bits(c->factor[0]), bits(c->factor[1]), bits(c->factor[2]), bits(c->factor[3]), m); }
static void OMSetDepthStencilState(ctx *c, void *s, UINT r) { IN("%p ref %u", s, r); set(&c->depth, IS(s, T_DEPTH, T_DEPTH)); c->ref = r; REC(R_DEPTH, ID(c->depth), r); }
static void SOSetTargets(ctx *c, UINT n, void *const *p, const UINT *o) { IN("%u", n); void *no[4] = {0}; sets(__func__, c->so, 4, 0, 4, no, T_BUFFER, T_BUFFER, 0); sets(__func__, c->so, 4, 0, n, p, T_BUFFER, T_BUFFER, D3D11_BIND_STREAM_OUTPUT); }
static void RSSetState(ctx *c, void *s) { IN("%p", s); set(&c->raster, IS(s, T_RASTER, T_RASTER)); REC(R_RASTER, ID(c->raster)); }
static void RSSetViewports(ctx *c, UINT n, const D3D11_VIEWPORT *v) { IN("%u %gx%g at %g,%g", n, n && v ? v->Width : 0, n && v ? v->Height : 0, n && v ? v->TopLeftX : 0, n && v ? v->TopLeftY : 0); if (n > 16 || (n && !v)) { BAD("%u", n); return; } for (UINT i = 0; i < n; i++) if (!(v[i].Width >= 0 && v[i].Height >= 0 && v[i].MinDepth >= 0 && v[i].MaxDepth <= 1 && v[i].MinDepth <= v[i].MaxDepth)) BAD("%gx%g depth %g to %g", v[i].Width, v[i].Height, v[i].MinDepth, v[i].MaxDepth); if (n) memcpy(c->vp, v, n * sizeof *v); c->nvp = n; RECD(R_VIEWPORTS, c->vp, n * sizeof *v, n); }
static void RSSetScissorRects(ctx *c, UINT n, const D3D11_RECT *r) { IN("%u", n); if (n > 16 || (n && !r)) { BAD("%u", n); return; } if (n) memcpy(c->sc, r, n * sizeof *r); c->nsc = n; RECD(R_SCISSORS, c->sc, n * sizeof *r, n); }
// copies
static void copy_box(const char *fn, res *d, uint32_t di, uint32_t x, uint32_t y, uint32_t z, const uint8_t *from, uint32_t row, size_t slice, uint32_t w, uint32_t h, uint32_t dep)   // w, h in texels
{
    static uint32_t b; sub *t = &d->s[di]; if (x % d->bw || y % d->bw || (uint64_t)x + w > ((uint64_t)t->w + d->bw - 1) / d->bw * d->bw || (uint64_t)y + h > ((uint64_t)t->h + d->bw - 1) / d->bw * d->bw || (uint64_t)z + dep > t->d) { bad(&b, fn, "%ux%ux%u at %u,%u,%u in %ux%ux%u", w, h, dep, x, y, z, t->w, t->h, t->d); return; }
    uint32_t rows = (h + d->bw - 1) / d->bw, n = (w + d->bw - 1) / d->bw * d->bpb * d->samples; uint8_t *to = mem(d, di) + (size_t)z * t->slice + (size_t)(y / d->bw) * t->row + (size_t)(x / d->bw) * d->bpb * d->samples;
    for (uint32_t k = 0; k < dep; k++) for (uint32_t j = 0; j < rows; j++) memmove(to + (size_t)k * t->slice + (size_t)j * t->row, from + k * slice + (size_t)j * row, n);
}
static int copy_ok(const char *fn, res *d, res *s) { static uint32_t b; if (!is(fn, d, T_BUFFER, T_TEX3) || !is(fn, s, T_BUFFER, T_TEX3)) { bad(&b, fn, "from %p to %p", (void *)s, (void *)d); return 0; } if (d->o.type != s->o.type || d->bpb != s->bpb || d->samples != s->samples || d->usage == D3D11_USAGE_IMMUTABLE || d->usage == D3D11_USAGE_DYNAMIC && 0) { bad(&b, fn, "a %s of format %u into a %s of format %u, usage %u", tname[s->o.type], s->format, tname[d->o.type], d->format, d->usage); return 0; } return 1; }
static void CopySubresourceRegion(ctx *c, res *d, UINT di, UINT x, UINT y, UINT z, res *s, UINT si, const D3D11_BOX *box)
{
    IN("%p %u at %u,%u,%u from %p %u%s", (void *)d, di, x, y, z, (void *)s, si, box ? " box" : ""); if (!copy_ok(__func__, d, s)) return; if (di >= d->nsub || si >= s->nsub) { BAD("part %u of %u to %u of %u", si, s->nsub, di, d->nsub); return; } if (d == s && di == si) { BAD("a part onto itself"); return; }
    sub *f = &s->s[si]; D3D11_BOX b = box ? *box : (D3D11_BOX){0, 0, 0, f->w, f->h, f->d}; if (b.left >= b.right || b.top >= b.bottom || b.front >= b.back) return; if (b.right > (f->w + s->bw - 1) / s->bw * s->bw || b.bottom > (f->h + s->bw - 1) / s->bw * s->bw || b.back > f->d || b.left % s->bw || b.top % s->bw) { BAD("box %u,%u,%u to %u,%u,%u in %ux%ux%u", b.left, b.top, b.front, b.right, b.bottom, b.back, f->w, f->h, f->d); return; }
    REC(R_COPY_REGION, ID(d), di, x, y, z, ID(s), si, box != NULL, b.left, b.top, b.front, b.right, b.bottom, b.back);
    if (!f->mem && !d->s[di].mem) return;   // nobody ever wrote or read either of them
    copy_box(__func__, d, di, x, y, z, mem(s, si) + (size_t)b.front * f->slice + (size_t)(b.top / s->bw) * f->row + (size_t)(b.left / s->bw) * s->bpb * s->samples, f->row, f->slice, b.right - b.left, b.bottom - b.top, b.back - b.front);
}
static void CopyResource(ctx *c, res *d, res *s) { IN("%p from %p", (void *)d, (void *)s); if (!copy_ok(__func__, d, s) || d == s) return; if (d->nsub != s->nsub || d->w != s->w || d->h != s->h || d->d != s->d) { BAD("%ux%ux%u with %u parts into %ux%ux%u with %u", s->w, s->h, s->d, s->nsub, d->w, d->h, d->d, d->nsub); return; } REC(R_COPY, ID(d), ID(s)); for (uint32_t i = 0; i < d->nsub; i++) if (s->s[i].mem || d->s[i].mem) memcpy(mem(d, i), mem(s, i), d->s[i].size); }
static void UpdateSubresource(ctx *c, res *d, UINT i, const D3D11_BOX *b, const void *src, UINT row, UINT slice)
{
    IN("%p %u%s", (void *)d, i, b ? " box" : ""); if (!IS(d, T_BUFFER, T_TEX3) || i >= d->nsub || !src) { BAD("%p part %u from %p", (void *)d, i, src); return; } if (d->usage != D3D11_USAGE_DEFAULT) { BAD("usage %u", d->usage); return; }
    sub *s = &d->s[i]; if (b && (b->left >= b->right || b->top >= b->bottom || b->front >= b->back)) return; if (d->o.type == T_BUFFER) { uint32_t f = b ? b->left : 0, e = b ? b->right : d->w; if (e > d->w) { BAD("bytes %u to %u of %u", f, e, d->w); return; } RECD(R_UPDATE, src, e - f, ID(d), 0, 1, f, 0, 0, e, 1, 1); memcpy(mem(d, 0) + f, src, e - f); return; }
    D3D11_BOX q = b ? *b : (D3D11_BOX){0, 0, 0, s->w, s->h, s->d}; if (rec_live) { uint32_t bw = (q.right - q.left + d->bw - 1) / d->bw * d->bpb, bh = (q.bottom - q.top + d->bw - 1) / d->bw, bd = q.back - q.front; uint8_t *tight = malloc((size_t)bw * bh * bd); for (uint32_t k = 0; k < bd; k++) for (uint32_t j = 0; j < bh; j++) memcpy(tight + ((size_t)k * bh + j) * bw, (const uint8_t *)src + (size_t)k * slice + (size_t)j * row, bw); RECD(R_UPDATE, tight, (size_t)bw * bh * bd, ID(d), i, b != NULL, q.left, q.top, q.front, q.right, q.bottom, q.back); free(tight); }
    copy_box(__func__, d, i, q.left, q.top, q.front, src, row, slice, q.right - q.left, q.bottom - q.top, q.back - q.front);
}
static void CopyStructureCount(ctx *c, res *d, UINT o, view *u) { IN(); if (!IS(d, T_BUFFER, T_BUFFER) || !IS(u, T_UAV, T_UAV) || o + 4 > d->w) BAD("arguments"); else memset(mem(d, 0) + o, 0, 4); }
// STUB: clears, mips and resolves are only checked; a read back shows what was there before
static void ClearRenderTargetView(ctx *c, void *v, const FLOAT f[4]) { IN("%p %g %g %g %g", v, f[0], f[1], f[2], f[3]); if (!IS(v, T_RTV, T_RTV)) BAD("no target"); else REC(R_CLEAR_RT, ID(v), bits(f[0]), bits(f[1]), bits(f[2]), bits(f[3])); }
static void ClearUnorderedAccessViewUint(ctx *c, void *v, const UINT f[4]) { IN("%p", v); if (!IS(v, T_UAV, T_UAV)) BAD("no view"); else REC(R_CLEAR_UAV, ID(v), 0, f[0], f[1], f[2], f[3]); }
static void ClearUnorderedAccessViewFloat(ctx *c, void *v, const FLOAT f[4]) { IN("%p", v); if (!IS(v, T_UAV, T_UAV)) BAD("no view"); else REC(R_CLEAR_UAV, ID(v), 1, bits(f[0]), bits(f[1]), bits(f[2]), bits(f[3])); }
static void ClearDepthStencilView(ctx *c, void *v, UINT fl, FLOAT d, UINT8 s) { IN("%p flags %u depth %g stencil %u", v, fl, d, s); if (!IS(v, T_DSV, T_DSV) || !(fl & 3) || fl > 3 || !(d >= 0 && d <= 1)) BAD("%p flags %u depth %g", v, fl, d); else REC(R_CLEAR_DS, ID(v), fl, bits(d), s); }
static void GenerateMips(ctx *c, view *v) { IN("%p", (void *)v); if (!IS(v, T_SRV, T_SRV) || !(v->r->misc & D3D11_RESOURCE_MISC_GENERATE_MIPS)) BAD("the texture was not made for it"); else REC(R_MIPS, ID(v)); }
static void ResolveSubresource(ctx *c, res *d, UINT di, res *s, UINT si, DXGI_FORMAT f) { IN("%p %u from %p %u", (void *)d, di, (void *)s, si); if (!IS(d, T_TEX2, T_TEX2) || !IS(s, T_TEX2, T_TEX2) || di >= d->nsub || si >= s->nsub || s->samples < 2 || d->samples != 1) BAD("%p from %p", (void *)d, (void *)s); else REC(R_RESOLVE, ID(d), di, ID(s), si, f); }
static void SetResourceMinLOD(ctx *c, void *r, FLOAT f) { IN(); }
static FLOAT GetResourceMinLOD(ctx *c, void *r) { IN(); return 0; }
static void ExecuteCommandList(ctx *c, void *l, BOOL keep) { IN("%p", l); if (!IS(l, T_LIST, T_LIST) || c->deferred) BAD("no command list"); }   // STUB: a deferred context's copies and maps took effect when they were called
static void CSSetUnorderedAccessViews(ctx *c, UINT f, UINT n, void *const *p, const UINT *ic) { IN("%u+%u %p", f, n, n && p ? p[0] : NULL); if (f + (uint64_t)n > 8) BAD("slots %u+%u; feature level 11.0 has 8", f, n); sets(__func__, c->uav, 64, f, n, p, T_UAV, T_UAV, 0); if (rec_live) rec_slots(3, S_CS, c->uav, 64, f, n); }
static void CSGetUnorderedAccessViews(ctx *c, UINT f, UINT n, void **p) { IN(); bound(c->uav, 64, f, n, p); }
static void IAGetInputLayout(ctx *c, void **o) { IN(); GIVE(o, c->il); }
static void IAGetVertexBuffers(ctx *c, UINT f, UINT n, void **p, UINT *st, UINT *of) { IN(); bound(c->vb, 32, f, n, p); for (UINT i = 0; i < n && f + i < 32; i++) { if (st) st[i] = c->stride[f + i]; if (of) of[i] = c->off[f + i]; } }
static void IAGetIndexBuffer(ctx *c, void **b, DXGI_FORMAT *f, UINT *o) { IN(); if (b) GIVE(b, c->ib); if (f) *f = c->ibfmt; if (o) *o = c->iboff; }
static void IAGetPrimitiveTopology(ctx *c, D3D11_PRIMITIVE_TOPOLOGY *t) { IN(); *t = c->topo; }
static void GetPredication(ctx *c, void **p, BOOL *v) { IN(); if (p) GIVE(p, c->pred); if (v) *v = c->predv; }
static void OMGetRenderTargets(ctx *c, UINT n, void **p, void **d) { IN("%u", n); bound(c->rtv, 8, 0, n, p); if (d) GIVE(d, c->dsv); }
static void OMGetRenderTargetsAndUnorderedAccessViews(ctx *c, UINT n, void **p, void **d, UINT f, UINT nu, void **u) { IN(); bound(c->rtv, 8, 0, n, p); if (d) GIVE(d, c->dsv); bound(c->omuav, 64, f, nu, u); }
static void OMGetBlendState(ctx *c, void **s, FLOAT f[4], UINT *m) { IN(); if (s) GIVE(s, c->blend); if (f) memcpy(f, c->factor, 16); if (m) *m = c->mask; }
static void OMGetDepthStencilState(ctx *c, void **s, UINT *r) { IN(); if (s) GIVE(s, c->depth); if (r) *r = c->ref; }
static void SOGetTargets(ctx *c, UINT n, void **p) { IN(); bound(c->so, 4, 0, n, p); }
static void RSGetState(ctx *c, void **s) { IN(); GIVE(s, c->raster); }
static void RSGetViewports(ctx *c, UINT *n, D3D11_VIEWPORT *v) { IN(); if (v) for (UINT i = 0; i < *n; i++) v[i] = i < c->nvp ? c->vp[i] : (D3D11_VIEWPORT){0}; else *n = c->nvp; }
static void RSGetScissorRects(ctx *c, UINT *n, D3D11_RECT *v) { IN(); if (v) for (UINT i = 0; i < *n; i++) v[i] = i < c->nsc ? c->sc[i] : (D3D11_RECT){0}; else *n = c->nsc; }
static void ClearState(ctx *c)
{
    IN(); void **a = &c->cb[0][0], **e = (void **)&c->predv; for (; a < e; a++) if (*a) set(a, NULL); c->nvp = c->nsc = c->topo = c->ref = c->iboff = c->ibfmt = c->nrtv = 0; c->mask = ~0u; for (int i = 0; i < 4; i++) c->factor[i] = 1; REC(R_CLEARSTATE, 0);
}
static void ctx_end(ob *o) { ClearState((ctx *)o); }
static void Flush(ctx *c) { IN(); }
static D3D11_DEVICE_CONTEXT_TYPE GetType(ctx *c) { return c->deferred; }
static UINT GetContextFlags(ctx *c) { return 0; }
static HRESULT FinishCommandList(ctx *c, BOOL keep, void **out) { IN(); static void *const v[] = {CHILD, (void *)GetContextFlags}; if (!c->deferred) { BAD("the immediate context"); return DXGI_ERROR_INVALID_CALL; } if (!keep) ClearState(c); if (out) *out = make(v, T_LIST, sizeof(ob), c->o.parent); return S_OK; }
#define V(x) (void *)x
static void *const v_ctx[] = {CHILD, V(VSSetConstantBuffers), V(PSSetShaderResources), V(PSSetShader), V(PSSetSamplers), V(VSSetShader), V(DrawIndexed), V(Draw), V(Map), V(Unmap), V(PSSetConstantBuffers), V(IASetInputLayout), V(IASetVertexBuffers), V(IASetIndexBuffer), V(DrawIndexedInstanced), V(DrawInstanced), V(GSSetConstantBuffers), V(GSSetShader), V(IASetPrimitiveTopology), V(VSSetShaderResources), V(VSSetSamplers), V(Begin), V(End), V(GetData), V(SetPredication), V(GSSetShaderResources), V(GSSetSamplers),
    V(OMSetRenderTargets), V(OMSetRenderTargetsAndUnorderedAccessViews), V(OMSetBlendState), V(OMSetDepthStencilState), V(SOSetTargets), V(DrawAuto), V(DrawIndexedInstancedIndirect), V(DrawInstancedIndirect), V(Dispatch), V(DispatchIndirect), V(RSSetState), V(RSSetViewports), V(RSSetScissorRects), V(CopySubresourceRegion), V(CopyResource), V(UpdateSubresource), V(CopyStructureCount), V(ClearRenderTargetView), V(ClearUnorderedAccessViewUint), V(ClearUnorderedAccessViewFloat), V(ClearDepthStencilView), V(GenerateMips), V(SetResourceMinLOD), V(GetResourceMinLOD), V(ResolveSubresource), V(ExecuteCommandList),
    V(HSSetShaderResources), V(HSSetShader), V(HSSetSamplers), V(HSSetConstantBuffers), V(DSSetShaderResources), V(DSSetShader), V(DSSetSamplers), V(DSSetConstantBuffers), V(CSSetShaderResources), V(CSSetUnorderedAccessViews), V(CSSetShader), V(CSSetSamplers), V(CSSetConstantBuffers), V(VSGetConstantBuffers), V(PSGetShaderResources), V(PSGetShader), V(PSGetSamplers), V(VSGetShader), V(PSGetConstantBuffers), V(IAGetInputLayout), V(IAGetVertexBuffers), V(IAGetIndexBuffer), V(GSGetConstantBuffers), V(GSGetShader), V(IAGetPrimitiveTopology), V(VSGetShaderResources), V(VSGetSamplers), V(GetPredication), V(GSGetShaderResources), V(GSGetSamplers),
    V(OMGetRenderTargets), V(OMGetRenderTargetsAndUnorderedAccessViews), V(OMGetBlendState), V(OMGetDepthStencilState), V(SOGetTargets), V(RSGetState), V(RSGetViewports), V(RSGetScissorRects), V(HSGetShaderResources), V(HSGetShader), V(HSGetSamplers), V(HSGetConstantBuffers), V(DSGetShaderResources), V(DSGetShader), V(DSGetSamplers), V(DSGetConstantBuffers), V(CSGetShaderResources), V(CSGetUnorderedAccessViews), V(CSGetShader), V(CSGetSamplers), V(CSGetConstantBuffers), V(ClearState), V(Flush), V(GetType), V(GetContextFlags), V(FinishCommandList)};
_Static_assert(sizeof v_ctx == sizeof(ID3D11DeviceContextVtbl), "ID3D11DeviceContext");
static ctx *ctx_make(ob *dev, int deferred) { ctx *c = make(v_ctx, T_CONTEXT, sizeof *c, dev); if (c) { c->o.end = ctx_end; c->deferred = deferred; c->mask = ~0u; for (int i = 0; i < 4; i++) c->factor[i] = 1; } return c; }
// ---- the device
typedef struct { ob o; ctx *im; ob *adapter; UINT raise; } device;   // the device keeps im alive
static HRESULT CreateCounter(ob *d, const void *x, void **out) { IN(); if (out) *out = NULL; return DXGI_ERROR_UNSUPPORTED; }
static HRESULT CreateDeferredContext(ob *d, UINT fl, void **out) { IN("%u", fl); if (fl || !out) return E_INVALIDARG; *out = ctx_make(d, 1); return *out ? S_OK : E_OUTOFMEMORY; }
static HRESULT OpenSharedResource(ob *d, HANDLE h, REFIID i, void **out) { IN(); if (out) *out = NULL; return E_INVALIDARG; }
static HRESULT CheckFormatSupport(ob *d, DXGI_FORMAT f, UINT *out)
{
    IN("%u", f); uint32_t bw, n = fmt(f, &bw); if (!out) return E_INVALIDARG; *out = 0; if (!n) return E_FAIL; int depth = f == 20 || f == 40 || f == 45 || f == 55; UINT s = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_MIP | D3D11_FORMAT_SUPPORT_CPU_LOCKABLE;
    if (depth) s |= D3D11_FORMAT_SUPPORT_DEPTH_STENCIL; else { s |= D3D11_FORMAT_SUPPORT_TEXTURE1D | D3D11_FORMAT_SUPPORT_TEXTURE3D | D3D11_FORMAT_SUPPORT_TEXTURECUBE | D3D11_FORMAT_SUPPORT_SHADER_LOAD | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE; if (bw == 1) s |= D3D11_FORMAT_SUPPORT_BUFFER | D3D11_FORMAT_SUPPORT_IA_VERTEX_BUFFER | D3D11_FORMAT_SUPPORT_RENDER_TARGET | D3D11_FORMAT_SUPPORT_BLENDABLE | D3D11_FORMAT_SUPPORT_MIP_AUTOGEN | D3D11_FORMAT_SUPPORT_MULTISAMPLE_RENDERTARGET | D3D11_FORMAT_SUPPORT_MULTISAMPLE_RESOLVE | D3D11_FORMAT_SUPPORT_TYPED_UNORDERED_ACCESS_VIEW; }
    if (f == 57 || f == 42) s |= D3D11_FORMAT_SUPPORT_IA_INDEX_BUFFER; if (f == 28 || f == 29 || f == 24 || f == 10 || f == 87 || f == 91) s |= D3D11_FORMAT_SUPPORT_DISPLAY; *out = s; return S_OK;
}
static HRESULT CheckMultisampleQualityLevels(ob *d, DXGI_FORMAT f, UINT n, UINT *out) { IN("%u x%u", f, n); if (!out) return E_INVALIDARG; *out = n == 1 || n == 2 || n == 4 || n == 8; return S_OK; }
static void CheckCounterInfo(ob *d, D3D11_COUNTER_INFO *i) { IN(); memset(i, 0, sizeof *i); }
static HRESULT CheckCounter(ob *d, const void *x, void *t, UINT *a, char *n, UINT *nl, char *u, UINT *ul, char *s, UINT *sl) { IN(); return DXGI_ERROR_UNSUPPORTED; }
static HRESULT CheckFeatureSupport(ob *d, D3D11_FEATURE f, void *p, UINT n)
{
    IN("%u", f); if (!p) return E_INVALIDARG; if (f == D3D11_FEATURE_FORMAT_SUPPORT && n == 8) return CheckFormatSupport(d, *(DXGI_FORMAT *)p, (UINT *)p + 1);
    memset(p, 0, n); if (f == D3D11_FEATURE_THREADING && n == 8) { ((BOOL *)p)[0] = 1; return S_OK; } if (f == D3D11_FEATURE_D3D10_X_HARDWARE_OPTIONS && n == 4) { *(BOOL *)p = 1; return S_OK; } return f == D3D11_FEATURE_DOUBLES && n == 4 ? S_OK : E_INVALIDARG;
}
static D3D_FEATURE_LEVEL GetFeatureLevel(ob *d) { return D3D_FEATURE_LEVEL_11_0; }
static UINT GetCreationFlags(ob *d) { return 0; }
static HRESULT GetDeviceRemovedReason(ob *d) { return S_OK; }
static void GetImmediateContext(device *d, void **out) { GIVE(out, d->im); }
static HRESULT SetExceptionMode(device *d, UINT f) { d->raise = f; return S_OK; }
static UINT GetExceptionMode(device *d) { return d->raise; }
static void *const v_dev[] = {V(QueryInterface), V(AddRef), V(Release), V(CreateBuffer), V(CreateTexture1D), V(CreateTexture2D), V(CreateTexture3D), V(CreateShaderResourceView), V(CreateUnorderedAccessView), V(CreateRenderTargetView), V(CreateDepthStencilView), V(CreateInputLayout), V(CreateVertexShader), V(CreateGeometryShader), V(CreateGeometryShaderWithStreamOutput), V(CreatePixelShader), V(CreateHullShader), V(CreateDomainShader), V(CreateComputeShader), V(CreateClassLinkage), V(CreateBlendState), V(CreateDepthStencilState), V(CreateRasterizerState), V(CreateSamplerState), V(CreateQuery), V(CreatePredicate), V(CreateCounter), V(CreateDeferredContext), V(OpenSharedResource),
    V(CheckFormatSupport), V(CheckMultisampleQualityLevels), V(CheckCounterInfo), V(CheckCounter), V(CheckFeatureSupport), V(GetPrivateData), V(SetPrivateData), V(SetPrivateDataInterface), V(GetFeatureLevel), V(GetCreationFlags), V(GetDeviceRemovedReason), V(GetImmediateContext), V(SetExceptionMode), V(GetExceptionMode)};
_Static_assert(sizeof v_dev == sizeof(ID3D11DeviceVtbl), "ID3D11Device");
// ---- DXGI: one factory, adapter, output; the window is the whole screen
#define DXGI(o) V(QueryInterface), V(AddRef), V(Release), V(SetPrivateData), V(SetPrivateDataInterface), V(GetPrivateData), V(GetParent)
static HRESULT GetParent(ob *o, REFIID i, void **out) { if (!out) return E_POINTER; *out = NULL; return o->parent ? QueryInterface(o->parent, i, out) : E_NOINTERFACE; }
static const uint16_t modes[][2] = {{640, 480}, {1280, 720}, {1600, 900}, {1920, 1080}};
static HRESULT out_desc(ob *o, DXGI_OUTPUT_DESC *d) { IN(); memset(d, 0, sizeof *d); for (int i = 0; "\\\\.\\DISPLAY1"[i]; i++) d->DeviceName[i] = "\\\\.\\DISPLAY1"[i]; d->DesktopCoordinates.right = 1920; d->DesktopCoordinates.bottom = 1080; d->AttachedToDesktop = 1; d->Rotation = DXGI_MODE_ROTATION_IDENTITY; d->Monitor = (HMONITOR)1; return S_OK; }
static HRESULT GetDisplayModeList(ob *o, DXGI_FORMAT f, UINT fl, UINT *n, DXGI_MODE_DESC *d)
{
    IN("format %u", f); uint32_t bw, k = sizeof modes / sizeof *modes; if (!n) return E_INVALIDARG; if (!fmt(f, &bw)) { *n = 0; return S_OK; } if (d && *n < k) return DXGI_ERROR_MORE_DATA; *n = k; for (uint32_t i = 0; d && i < k; i++) d[i] = (DXGI_MODE_DESC){modes[i][0], modes[i][1], {60, 1}, f, DXGI_MODE_SCANLINE_ORDER_PROGRESSIVE, DXGI_MODE_SCALING_UNSPECIFIED}; return S_OK;
}
static HRESULT FindClosestMatchingMode(ob *o, const DXGI_MODE_DESC *w, DXGI_MODE_DESC *d, IUnknown *u) { IN(); *d = *w; if (!d->Width) d->Width = 1920, d->Height = 1080; if (!d->Format) d->Format = DXGI_FORMAT_R8G8B8A8_UNORM; d->RefreshRate = (DXGI_RATIONAL){60, 1}; return S_OK; }
static HRESULT out_ok(ob *o) { return S_OK; }
static HRESULT out_no(ob *o) { return DXGI_ERROR_NOT_CURRENTLY_AVAILABLE; }
static void out_void(ob *o) { }
static void *const v_out[] = {DXGI(), V(out_desc), V(GetDisplayModeList), V(FindClosestMatchingMode), V(out_ok), V(out_no), V(out_void), V(out_no), V(out_no), V(out_no), V(out_no), V(out_no), V(out_no)};
_Static_assert(sizeof v_out == sizeof(IDXGIOutputVtbl), "IDXGIOutput");
static HRESULT EnumOutputs(ob *a, UINT i, void **out) { IN("%u", i); if (!out) return E_INVALIDARG; *out = NULL; if (i) return DXGI_ERROR_NOT_FOUND; *out = make(v_out, T_OUTPUT, sizeof(ob), a); return S_OK; }
static HRESULT ad_desc(ob *a, DXGI_ADAPTER_DESC *d) { IN(); if (!d) return E_INVALIDARG; memset(d, 0, sizeof *d); for (int i = 0; "Fallout 4 null device"[i]; i++) d->Description[i] = "Fallout 4 null device"[i]; d->VendorId = 0x1002; d->DeviceId = 1; d->DedicatedVideoMemory = 3ull << 30; d->SharedSystemMemory = 2ull << 30; d->AdapterLuid.LowPart = 1; return S_OK; }
static HRESULT ad_iface(ob *a, REFGUID i, LARGE_INTEGER *v) { IN(); if (v) v->QuadPart = 0; return S_OK; }
static void *const v_ad[] = {DXGI(), V(EnumOutputs), V(ad_desc), V(ad_iface)};
_Static_assert(sizeof v_ad == sizeof(IDXGIAdapterVtbl), "IDXGIAdapter");
typedef struct { ob o; HWND win; } factory;
static HRESULT EnumAdapters(ob *f, UINT i, void **out) { IN("%u", i); if (!out) return E_INVALIDARG; *out = NULL; if (i) return DXGI_ERROR_NOT_FOUND; *out = make(v_ad, T_ADAPTER, sizeof(ob), f); return S_OK; }
static HRESULT MakeWindowAssociation(factory *f, HWND w, UINT fl) { IN("%p %u", w, fl); f->win = w; return S_OK; }
static HRESULT GetWindowAssociation(factory *f, HWND *w) { IN(); *w = f->win; return S_OK; }
typedef struct { ob o; DXGI_SWAP_CHAIN_DESC d; res *back; UINT presents; BOOL full; uint64_t next; } swap;
static void swap_end(ob *o) { drop(((swap *)o)->back); }
static HRESULT back_make(swap *s) { D3D11_TEXTURE2D_DESC d = {s->d.BufferDesc.Width, s->d.BufferDesc.Height, 1, 1, s->d.BufferDesc.Format, s->d.SampleDesc, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | (s->d.BufferUsage & DXGI_USAGE_SHADER_INPUT ? D3D11_BIND_SHADER_RESOURCE : 0) | (s->d.BufferUsage & DXGI_USAGE_UNORDERED_ACCESS ? D3D11_BIND_UNORDERED_ACCESS : 0), 0, 0}; return CreateTexture2D(s->o.parent, &d, NULL, &s->back); }
static void rec_frame(ctx *c, res *back)
{
    // F4_GFX_RECORD=<file>,4000000000,2: whenever <file>.go appears, the next 2 frames are recorded into <file> (anew) and <file>.go is removed at the end
    static char go[520]; if (!rec_live && !go[0]) { const char *e = getenv("F4_GFX_RECORD"); snprintf(go, sizeof go, "%s", e ? e : ""); char *k = strchr(go, ','); if (k) *k = 0; strcat(go, ".go"); }
    if (!rec_live && rec_count && rec_from != f4_null_frame && f4_null_frame % 8 == 0 && !access(go, F_OK)) {
        if (!rec_file) { char f[520]; snprintf(f, sizeof f, "%.*s", (int)strlen(go) - 3, go); if ((rec_file = fopen(f, "wb"))) { setvbuf(rec_file, NULL, _IOFBF, 4 << 20); fwrite("F4GFXR1\n", 1, 8, rec_file); rec_bytes = 0; } }
        rec_from = f4_null_frame;
    }
    REC(R_PRESENT, f4_null_frame, ID(back)); if (rec_live) fflush(rec_file);
    if (!rec_live && rec_file && f4_null_frame == rec_from) {   // begin: every object, then the state
        pthread_mutex_lock(&rec_lock); uint32_t n = 0; for (uint32_t i = 1; i <= rec_ids; i++) if (rec_all[i]) rec_object(rec_all[i]), n++; rec_live = 1; pthread_mutex_unlock(&rec_lock); f4_log("d3d11: recording begins at frame %u with %u objects, %llu MB\n", f4_null_frame, n, (unsigned long long)rec_bytes >> 20);
        for (uint32_t s = 0; s < STAGES; s++) { rec_slots(0, s, c->cb[s], 14, 0, 14); rec_slots(1, s, c->srv[s], 128, 0, 128); rec_slots(2, s, c->smp[s], 16, 0, 16); REC(R_SETSHADER, s, ID(c->sh[s])); }
        rec_slots(3, S_CS, c->uav, 64, 0, 8); REC(R_LAYOUT_SET, ID(c->il)); uint32_t w[2 + 96] = {0, 32}; for (UINT i = 0; i < 32; i++) { w[2 + 3 * i] = ID(c->vb[i]); w[3 + 3 * i] = c->stride[i]; w[4 + 3 * i] = c->off[i]; } rec(R_VERTEX, w, 98, NULL, 0); REC(R_INDEX, ID(c->ib), c->ibfmt, c->iboff); REC(R_TOPOLOGY, c->topo);
        REC(R_TARGETS, c->nrtv, ID(c->rtv[0]), ID(c->rtv[1]), ID(c->rtv[2]), ID(c->rtv[3]), ID(c->rtv[4]), ID(c->rtv[5]), ID(c->rtv[6]), ID(c->rtv[7]), ID(c->dsv)); REC(R_BLEND, ID(c->blend), bits(c->factor[0]), bits(c->factor[1]), bits(c->factor[2]), bits(c->factor[3]), c->mask); REC(R_DEPTH, ID(c->depth), c->ref); REC(R_RASTER, ID(c->raster));
        RECD(R_VIEWPORTS, c->vp, c->nvp * sizeof *c->vp, c->nvp); RECD(R_SCISSORS, c->sc, c->nsc * sizeof *c->sc, c->nsc); REC(R_START, f4_null_frame);
    } else if (rec_live && rec_count && f4_null_frame >= rec_from + rec_count) { pthread_mutex_lock(&rec_lock); rec_live = 0; fclose(rec_file); rec_file = NULL; unlink(go); pthread_mutex_unlock(&rec_lock); f4_log("d3d11: recording ends at frame %u, %llu MB\n", f4_null_frame, (unsigned long long)rec_bytes >> 20); }
}
static HRESULT Present(swap *s, UINT sync, UINT fl)
{
    IN("sync %u flags %#x", sync, fl); if (sync > 4) { BAD("sync interval %u", sync); return DXGI_ERROR_INVALID_CALL; } if (fl & DXGI_PRESENT_TEST) return S_OK; s->presents++; f4_null_frame++; if (rec_on) rec_frame(((device *)s->o.parent)->im, s->back); 
    if (logging()) f4_log("frame %u\n", f4_null_frame); static int pace = -1; if (pace < 0) pace = !getenv("F4_GFX_FAST");
    if (sync && pace) { uint64_t t = now_ns(), step = 16666667ull * sync; if (s->next > t && s->next - t <= step) { struct timespec w = {(time_t)((s->next - t) / 1000000000u), (long)((s->next - t) % 1000000000u)}; nanosleep(&w, NULL); s->next += step; } else s->next = t + step; }   // 60 pictures a second, as a screen would
    return S_OK;
}
static HRESULT GetBuffer(swap *s, UINT i, REFIID id, void **out) { IN("%u", i); if (!out) return E_INVALIDARG; *out = NULL; if (i) { BAD("buffer %u; with this swap effect only 0 can be had", i); return DXGI_ERROR_INVALID_CALL; } return QueryInterface(s->back, id, out); }
static HRESULT SetFullscreenState(swap *s, BOOL f, void *o) { IN("%d", f); s->full = f; return S_OK; }
static HRESULT GetFullscreenState(swap *s, BOOL *f, void **o) { IN(); if (f) *f = s->full; if (o) *o = NULL; return S_OK; }
static HRESULT swap_desc(swap *s, DXGI_SWAP_CHAIN_DESC *d) { IN(); if (!d) return E_INVALIDARG; *d = s->d; d->Windowed = !s->full; return S_OK; }
static HRESULT ResizeBuffers(swap *s, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl) { IN("%ux%u format %u", w, h, f); if (s->back->o.pub > 1 || s->back->o.all > 1) { BAD("somebody still holds the back buffer (%d)", s->back->o.all); return DXGI_ERROR_INVALID_CALL; } if (n) s->d.BufferCount = n; if (w) s->d.BufferDesc.Width = w; if (h) s->d.BufferDesc.Height = h; if (f) s->d.BufferDesc.Format = f; s->d.Flags = fl; Release(s->back); s->back = NULL; return back_make(s); }
static HRESULT ResizeTarget(swap *s, const DXGI_MODE_DESC *m) { IN("%ux%u", m ? m->Width : 0, m ? m->Height : 0); return m ? S_OK : E_INVALIDARG; }
static HRESULT GetContainingOutput(swap *s, void **out) { IN(); device *d = (device *)s->o.parent; return EnumOutputs(d->adapter, 0, out); }
static HRESULT GetFrameStatistics(swap *s, DXGI_FRAME_STATISTICS *f) { IN(); memset(f, 0, sizeof *f); f->PresentCount = f->PresentRefreshCount = f->SyncRefreshCount = s->presents; f->SyncQPCTime.QuadPart = now_ns(); return S_OK; }
static HRESULT GetLastPresentCount(swap *s, UINT *n) { IN(); *n = s->presents; return S_OK; }
static HRESULT swap_device(swap *s, REFIID i, void **out) { return QueryInterface(s->o.parent, i, out); }
static HRESULT swap_parent(swap *s, REFIID i, void **out) { return QueryInterface(((device *)s->o.parent)->adapter->parent, i, out); }
static void *const v_swap[] = {V(QueryInterface), V(AddRef), V(Release), V(SetPrivateData), V(SetPrivateDataInterface), V(GetPrivateData), V(swap_parent), V(swap_device), V(Present), V(GetBuffer), V(SetFullscreenState), V(GetFullscreenState), V(swap_desc), V(ResizeBuffers), V(ResizeTarget), V(GetContainingOutput), V(GetFrameStatistics), V(GetLastPresentCount)};
_Static_assert(sizeof v_swap == sizeof(IDXGISwapChainVtbl), "IDXGISwapChain");
static HRESULT CreateSwapChain(factory *f, IUnknown *dev, DXGI_SWAP_CHAIN_DESC *d, void **out)
{
    if (out) *out = NULL; if (!d || !out || !dev) return E_INVALIDARG; IN("%ux%u format %u buffers %u usage %#x windowed %d effect %u flags %u", d->BufferDesc.Width, d->BufferDesc.Height, d->BufferDesc.Format, d->BufferCount, d->BufferUsage, d->Windowed, d->SwapEffect, d->Flags); ob *o = (ob *)dev; if (o->type == T_DXGIDEV) o = o->parent; if (o->type != T_DEVICE) { BAD("no device"); return E_INVALIDARG; }
    swap *s = make(v_swap, T_SWAP, sizeof *s, o); if (!s) return E_OUTOFMEMORY; s->o.end = swap_end; s->d = *d; if (!s->d.BufferDesc.Width) s->d.BufferDesc.Width = 1920; if (!s->d.BufferDesc.Height) s->d.BufferDesc.Height = 1080; s->full = !d->Windowed; HRESULT h = back_make(s); if (h) { Release(s); return h; } *out = s; return S_OK;
}
static HRESULT CreateSoftwareAdapter(ob *f, HMODULE m, void **out) { IN(); if (out) *out = NULL; return DXGI_ERROR_UNSUPPORTED; }
static void *const v_fac[] = {DXGI(), V(EnumAdapters), V(MakeWindowAssociation), V(GetWindowAssociation), V(CreateSwapChain), V(CreateSoftwareAdapter)};
_Static_assert(sizeof v_fac == sizeof(IDXGIFactoryVtbl), "IDXGIFactory");
// IDXGIDevice is an object of its own whose parent is the device
static HRESULT xd_adapter(ob *o, void **out) { IN(); GIVE(out, ((device *)o->parent)->adapter); return S_OK; }
static HRESULT xd_surface(ob *o) { IN(); return E_NOTIMPL; }   // STUB: IDXGISurface and residency are never used by the game
static HRESULT xd_prio(ob *o, INT p) { IN(); return S_OK; }
static HRESULT xd_getprio(ob *o, INT *p) { IN(); *p = 0; return S_OK; }
static HRESULT xd_parent(ob *o, REFIID i, void **out) { return QueryInterface(((device *)o->parent)->adapter, i, out); }
static HRESULT xd_query(ob *o, REFIID i, void **out) { return same(i, &IID_IDXGIDevice) || same(i, &IID_IDXGIObject) ? QueryInterface(o, i, out) : QueryInterface(o->parent, i, out); }
static void *const v_xd[] = {V(xd_query), V(AddRef), V(Release), V(SetPrivateData), V(SetPrivateDataInterface), V(GetPrivateData), V(xd_parent), V(xd_adapter), V(xd_surface), V(xd_surface), V(xd_prio), V(xd_getprio)};
_Static_assert(sizeof v_xd == sizeof(IDXGIDeviceVtbl), "IDXGIDevice");
static HRESULT dxgi_device(ob *dev, void **out) { *out = make(v_xd, T_DXGIDEV, sizeof(ob), dev); return *out ? S_OK : E_OUTOFMEMORY; }
static void dev_end(ob *o) { drop(((device *)o)->im); drop(((device *)o)->adapter); }
HRESULT f4_null_factory(REFIID i, void **out) { if (!out) return E_POINTER; rec_open(); if (!log_count) { const char *e = getenv("F4_GFX_LOG"); if (e) sscanf(e, "%u,%u", &log_from, &log_count); } ob *f = make(v_fac, T_FACTORY, sizeof(factory), NULL); HRESULT h = QueryInterface(f, i, out); Release(f); return h; }
HRESULT f4_null_device(IDXGIAdapter *ad, const DXGI_SWAP_CHAIN_DESC *sd, IDXGISwapChain **sc, ID3D11Device **dev, D3D_FEATURE_LEVEL *fl, ID3D11DeviceContext **out)
{
    if (sc) *sc = NULL; if (dev) *dev = NULL; if (out) *out = NULL; ob *a = is(__func__, ad, T_ADAPTER, T_ADAPTER), *f = NULL; if (a) hold(a); else { f = make(v_fac, T_FACTORY, sizeof(factory), NULL); a = make(v_ad, T_ADAPTER, sizeof(ob), f); Release(f); }
    device *d = make(v_dev, T_DEVICE, sizeof *d, NULL); d->o.end = dev_end; d->adapter = a; d->im = ctx_make(NULL, 0); d->im->o.parent = &d->o; d->im->o.owned = 1; hold(d->im);
    if (sd && sc) { DXGI_SWAP_CHAIN_DESC x = *sd; HRESULT h = CreateSwapChain((factory *)a->parent, (IUnknown *)d, &x, (void **)sc); if (h) { Release(d->im); Release(d); return h; } }
    if (fl) *fl = D3D_FEATURE_LEVEL_11_0; if (out) *out = (ID3D11DeviceContext *)d->im; else Release(d->im); if (dev) *dev = (ID3D11Device *)d; else Release(d); return S_OK;
}
static int by_n(const void *a, const void *b) { uint64_t x = (*(cnt *const *)a)->n, y = (*(cnt *const *)b)->n; return x < y ? 1 : x > y ? -1 : 0; }
void f4_null_report(void)
{
    cnt *l[256]; int n = 0; for (cnt *c = counts; c && n < 256; c = c->next) l[n++] = c; qsort(l, n, sizeof *l, by_n); f4_log("d3d11 null device: %u frames, %u broken rules, %lld MB in resources (at most %lld MB)\n", f4_null_frame, f4_null_bad, (long long)(total_mem >> 20), (long long)(peak_mem >> 20));
    for (int i = 0; i < T_COUNT; i++) if (made[i]) f4_log("   %-16s %6d made, %6d alive\n", tname[i], made[i], alive[i]); for (int i = 0; i < n; i++) f4_log("   %-40s %llu\n", l[i]->name, (unsigned long long)l[i]->n);
}
