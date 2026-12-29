// The reverb of XAudio2 2.7 (CLSID AudioReverb), an effect object with the interfaces IXAPO and IXAPOParameters, as the game's own effects have them.
// The game has two, each in a voice of its own at 100% wet, and moves their parameters from one room to the next (UpdateReverb 0x141af3c50).
// Not Microsoft's algorithm, whose inside is not published, but the usual one with the same parameters: a filter for the room, a delay, eight early
// echoes, then eight delay lines that feed each other (a Householder matrix), damped so that the sound falls by 60 dB in DecayTime.
#include "f4_dev.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
void *w_CoTaskMemAlloc(size_t n);
#define RATE 48000
#define LINE 8192             // a power of two; the longest line is 6100 samples
#define PRE 32768             // up to 300 + 85 ms before the late part, plus the echoes
#define ALL 1024
#pragma pack(push, 1)
typedef struct { float wet; uint32_t reflections_delay; uint8_t reverb_delay, rear_delay, pos_left, pos_right, matrix_left, matrix_right, early_diffusion, late_diffusion, low_gain, low_cut, high_gain, high_cut; float room_freq, room_main, room_hf, reflections_gain, reverb_gain, decay, density, size; } params;   // 2.7's, 0x34 bytes
typedef struct { const void *format; uint32_t most; } lock_params; typedef struct { void *data; uint32_t flags, frames; } buffer;
typedef struct { uint16_t tag, channels; uint32_t rate, bytes; uint16_t align, bits, extra; } format;
typedef struct { f4_guid id; uint16_t name[256], copyright[256]; uint32_t major, minor, flags, min_in, max_in, min_out, max_out; } registration;
#pragma pack(pop)
typedef struct reverb {
    const void *const *vt, *const *pvt; int32_t refs; int in, out; params p, next; int fresh, quiet;   // next is taken over at the start of a pass
    float room_a, room_main, room_hi, room_s, early, late, wet, dry; int early_at[2][8], late_at, len[8]; float g[8], low_a, high_a, low_k, high_k, diff, lo[8], hi[8], norm;
    uint32_t at; float pre[PRE], ap[2][ALL], line[8][LINE];
} reverb;
_Static_assert(sizeof(params) == 0x34, "the 2.7 form");
static float db(float d) { return powf(10, d / 20); }
static float pole(float hz) { return 1 - expf(-6.2831853f * hz / RATE); }
static void set(reverb *r)
{
    const params *p = &r->p; float size = p->size < 1 ? 1 : p->size > 100 ? 100 : p->size, k = 0.35f + 0.65f * size / 100, decay = p->decay < 0.1f ? 0.1f : p->decay; int ref = p->reflections_delay > 300 ? 300 : p->reflections_delay, rev = p->reverb_delay > 85 ? 85 : p->reverb_delay;
    r->room_a = pole(p->room_freq < 20 ? 20 : p->room_freq > 20000 ? 20000 : p->room_freq); r->room_main = db(p->room_main > 0 ? 0 : p->room_main); r->room_hi = db(p->room_hf > 0 ? 0 : p->room_hf);
    r->wet = p->wet < 0 ? 0 : p->wet > 100 ? 1 : p->wet / 100; r->dry = 1 - r->wet; r->early = db(p->reflections_gain > 20 ? 20 : p->reflections_gain) * 0.35355f; r->late = db(p->reverb_gain > 20 ? 20 : p->reverb_gain);
    static const float t[2][8] = {{0, 7.1f, 12.7f, 19.9f, 27.3f, 38.1f, 47.9f, 61.7f}, {2.3f, 5.9f, 14.9f, 21.1f, 30.7f, 35.9f, 51.1f, 59.3f}};   // ms
    for (int c = 0; c < 2; c++) for (int i = 0; i < 8; i++) r->early_at[c][i] = 1 + (int)((ref + t[c][i] * k) * RATE / 1000);
    r->late_at = 1 + (ref + rev) * RATE / 1000;
    static const int prime[8] = {1423, 1777, 2137, 2557, 2999, 3541, 4177, 4861}; float mean = 0;   // 30 to 101 ms at full size
    r->low_a = pole(50 + 50.f * (p->low_cut > 9 ? 9 : p->low_cut)); r->high_a = pole(1000 + 500.f * (p->high_cut > 14 ? 14 : p->high_cut));
    for (int i = 0; i < 8; i++) { r->len[i] = (int)(prime[i] * k); r->g[i] = powf(10, -3.f * r->len[i] / (decay * RATE)); mean += r->g[i] * r->g[i] / 8; }
    float lg = ((p->low_gain > 12 ? 12 : p->low_gain) - 8.f), hg = ((p->high_gain > 8 ? 8 : p->high_gain) - 8.f), top = sqrtf(mean); r->low_k = db(lg); r->high_k = db(hg);
    if (r->low_k * top > 0.98f) r->low_k = 0.98f / top;   // never louder with every round
    r->norm = sqrtf(1 - mean) * 0.70711f; r->diff = 0.7f * (p->late_diffusion > 15 ? 15 : p->late_diffusion) / 15;
}
static void run(reverb *r, const float *in, float *out, int n)
{
    if (r->fresh) { r->p = r->next; r->fresh = 0; set(r); }
    static const float sl[8] = {1, 1, 1, 1, -1, -1, -1, -1}, sr[8] = {1, -1, 1, -1, 1, -1, 1, -1};
    for (int i = 0; i < n; i++)
    {
        float l, rr, m, was; if (!in) l = rr = m = 0; else if (r->in == 1) l = rr = m = in[i]; else l = in[2 * i], rr = in[2 * i + 1], m = 0.5f * (l + rr); was = m;
        uint32_t at = r->at++; r->room_s += r->room_a * (m - r->room_s); m = r->room_main * (r->room_s + r->room_hi * (m - r->room_s)); r->pre[at % PRE] = m;
        float e0 = 0, e1 = 0; for (int k = 0; k < 8; k++) { float w = 1 - k * 0.09f; e0 += r->pre[(at - r->early_at[0][k]) % PRE] * (k & 1 ? -w : w); e1 += r->pre[(at - r->early_at[1][k]) % PRE] * (k & 2 ? -w : w); }
        float x = r->pre[(at - r->late_at) % PRE];
        static const int al[2] = {241, 557}; for (int k = 0; k < 2; k++) { float d = r->ap[k][(at - al[k]) % ALL], y = d - r->diff * x; r->ap[k][at % ALL] = x + r->diff * y; x = y; }
        float v[8], sum = 0, a0 = 0, a1 = 0;
        for (int k = 0; k < 8; k++)
        {
            float d = r->line[k][(at - r->len[k]) % LINE]; r->lo[k] += r->low_a * (d - r->lo[k]); r->hi[k] += r->high_a * (d - r->hi[k]);
            d = r->low_k * r->lo[k] + (r->hi[k] - r->lo[k]) + r->high_k * (d - r->hi[k]); v[k] = d * r->g[k]; sum += v[k]; a0 += sl[k] * d; a1 += sr[k] * d;
        }
        sum *= 0.25f; for (int k = 0; k < 8; k++) r->line[k][at % LINE] = v[k] - sum + x * 0.35355f + 1e-20f;
        e0 = r->wet * (r->early * e0 + r->late * r->norm * a0); e1 = r->wet * (r->early * e1 + r->late * r->norm * a1);
        if (r->out == 1) out[i] = r->dry * was + 0.5f * (e0 + e1); else { out[2 * i] = r->dry * l + e0; out[2 * i + 1] = r->dry * rr + e1; }
    }
}
// The object: 16 bytes in lies the second interface
static const f4_guid IU = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, IX = {0xa90bc001, 0xe897, 0xe897, {0x55, 0xe4, 0x9e, 0x47, 0, 0, 0, 0}}, IP = {0xa90bc001, 0xe897, 0xe897, {0x55, 0xe4, 0x9e, 0x47, 0, 0, 0, 1}};
#define P(x) ((reverb *)((char *)(x) - offsetof(reverb, pvt)))
static API uint32_t add(reverb *r) { return __atomic_add_fetch(&r->refs, 1, __ATOMIC_SEQ_CST); }
static API uint32_t rel(reverb *r) { uint32_t n = __atomic_sub_fetch(&r->refs, 1, __ATOMIC_SEQ_CST); if (!n) free(r); return n; }
static API int32_t qi(reverb *r, const f4_guid *i, void **o) { if (!memcmp(i, &IU, 16) || !memcmp(i, &IX, 16)) *o = r; else if (!memcmp(i, &IP, 16)) *o = &r->pvt; else { *o = NULL; return HR(0x80004002); } add(r); return 0; }
static API int32_t about(reverb *r, registration **o) { registration *g = w_CoTaskMemAlloc(sizeof *g); if (!g) return HR(0x8007000e); memset(g, 0, sizeof *g); g->id = (f4_guid){0x6a93130e, 0x1d53, 0x41d1, {0xa9, 0xcf, 0xe7, 0x58, 0x80, 0x0b, 0xb1, 0x79}}; for (int i = 0; i < 6; i++) g->name[i] = "Reverb"[i]; g->major = 1; g->flags = 2 | 4 | 8 | 0x10; g->min_in = g->max_in = g->min_out = g->max_out = 1; *o = g; return 0; }
static API int32_t formats(reverb *r, const format *a, const format *b, format **c) { if (c) *c = NULL; return b && b->rate == RATE && (b->channels == 1 || b->channels == 2) ? 0 : HR(0x88970001); }
static API int32_t init(reverb *r, const void *d, uint32_t n) { if (d && n == sizeof(params)) { r->next = *(const params *)d; r->fresh = 1; } return 0; }
static API void reset(reverb *r) { memset(r->pre, 0, sizeof r->pre); memset(r->ap, 0, sizeof r->ap); memset(r->line, 0, sizeof r->line); memset(r->lo, 0, sizeof r->lo); memset(r->hi, 0, sizeof r->hi); r->room_s = 0; r->quiet = RATE * 30; }
static API int32_t lock(reverb *r, uint32_t n, const lock_params *i, uint32_t m, const lock_params *o)
{
    if (n != 1 || m != 1) return HR(0x80070057); const format *a = i->format, *b = o->format; if (a->rate != RATE || a->channels > 2 || b->channels > 2 || !a->channels || !b->channels) return HR(0x88970001); r->in = a->channels; r->out = b->channels; return 0;
}
static API void unlock(reverb *r) {}
static API void process(reverb *r, uint32_t n, const buffer *i, uint32_t m, buffer *o, int on)
{
    int k = i->frames; const float *in = i->flags ? i->data : NULL; float *out = o->data; o->frames = k;
    if (!on) { for (int f = 0; f < k; f++) for (int c = 0; c < r->out; c++) out[f * r->out + c] = in ? in[f * r->in + (c < r->in ? c : 0)] : 0; o->flags = i->flags; return; }
    if (in) r->quiet = 0; else if (r->quiet < RATE * 30) r->quiet += k;
    if (!in && r->quiet > (r->next.decay * 1.5f + 1) * RATE) { o->flags = 0; return; }   // the room has fallen silent
    run(r, in, out, k); o->flags = 1;
}
static API uint32_t frames(reverb *r, uint32_t n) { return n; }
static API int32_t p_qi(void *p, const f4_guid *i, void **o) { return qi(P(p), i, o); }
static API uint32_t p_add(void *p) { return add(P(p)); }
static API uint32_t p_rel(void *p) { return rel(P(p)); }
static API void p_set(void *p, const void *d, uint32_t n) { reverb *r = P(p); if (d && n >= sizeof(params)) { r->next = *(const params *)d; __atomic_store_n(&r->fresh, 1, __ATOMIC_RELEASE); } }
static API void p_get(void *p, void *d, uint32_t n) { memcpy(d, &P(p)->next, n < sizeof(params) ? n : sizeof(params)); }
int32_t f4_reverb_create(void **out)
{
    static const void *const vt[] = {qi, add, rel, about, formats, formats, init, reset, lock, unlock, process, frames, frames}, *const pvt[] = {p_qi, p_add, p_rel, p_set, p_get};
    reverb *r = calloc(1, sizeof *r); if (!r) return HR(0x8007000e); r->vt = vt; r->pvt = pvt; r->refs = 1; r->in = r->out = 2; r->quiet = RATE * 30; r->fresh = 1;
    r->next = (params){100, 5, 5, 5, 6, 6, 27, 27, 8, 8, 8, 4, 8, 4, 5000, 0, 0, 0, 0, 1, 100, 100}; *out = r; return 0;   // XAudio2's own start values
}
