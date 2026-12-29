// XAudio2 2.7, as the game asks for it (CLSID 5a508685..., one graph: BSXAudio2Graph 0x141af2610): GetDeviceDetails, a mastering voice at 48 kHz, two submix
// voices with the reverb and one for each monitor (the game's own level meter), and a source voice for every sound: PCM of 16 or 24 bits and WMA 2 (f4_wma.c),
// in one piece or in packets of 64 KB with callbacks, with sends that have a filter and a matrix, the game's own effects, and a frequency ratio of up to 2.
// Everything is mixed at 48 kHz in passes of 10 ms by one thread, which also does the callbacks - never while it holds the lock, so a callback may use any of
// these functions and a game thread that waits for one cannot stand in its way. DestroyVoice waits for a callback that is under way.
// Out: audout on the Switch; on the PC nothing, at the right speed, and a WAV file with the option audio_wav=<file>.
// Options: audio = on, off (silence; everything else goes on) or manual (tests: f4_audio_render); audio_buffers = 10 ms pieces ahead (5); volume = 0..100.
#include "f4_dev.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __SWITCH__
#include <malloc.h>
#include <switch.h>
#endif
void w_CoTaskMemFree(void *p);
#define RATE 48000
#define N 480                  // frames of a pass
#define CH 8
#define BAD HR(0x88960001)     // XAUDIO2_E_INVALID_CALL
#define HIST 4                 // frames kept for the resampler
#pragma pack(push, 1)
typedef struct { uint16_t tag, channels; uint32_t rate, bytes; uint16_t align, bits, extra; } format;
typedef struct { format f; uint16_t valid; uint32_t mask; f4_guid sub; } format_ex;
typedef struct { uint32_t flags, bytes; const uint8_t *data; uint32_t begin, length, loop_begin, loop_length, loops; void *context; } xa_buffer;
typedef struct { const uint32_t *sizes; uint32_t packets; } xa_wma;
typedef struct { void *context; uint32_t queued; uint64_t played; } xa_state;
typedef struct { uint32_t flags; void *to; } xa_send; typedef struct { uint32_t n; const xa_send *s; } xa_sends;
typedef struct { void *effect; int32_t on; uint32_t channels; } xa_effect; typedef struct { uint32_t n; const xa_effect *e; } xa_chain;
typedef struct { int32_t type; float freq, q; } xa_filter; typedef struct { uint32_t flags, channels, rate; } xa_details;
typedef struct { uint16_t id[256], name[256]; int32_t role; format_ex f; } xa_device;
typedef struct { const void *format; uint32_t most; } lock_params; typedef struct { f4_guid id; uint16_t name[256], copyright[256]; uint32_t major, minor, flags, min_in, max_in, min_out, max_out; } registration;
#pragma pack(pop)
typedef struct { void *data; uint32_t flags, frames; } fx_buffer;
_Static_assert(sizeof(xa_buffer) == 44 && sizeof(xa_state) == 20 && sizeof(xa_device) == 1068 && sizeof(format_ex) == 40 && sizeof(xa_effect) == 16 && sizeof(fx_buffer) == 16, "XAudio2 2.7's packing");
// calls into the game's objects: Microsoft's C++ puts a pointer to the table of functions first
#define VT(o, i, ret, ...) ((ret (*)(void *, ##__VA_ARGS__))(*(void ***)(o))[i])
enum { SOURCE, SUBMIX, MASTER };
typedef struct voice voice; typedef struct engine engine;
typedef struct { voice *to; uint32_t flags; xa_filter f; float lo[CH], band[CH], m[CH * CH], now[CH * CH]; int fresh; } send;      // m[out * channels + in], as in SetOutputMatrix; now: what was used last, volume included
typedef struct { void *obj, *apo, *par; int on, in, out, same; } effect;
typedef struct { xa_buffer b; const uint32_t *sizes; uint32_t packets, total, fed; } queued;
struct voice
{
    const void *const *vt; int kind, ch, out; engine *e; voice *next; uint32_t flags, stage, rate; float vol, chvol[CH]; send *s; int ns; effect *x; int nx; xa_filter f; float flo[CH], fband[CH]; float *mix; int heard;
    void *cb; int busy, zombie;   // the audio thread is in one of its callbacks; destroyed from there
    // a source voice's
    uint32_t tag, bits, align, bpf; float ratio, most; int run, idle; uint64_t phase, played; queued q[64]; uint32_t from, to; int begun; uint32_t pos, loops; float *in;
    f4_wma *w; float *pcm; int have, at, pad, skip, cont; uint32_t pkt; int drained;
};
typedef struct { voice *v; int what; void *context; } happened; enum { STREAM_END = 2, BUFFER_START, BUFFER_END, LOOP_END, VOICE_ERROR };   // the places in IXAudio2VoiceCallback's table
struct engine { const void *const *vt; int32_t refs; engine *next; voice *voices, *master; void *cb[8]; int stopped, in_cb; happened *h; int nh, room; uint64_t used; };
static pthread_mutex_t g_l = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_c = PTHREAD_COND_INITIALIZER; static engine *g_e; static pthread_t g_thread; static int g_running, g_manual, g_passing; static volatile int g_quit; static int g_films;
static __thread int t_audio;
#define LOCK pthread_mutex_lock(&g_l)
#define UNLOCK pthread_mutex_unlock(&g_l)

// ---- parts of a voice
static void note(voice *v, int what, void *context)
{
    engine *e = v->e; if (!v->cb) return; if (e->nh == e->room) { int r = e->room ? e->room * 2 : 64; happened *h = realloc(e->h, r * sizeof *h); if (!h) return; e->h = h; e->room = r; } e->h[e->nh++] = (happened){v, what, context};
}
static void default_matrix(float *m, int in, int out)
{
    memset(m, 0, sizeof(float) * CH * CH);
    if (in == 1) { m[0] = 1; if (out > 1) m[1] = 1; } else if (out == 1) for (int i = 0; i < in; i++) m[i] = 1.f / in;
    else if (in > 2 && out == 2) { static const float l[8] = {1, 0, .7071f, .7071f, .7071f, 0, .7071f, 0}, r[8] = {0, 1, .7071f, .7071f, 0, .7071f, 0, .7071f}; for (int i = 0; i < in; i++) m[i] = l[i], m[in + i] = r[i]; }
    else for (int i = 0; i < in && i < out; i++) m[i * in + i] = 1;
}
static int set_sends(voice *v, const xa_sends *l)
{
    int n = l ? (int)l->n : v->e->master ? 1 : 0; send *s = n ? calloc(n, sizeof *s) : NULL; if (n && !s) return HR(0x8007000e);
    for (int i = 0; i < n; i++)
    {
        s[i].to = l ? l->s[i].to : v->e->master; s[i].flags = l ? l->s[i].flags : 0; s[i].f = (xa_filter){0, 1, 1}; s[i].fresh = 1;
        if (!s[i].to || s[i].to->kind == SOURCE || s[i].to == v) { free(s); return BAD; } default_matrix(s[i].m, v->out, s[i].to->ch);
        for (int k = 0; k < v->ns; k++) if (v->s[k].to == s[i].to) { memcpy(s[i].lo, v->s[k].lo, sizeof s[i].lo); memcpy(s[i].band, v->s[k].band, sizeof s[i].band); }
    }
    free(v->s); v->s = s; v->ns = n; return 0;
}
static send *find_send(voice *v, voice *to) { if (!to) return v->ns == 1 ? v->s : NULL; for (int i = 0; i < v->ns; i++) if (v->s[i].to == to) return &v->s[i]; return NULL; }
static void drop_chain(effect *x, int n)   // without the lock: it may free the game's memory
{
    for (int i = 0; i < n; i++) { if (x[i].apo) { VT(x[i].apo, 9, void)(x[i].apo); VT(x[i].apo, 2, uint32_t)(x[i].apo); } if (x[i].par) VT(x[i].par, 2, uint32_t)(x[i].par); }
    free(x);
}
static const f4_guid IX = {0xa90bc001, 0xe897, 0xe897, {0x55, 0xe4, 0x9e, 0x47, 0, 0, 0, 0}}, IP = {0xa90bc001, 0xe897, 0xe897, {0x55, 0xe4, 0x9e, 0x47, 0, 0, 0, 1}};
static int make_chain(voice *v, const xa_chain *c, effect **out)
{
    int n = c ? (int)c->n : 0, ch = v->ch; *out = NULL; if (!n) return 0; if (n > 32 || !c->e) return BAD; effect *x = calloc(n, sizeof *x); if (!x) return HR(0x8007000e);
    for (int i = 0; i < n; i++)
    {
        void *o = c->e[i].effect; x[i].on = c->e[i].on != 0; x[i].in = ch; x[i].out = ch = c->e[i].channels; if (!o || !ch || ch > CH) goto bad;
        if (VT(o, 0, int32_t, const f4_guid *, void **)(o, &IX, &x[i].apo) < 0 || !x[i].apo) { x[i].apo = NULL; goto bad; }
        if (VT(o, 0, int32_t, const f4_guid *, void **)(o, &IP, &x[i].par) < 0) x[i].par = NULL;
        registration *g = NULL; uint32_t f = 0; if (VT(x[i].apo, 3, int32_t, registration **)(x[i].apo, &g) >= 0 && g) { f = g->flags; w_CoTaskMemFree(g); }
        x[i].same = f & 0x30 && x[i].in == x[i].out;
        static const f4_guid flt = {3, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}; format_ex a[2]; lock_params p[2];
        for (int k = 0; k < 2; k++) { int q = k ? x[i].out : x[i].in; a[k] = (format_ex){{0xfffe, (uint16_t)q, RATE, RATE * 4u * q, (uint16_t)(4 * q), 32, 22}, 32, q == 1 ? 4 : q == 2 ? 3 : (1u << q) - 1, flt}; p[k] = (lock_params){&a[k], N}; }
        int32_t r = VT(x[i].apo, 8, int32_t, uint32_t, const lock_params *, uint32_t, const lock_params *)(x[i].apo, 1, &p[0], 1, &p[1]);
        if (r < 0) { f4_log("sound: an effect refuses its format (%#x)\n", r); VT(x[i].apo, 2, uint32_t)(x[i].apo); x[i].apo = NULL; goto bad; }
    }
    *out = x; return 0;
bad: drop_chain(x, n); return BAD;
}
// XAudio2's filter (documented): type 0 low, 1 band, 2 high, 3 notch
static void filter(const xa_filter *f, float *lo, float *band, float *p, int ch, int n)
{
    if (f->type == 0 && f->freq >= 1 && f->q >= 1) { for (int c = 0; c < ch; c++) lo[c] = p[(n - 1) * ch + c], band[c] = 0; return; }   // lets everything pass
    float k = f->freq, q = f->q;
    for (int c = 0; c < ch; c++)
    {
        float l = lo[c], b = band[c];
        for (int i = 0; i < n; i++) { float x = p[i * ch + c]; l += k * b; float h = x - l - q * b; b += k * h; p[i * ch + c] = f->type == 0 ? l : f->type == 1 ? b : f->type == 2 ? h : h + l; }
        if (!(fabsf(l) < 1e6f) || !(fabsf(b) < 1e6f)) l = b = 0; if (fabsf(l) < 1e-15f) l = 0; if (fabsf(b) < 1e-15f) b = 0; lo[c] = l; band[c] = b;
    }
}

// ---- a source voice's samples
static uint32_t frames_of(const voice *v, const xa_buffer *b, const uint32_t *sizes, uint32_t packets) { return v->tag == 0x161 ? (packets && sizes ? sizes[packets - 1] / (2 * v->ch) : 0) : b->bytes / v->bpf; }
static queued *cur(voice *v) { return v->from == v->to ? NULL : &v->q[v->from % 64]; }
static void wma_fill(voice *v, queued *q)   // one more packet into v->pcm
{
    int n = 0; v->at = 0; v->have = 0;
    if (v->pkt < q->packets) n = f4_wma_decode(v->w, q->b.data + (size_t)v->pkt++ * v->align, v->pcm);
    else
    {
        queued *next = v->to - v->from > 1 ? &v->q[(v->from + 1) % 64] : NULL;   // the last frame of a packet is completed by the next packet
        if (!(q->b.flags & 0x40) && next && !next->b.begin && !next->fed && next->packets) { next->fed = 1; n = f4_wma_decode(v->w, next->b.data, v->pcm); }
        else if (!v->drained) { v->drained = 1; n = f4_wma_decode(v->w, NULL, v->pcm); }
    }
    v->have = n; if (v->skip) { int k = v->skip < n ? v->skip : n; v->at = k; v->skip -= k; }
}
static void wma_seek(voice *v, queued *q, uint32_t frame)
{
    f4_wma_reset(v->w); v->have = v->at = v->skip = v->pad = v->drained = 0; uint32_t p = 0, bpf = 2 * v->ch; while (p + 1 < q->packets && q->sizes[p] / bpf <= frame) p++;
    uint32_t start = p ? p - 1 : 0; v->pkt = start; wma_fill(v, q);   // a packet earlier, because the frames overlap
    int fr = f4_wma_frame(v->w); uint32_t end = q->sizes[start] / bpf; end -= end % fr; int64_t first = (int64_t)end - v->have;   // the table counts parts of frames, the decoder gives whole ones; at the start of a file one more than the table, which has no sound yet (first is negative)
    if (first <= (int64_t)frame) { v->skip = (int)(frame - first); int k = v->skip < v->have ? v->skip : v->have; v->at = k; v->skip -= k; } else v->pad = (int)(first - frame);
}
static void wma_read(voice *v, queued *q, float *o, uint32_t n)
{
    int ch = v->ch;
    if (!f4_wma_works()) { memset(o, 0, n * ch * 4); return; }
    while (n)
    {
        if (v->pad) { uint32_t k = v->pad < (int)n ? (uint32_t)v->pad : n; memset(o, 0, k * ch * 4); o += k * ch; n -= k; v->pad -= k; continue; }
        if (v->at < v->have) { uint32_t k = v->have - v->at < (int)n ? (uint32_t)(v->have - v->at) : n; memcpy(o, v->pcm + v->at * ch, k * ch * 4); v->at += k; o += k * ch; n -= k; continue; }
        if (v->drained && v->pkt >= q->packets) { memset(o, 0, n * ch * 4); return; }
        wma_fill(v, q);
    }
}
static void pcm_read(const voice *v, const uint8_t *d, float *o, uint32_t n)
{
    n *= v->ch;
    if (v->tag == 3) { memcpy(o, d, n * 4); return; }
    switch (v->bits)
    {
    case 16: { const int16_t *s = (const int16_t *)d; for (uint32_t i = 0; i < n; i++) o[i] = s[i] * (1.f / 32768); break; }
    case 24: for (uint32_t i = 0; i < n; i++, d += 3) o[i] = (int32_t)((uint32_t)d[0] << 8 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 24) * (1.f / 2147483648.f); break;
    case 32: { const int32_t *s = (const int32_t *)d; for (uint32_t i = 0; i < n; i++) o[i] = s[i] * (1.f / 2147483648.f); break; }
    default: for (uint32_t i = 0; i < n; i++) o[i] = (d[i] - 128) * (1.f / 128);
    }
}
static uint32_t fetch(voice *v, float *o, uint32_t n)   // up to n frames of what is queued
{
    uint32_t got = 0;
    for (queued *q; got < n && (q = cur(v));)
    {
        const xa_buffer *b = &q->b; uint32_t end = b->length ? b->begin + b->length : q->total; if (end > q->total) end = q->total;
        if (!v->begun)
        {
            v->begun = 1; v->pos = b->begin < end ? b->begin : end; v->loops = b->loops; note(v, BUFFER_START, b->context);
            if (v->w) { if (v->cont && !v->pos) { v->pkt = q->fed; v->drained = 0; } else wma_seek(v, q, v->pos); }
        }
        uint32_t lb = b->loop_begin, le = b->loop_length ? lb + b->loop_length : end; if (le > end) le = end; if (v->loops && (le <= lb || v->pos > le)) v->loops = 0;
        uint32_t stop = v->loops ? le : end, k = n - got < stop - v->pos ? n - got : stop - v->pos;
        if (k) { if (v->w) wma_read(v, q, o + got * v->ch, k); else pcm_read(v, b->data + (size_t)v->pos * v->bpf, o + got * v->ch, k); got += k; v->pos += k; v->played += k; }
        if (v->pos < stop) continue;
        if (v->loops) { if (v->loops != 255) v->loops--; v->pos = lb; if (v->w) wma_seek(v, q, lb); note(v, LOOP_END, b->context); continue; }
        v->cont = end == q->total && !(b->flags & 0x40); note(v, BUFFER_END, b->context); if (b->flags & 0x40) { note(v, STREAM_END, NULL); v->played = 0; } v->begun = 0; v->from++;
    }
    return got;
}
static int source(voice *v, float *o)   // a pass of 48 kHz sound; 0: silence
{
    int ch = v->ch; uint64_t step = (uint64_t)((double)v->rate * v->ratio / RATE * 4294967296.0); uint32_t need = (uint32_t)((v->phase + N * step) >> 32); float *in = v->in + HIST * ch;
    if (!cur(v)) { if (v->idle) return 0; } else v->idle = 0;
    uint32_t got = fetch(v, in, need); memset(in + got * ch, 0, (need - got) * ch * 4);
    if (step == 1ull << 32 && !v->phase) memcpy(o, v->in + ch, N * ch * 4);
    else for (int i = 0; i < N; i++)
    {
        uint64_t p = v->phase + i * step; const float *a = v->in + (p >> 32) * ch; float t = (uint32_t)p * (1.f / 4294967296.f);
        for (int c = 0; c < ch; c++) { float p0 = a[c], p1 = a[ch + c], p2 = a[2 * ch + c], p3 = a[3 * ch + c]; o[i * ch + c] = p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0))); }
    }
    memmove(v->in, v->in + need * ch, HIST * ch * 4); v->phase = (v->phase + N * step) & 0xffffffff;
    if (!cur(v) && !got) { float s = 0; for (int i = 0; i < HIST * ch; i++) s += fabsf(v->in[i]); if (s == 0) { v->idle = 1; v->phase = 0; } }
    return 1;
}

// ---- a pass
static float *effects(voice *v, float *p, float *spare, int *heard)
{
    for (int i = 0; i < v->nx; i++)
    {
        effect *x = &v->x[i]; float *to = x->same ? p : spare; fx_buffer a = {p, *heard, N}, b = {to, *heard, N};
        if (!*heard) memset(p, 0, N * x->in * 4);
        VT(x->apo, 10, void, uint32_t, const fx_buffer *, uint32_t, fx_buffer *, int32_t)(x->apo, 1, &a, 1, &b, x->on); *heard = b.flags != 0; if (!x->same) { spare = p; p = to; }
    }
    return p;
}
static void deliver(voice *v, float *p, int heard)
{
    static float tmp[N * CH];
    for (int k = 0; k < v->ns; k++)
    {
        send *s = &v->s[k]; int in = v->out, out = s->to->ch, any = 0; float want[CH * CH];
        for (int i = 0; i < in * out; i++) { want[i] = s->m[i] * v->vol * v->chvol[i % in]; if (s->fresh) s->now[i] = want[i]; any |= want[i] != 0 || s->now[i] != 0; }
        s->fresh = 0; if (!any || !heard) { memcpy(s->now, want, in * out * 4); if (!heard) memset(s->lo, 0, sizeof s->lo), memset(s->band, 0, sizeof s->band); continue; }
        const float *q = p; if (s->flags & 0x80 && !(s->f.type == 0 && s->f.freq >= 1 && s->f.q >= 1)) { memcpy(tmp, p, N * in * 4); filter(&s->f, s->lo, s->band, tmp, in, N); q = tmp; }
        float *m = s->to->mix; if (!s->to->heard) { memset(m, 0, N * out * 4); s->to->heard = 1; }
        for (int o = 0; o < out; o++) for (int i = 0; i < in; i++)   // from the last pass's level to this one's, so that no change clicks
        {
            float g = s->now[o * in + i], d = (want[o * in + i] - g) / N; if (g == 0 && d == 0) continue;
            for (int f = 0; f < N; f++) m[f * out + o] += q[f * in + i] * (g + d * (f + 1));
        }
        memcpy(s->now, want, in * out * 4);
    }
}
static void callbacks(engine *e, int slot) { for (int i = 0; i < 8; i++) { LOCK; void *c = e->cb[i]; if (c) e->in_cb++; UNLOCK; if (!c) continue; VT(c, slot, void)(c); LOCK; e->in_cb--; pthread_cond_broadcast(&g_c); UNLOCK; } }
static void free_voice(voice *v)
{
    effect *x = v->x; int nx = v->nx; if (v->w) f4_wma_close(v->w); free(v->pcm); free(v->in); free(v->mix); free(v->s); free(v); drop_chain(x, nx);
}
static void pass(engine *e, float *stereo)   // adds the engine's sound
{
    static float a[N * CH], b[N * CH]; if (e->stopped || !e->master) return; callbacks(e, 0); LOCK; voice *m = e->master;
    if (m)
    {
        struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); uint32_t top = 0; for (voice *v = e->voices; v; v = v->next) { v->heard = 0; if (v->kind == SUBMIX && v->stage > top) top = v->stage; }
        for (voice *v = e->voices; v; v = v->next)
        {
            if (v->kind != SOURCE || !v->run) continue; int heard = source(v, a); if (!heard && !v->nx) { deliver(v, a, 0); continue; } if (heard && v->flags & 8) filter(&v->f, v->flo, v->fband, a, v->ch, N);
            float *p = effects(v, a, b, &heard); deliver(v, p, heard);
        }
        for (uint32_t s = 0; s <= top; s++) for (voice *v = e->voices; v; v = v->next)
        {
            if (v->kind != SUBMIX || v->stage != s) continue; int heard = v->heard; if (heard && v->flags & 8) filter(&v->f, v->flo, v->fband, v->mix, v->ch, N);
            float *p = effects(v, v->mix, b, &heard); deliver(v, p, heard);
        }
        int heard = m->heard; float *p = effects(m, m->mix, b, &heard);
        if (heard) { float k[CH * CH]; default_matrix(k, m->out, 2); for (int f = 0; f < N; f++) for (int o = 0; o < 2; o++) for (int i = 0; i < m->out; i++) stereo[2 * f + o] += p[f * m->out + i] * k[o * m->out + i] * m->vol; }
        clock_gettime(CLOCK_MONOTONIC, &t1); e->used += (t1.tv_sec - t0.tv_sec) * 1000000000ll + t1.tv_nsec - t0.tv_nsec;
    }
    int n = e->nh; happened *h = e->h; e->h = NULL; e->nh = e->room = 0;   // what happened, told without the lock
    for (int i = 0; i < n; i++)
    {
        voice *v = NULL; for (voice *w = e->voices; w; w = w->next) if (w == h[i].v) v = w; if (!v || !v->cb) continue;
        v->busy = 1; void *c = v->cb; UNLOCK;
        if (h[i].what == STREAM_END) VT(c, 2, void)(c); else VT(c, h[i].what, void, void *)(c, h[i].context);
        LOCK; v->busy = 0; pthread_cond_broadcast(&g_c); if (v->zombie) { for (int k = i + 1; k < n; k++) if (h[k].v == v) h[k].v = NULL; UNLOCK; free_voice(v); LOCK; }
    }
    UNLOCK; free(h); callbacks(e, 1);
}
static void render(float *stereo)
{
    memset(stereo, 0, N * 8); t_audio = 1; LOCK; g_passing = 1; engine *e = g_e; UNLOCK; while (e) { pass(e, stereo); LOCK; e = e->next; UNLOCK; }
    f4_film_mix(stereo, N); LOCK; g_passing = 0; pthread_cond_broadcast(&g_c); UNLOCK;
}
void f4_audio_render(float *stereo, int passes) { for (int i = 0; i < passes; i++) render(stereo + 2 * N * i); t_audio = 0; }

// ---- where it goes
static void to16(const float *f, int16_t *o, float vol) { for (int i = 0; i < 2 * N; i++) { float x = f[i] * vol * 32767; o[i] = (int16_t)(x != x ? 0 : x > 32767 ? 32767 : x < -32768 ? -32768 : x); } }
static void wav_head(FILE *f, uint32_t bytes) { uint32_t h[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 2 << 16 | 1, RATE, RATE * 4, 16 << 16 | 4, 0x61746164, bytes}; fseek(f, 0, SEEK_SET); fwrite(h, 4, 11, f); fseek(f, 0, SEEK_END); }
static void *audio_thread(void *p)
{
    float f[2 * N]; int16_t s[2 * N]; float vol = !strcmp(f4_option("audio", "on"), "off") ? 0 : f4_option_int("volume", 100) / 100.f;
#ifdef __SWITCH__
    svcSetThreadPriority(CUR_THREAD_HANDLE, f4_option_int("audio_priority", 0x20)); int n = f4_option_int("audio_buffers", 5); if (n < 2) n = 2; if (n > 16) n = 16;
    Result r = audoutInitialize(); if (R_SUCCEEDED(r)) r = audoutStartAudioOut();
    if (R_SUCCEEDED(r))
    {
        static AudioOutBuffer b[16]; f4_log("sound: audout, %u Hz, %u channels, %d ms ahead; WMA decoder: %s\n", audoutGetSampleRate(), audoutGetChannelCount(), n * 10, f4_wma_works() ? "yes" : "no");
        for (int i = 0; i < n; i++) { if (!b[i].buffer) b[i].buffer = memalign(0x1000, 0x1000); memset(b[i].buffer, 0, 0x1000); b[i].buffer_size = 0x1000; b[i].data_size = N * 4; audoutAppendAudioOutBuffer(&b[i]); }
        while (!g_quit) { AudioOutBuffer *d = NULL; u32 k = 0; if (R_FAILED(audoutWaitPlayFinish(&d, &k, 200000000ull)) || !d) continue; render(f); to16(f, s, vol); memcpy(d->buffer, s, sizeof s); armDCacheFlush(d->buffer, sizeof s); audoutAppendAudioOutBuffer(d); }
        audoutStopAudioOut(); audoutExit(); return NULL;
    }
    f4_log("sound: audout does not open (%#x): the game goes on without\n", r);
#endif
    const char *name = f4_option("audio_wav", ""); FILE *w = *name ? fopen(name, "wb") : NULL; uint32_t bytes = 0; if (w) wav_head(w, 0); struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); int64_t next = t.tv_sec * 1000000000ll + t.tv_nsec;
    f4_log("sound: %s, WMA decoder: %s\n", w ? name : "to nowhere", f4_wma_works() ? "yes" : "no (tools/avcodec.sh)");
    while (!g_quit)
    {
        render(f); if (w) { to16(f, s, vol); fwrite(s, 4, N, w); bytes += N * 4; if (bytes % (RATE * 4) == 0) { wav_head(w, bytes); fflush(w); } }
        next += 10000000; clock_gettime(CLOCK_MONOTONIC, &t); int64_t now = t.tv_sec * 1000000000ll + t.tv_nsec, d = next - now; if (d < -200000000) next = now; if (d > 0) { struct timespec z = {0, d}; nanosleep(&z, NULL); }
    }
    if (w) { wav_head(w, bytes); fclose(w); } return NULL;
}
static void start_thread(void)   // with the lock
{
    if (g_running) return; g_manual = !strcmp(f4_option("audio", "on"), "manual"); if (g_manual) return;
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 1 << 20); g_quit = 0; g_running = !pthread_create(&g_thread, &a, audio_thread, NULL); pthread_attr_destroy(&a); if (!g_running) f4_log("sound: no thread\n");
}

void f4_audio_wanted(void) { LOCK; g_films = 1; start_thread(); UNLOCK; }   // a video has sound; it may come before the game's own sound starts

// ---- the voices' functions, in the order of 2.7's xaudio2.h (IXAudio2Voice has no IUnknown)
static API void v_details(voice *v, xa_details *d) { if (d) *d = (xa_details){v->flags, v->ch, v->kind == SOURCE ? v->rate : RATE}; }
static API int32_t v_sends(voice *v, const xa_sends *l) { if (v->kind == MASTER) return BAD; LOCK; int32_t r = set_sends(v, l); UNLOCK; return r; }
static API int32_t v_chain(voice *v, const xa_chain *c)
{
    effect *x; int32_t r = make_chain(v, c, &x); if (r < 0) return r; int n = c ? (int)c->n : 0, out = n ? x[n - 1].out : v->ch; LOCK;
    if (out != v->out) { v->out = out; for (int i = 0; i < v->ns; i++) default_matrix(v->s[i].m, out, v->s[i].to->ch), v->s[i].fresh = 1; }
    effect *was = v->x; int wn = v->nx; v->x = x; v->nx = n; UNLOCK; drop_chain(was, wn); return 0;
}
static int32_t switch_fx(voice *v, uint32_t i, int on) { LOCK; int ok = i < (uint32_t)v->nx; if (ok) v->x[i].on = on; UNLOCK; return ok ? 0 : BAD; }
static API int32_t v_fx_on(voice *v, uint32_t i, uint32_t set) { return switch_fx(v, i, 1); }
static API int32_t v_fx_off(voice *v, uint32_t i, uint32_t set) { return switch_fx(v, i, 0); }
static API void v_fx_state(voice *v, uint32_t i, int32_t *on) { LOCK; if (on) *on = i < (uint32_t)v->nx && v->x[i].on; UNLOCK; }
static API int32_t v_fx_set(voice *v, uint32_t i, const void *p, uint32_t n, uint32_t set) { LOCK; void *o = i < (uint32_t)v->nx ? v->x[i].par : NULL; if (o) VT(o, 3, void, const void *, uint32_t)(o, p, n); UNLOCK; return o ? 0 : BAD; }
static API int32_t v_fx_get(voice *v, uint32_t i, void *p, uint32_t n) { LOCK; void *o = i < (uint32_t)v->nx ? v->x[i].par : NULL; if (o) VT(o, 4, void, void *, uint32_t)(o, p, n); UNLOCK; return o ? 0 : BAD; }
static xa_filter tame(const xa_filter *f) { xa_filter r = *f; if (!(r.freq > 0)) r.freq = 0; if (r.freq > 1) r.freq = 1; if (!(r.q > 0)) r.q = 1e-3f; if (r.q > 1.5f) r.q = 1.5f; return r; }
static API int32_t v_filter(voice *v, const xa_filter *f, uint32_t set) { if (!f || !(v->flags & 8)) return BAD; LOCK; v->f = tame(f); UNLOCK; return 0; }
static API void v_filter_get(voice *v, xa_filter *f) { if (f) *f = v->f; }
static API int32_t v_send_filter(voice *v, voice *to, const xa_filter *f, uint32_t set) { if (!f) return BAD; LOCK; send *s = find_send(v, to); if (s && s->flags & 0x80) s->f = tame(f); else s = NULL; UNLOCK; return s ? 0 : BAD; }
static API void v_send_filter_get(voice *v, voice *to, xa_filter *f) { LOCK; send *s = find_send(v, to); if (f && s) *f = s->f; UNLOCK; }
static float sane(float x) { return x != x ? 0 : x > 16777216.f ? 16777216.f : x < -16777216.f ? -16777216.f : x; }
static API int32_t v_volume(voice *v, float x, uint32_t set) { LOCK; v->vol = sane(x); UNLOCK; return 0; }
static API void v_volume_get(voice *v, float *x) { if (x) *x = v->vol; }
static API int32_t v_chvol(voice *v, uint32_t n, const float *x, uint32_t set) { if (!x || n != (uint32_t)v->out) return BAD; LOCK; for (uint32_t i = 0; i < n; i++) v->chvol[i] = sane(x[i]); UNLOCK; return 0; }
static API void v_chvol_get(voice *v, uint32_t n, float *x) { for (uint32_t i = 0; x && i < n && i < CH; i++) x[i] = v->chvol[i]; }
static API int32_t v_matrix(voice *v, voice *to, uint32_t in, uint32_t out, const float *m, uint32_t set)
{
    if (!m) return BAD; LOCK; send *s = find_send(v, to); int ok = s && in == (uint32_t)v->out && out == (uint32_t)s->to->ch; if (ok) for (uint32_t i = 0; i < in * out; i++) s->m[i] = sane(m[i]); UNLOCK; return ok ? 0 : BAD;
}
static API void v_matrix_get(voice *v, voice *to, uint32_t in, uint32_t out, float *m) { if (!m) return; LOCK; send *s = find_send(v, to); int ok = s && in == (uint32_t)v->out && out == (uint32_t)s->to->ch; for (uint32_t i = 0; i < in * out; i++) m[i] = ok ? s->m[i] : 0; UNLOCK; }
static API void v_destroy(voice *v)
{
    engine *e = v->e; LOCK; if (v->zombie) { UNLOCK; return; }
    for (voice *w = e->voices; w; w = w->next) for (int i = 0; i < w->ns; i++) if (w->s[i].to == v) { memmove(&w->s[i], &w->s[i + 1], (w->ns - i - 1) * sizeof *w->s); w->ns--; i--; }
    if (e->master == v) e->master = NULL;
    v->run = 0; v->cb = NULL; for (int i = 0; i < e->nh; i++) if (e->h[i].v == v) e->h[i].v = NULL;
    if (v->busy && t_audio) v->zombie = 1; else while (v->busy) pthread_cond_wait(&g_c, &g_l);
    for (voice **p = &e->voices; *p; p = &(*p)->next) if (*p == v) { *p = v->next; break; }
    int now = !v->zombie; UNLOCK; if (now) free_voice(v);
}
static API int32_t s_start(voice *v, uint32_t flags, uint32_t set) { LOCK; if (!v->run) { v->run = 1; for (int i = 0; i < v->ns; i++) v->s[i].fresh = 1; } UNLOCK; return 0; }
static API int32_t s_stop(voice *v, uint32_t flags, uint32_t set) { LOCK; v->run = 0; UNLOCK; return 0; }
static API int32_t s_submit(voice *v, const xa_buffer *b, const xa_wma *w)
{
    if (!b || !b->data || !b->bytes) return BAD; int wma = v->tag == 0x161; if (wma && (!w || !w->sizes || !w->packets)) return BAD;
    LOCK; if (v->to - v->from >= 64) { UNLOCK; return BAD; }
    queued q = {*b, wma ? w->sizes : NULL, wma ? w->packets : 0, 0, 0}; if (wma && q.packets > b->bytes / v->align) q.packets = b->bytes / v->align; q.total = frames_of(v, b, q.sizes, q.packets); v->q[v->to++ % 64] = q; UNLOCK; return 0;
}
static API int32_t s_flush(voice *v)
{
    LOCK; uint32_t keep = v->run && v->begun ? v->from + 1 : v->from;   // what is being played stays, unless the voice stands still
    for (uint32_t i = keep; i != v->to; i++) note(v, BUFFER_END, v->q[i % 64].b.context);
    v->to = keep; if (keep == v->from) { v->begun = 0; v->cont = 0; memset(v->in, 0, HIST * v->ch * 4); v->phase = 0; } UNLOCK; return 0;
}
static API int32_t s_discontinuity(voice *v) { LOCK; if (v->to != v->from) v->q[(v->to - 1) % 64].b.flags |= 0x40; UNLOCK; return 0; }
static API int32_t s_exit_loop(voice *v, uint32_t set) { LOCK; queued *q = cur(v); if (v->begun) v->loops = 0; else if (q) q->b.loops = 0; UNLOCK; return 0; }
static API void s_state(voice *v, xa_state *s) { if (!s) return; LOCK; queued *q = cur(v); s->context = q ? q->b.context : NULL; s->queued = v->to - v->from; s->played = v->played; UNLOCK; }
static API int32_t s_ratio(voice *v, float r, uint32_t set) { LOCK; v->ratio = !(r > 1.f / 1024) ? 1.f / 1024 : r > v->most ? v->most : r; UNLOCK; return 0; }
static API void s_ratio_get(voice *v, float *r) { if (r) *r = v->ratio; }
static API int32_t s_rate(voice *v, uint32_t r) { return BAD; }   // not used by the game
#define VOICE v_details, v_sends, v_chain, v_fx_on, v_fx_off, v_fx_state, v_fx_set, v_fx_get, v_filter, v_filter_get, v_send_filter, v_send_filter_get, v_volume, v_volume_get, v_chvol, v_chvol_get, v_matrix, v_matrix_get, v_destroy
static const void *const voice_vt[] = {VOICE}, *const source_vt[] = {VOICE, s_start, s_stop, s_submit, s_flush, s_discontinuity, s_exit_loop, s_state, s_ratio, s_ratio_get, s_rate};

// ---- the engine's
static voice *new_voice(engine *e, int kind, int ch, uint32_t flags) { voice *v = calloc(1, sizeof *v); if (!v) return NULL; v->vt = kind == SOURCE ? source_vt : voice_vt; v->kind = kind; v->e = e; v->ch = v->out = ch; v->flags = flags; v->rate = RATE; v->vol = 1; v->f = (xa_filter){0, 1, 1}; for (int i = 0; i < CH; i++) v->chvol[i] = 1; return v; }
static int32_t finish(voice *v, const xa_sends *s, const xa_chain *c, voice **out)
{
    int32_t r = make_chain(v, c, &v->x); if (r >= 0) { v->nx = c ? (int)c->n : 0; if (v->nx) v->out = v->x[v->nx - 1].out; LOCK; if (v->kind != MASTER) r = set_sends(v, s); if (r >= 0) { v->next = v->e->voices; v->e->voices = v; if (v->kind == MASTER) v->e->master = v; } UNLOCK; }
    if (r < 0) { free_voice(v); return r; } *out = v; return 0;
}
static API uint32_t e_add(engine *e) { return __atomic_add_fetch(&e->refs, 1, __ATOMIC_SEQ_CST); }
static API int32_t e_qi(engine *e, const f4_guid *i, void **o) { static const f4_guid iu = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, ia = {0x8bcf1f58, 0x9fe7, 0x4583, {0x8a, 0xc6, 0xe2, 0xad, 0xc4, 0x65, 0xc8, 0xbb}}; if (memcmp(i, &iu, 16) && memcmp(i, &ia, 16)) { *o = NULL; return HR(0x80004002); } e_add(e); *o = e; return 0; }
static API uint32_t e_release(engine *e)
{
    uint32_t n = __atomic_sub_fetch(&e->refs, 1, __ATOMIC_SEQ_CST); if (n) return n;
    LOCK; for (engine **p = &g_e; *p; p = &(*p)->next) if (*p == e) { *p = e->next; break; } int last = !g_e && g_running && !t_audio && !g_films; if (last) g_quit = 1; while (!t_audio && !last && g_passing) pthread_cond_wait(&g_c, &g_l); UNLOCK;   // the pass that may still use it
    if (last) { pthread_join(g_thread, NULL); g_running = 0; }
    while (e->voices) v_destroy(e->voices); free(e->h); free(e); return 0;
}
static API int32_t e_count(engine *e, uint32_t *n) { if (n) *n = 1; return 0; }
static API int32_t e_device(engine *e, uint32_t i, xa_device *d)
{
    if (i || !d) return BAD; memset(d, 0, sizeof *d); for (int k = 0; k < 8; k++) d->id[k] = d->name[k] = "Speakers"[k]; d->role = 15;   // the usual one for everything, games too
    d->f = (format_ex){{0xfffe, 2, RATE, RATE * 8, 8, 32, 22}, 32, 3, {3, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}}; return 0;
}
static API int32_t e_init(engine *e, uint32_t flags, uint32_t cpu) { LOCK; start_thread(); UNLOCK; return 0; }
static API int32_t e_listen(engine *e, void *cb) { LOCK; int k = -1; for (int i = 0; i < 8; i++) if (!e->cb[i] && k < 0) k = i; if (k >= 0) e->cb[k] = cb; UNLOCK; return k < 0 ? BAD : 0; }
static API void e_unlisten(engine *e, void *cb) { LOCK; for (int i = 0; i < 8; i++) if (e->cb[i] == cb) e->cb[i] = NULL; while (e->in_cb && !t_audio) pthread_cond_wait(&g_c, &g_l); UNLOCK; }
static API int32_t e_source(engine *e, voice **out, const format *f, uint32_t flags, float most, void *cb, const xa_sends *s, const xa_chain *c)
{
    if (!out || !f) return BAD; *out = NULL; uint32_t tag = f->tag; if (tag == 0xfffe) tag = ((const format_ex *)f)->sub.a;
    if (f->channels < 1 || f->channels > CH || f->rate < 1000 || f->rate > 200000 || !f->align || !(tag == 1 || tag == 0x161 || (tag == 3 && f->bits == 32))) { f4_log("sound: format %#x, %u channels, %u Hz, %u bits is not known\n", tag, f->channels, f->rate, f->bits); return HR(0x88890008); }
    voice *v = new_voice(e, SOURCE, f->channels, flags); if (!v) return HR(0x8007000e); v->tag = tag; v->bits = f->bits; v->align = f->align; v->bpf = tag == 0x161 ? 2 * f->channels : f->align; v->rate = f->rate; v->cb = cb; v->ratio = 1; v->most = most >= 1 ? (most > 1024 ? 1024 : most) : most > 0 ? most : 2; v->idle = 1;
    size_t in = (size_t)((double)f->rate * v->most / RATE * N) + HIST + 8; v->in = calloc(in * f->channels, 4);
    if (tag == 0x161) { v->w = f4_wma_open(f->rate, f->channels, f->bytes, f->align); v->pcm = malloc(F4_WMA_MOST * 4 * f->channels); if (!v->w) f4_log("sound: the WMA decoder does not take %u Hz, %u channels\n", f->rate, f->channels); }
    if (!v->in || (tag == 0x161 && (!v->w || !v->pcm))) { free_voice(v); return HR(0x8007000e); } return finish(v, s, c, out);
}
static API int32_t e_submix(engine *e, voice **out, uint32_t ch, uint32_t rate, uint32_t flags, uint32_t stage, const xa_sends *s, const xa_chain *c)
{
    if (!out || !ch || ch > CH) return BAD; *out = NULL; if (rate != RATE) f4_log("sound: a submix voice of %u Hz runs at 48000\n", rate); voice *v = new_voice(e, SUBMIX, ch, flags); if (!v) return HR(0x8007000e); v->mix = calloc(N * CH, 4); v->stage = stage > 255 ? 255 : stage;   // the game says -1: last
    return finish(v, s, c, out);
}
static API int32_t e_master(engine *e, voice **out, uint32_t ch, uint32_t rate, uint32_t flags, uint32_t device, const xa_chain *c)
{
    if (!out || device || e->master) return BAD; *out = NULL; voice *v = new_voice(e, MASTER, ch ? (ch > CH ? CH : ch) : 2, flags); if (!v) return HR(0x8007000e); v->mix = calloc(N * CH, 4); return finish(v, NULL, c, out);
}
static API int32_t e_start(engine *e) { e->stopped = 0; return 0; }
static API void e_stop(engine *e) { e->stopped = 1; }
static API int32_t e_commit(engine *e, uint32_t set) { return 0; }   // changes take effect at once; the game never asks for sets of them
static API void e_performance(engine *e, uint32_t *d) { if (!d) return; memset(d, 0, 64); LOCK; int n = 0, a = 0; for (voice *v = e->voices; v; v = v->next) if (v->kind == SOURCE) n++, a += v->run && !v->idle; memcpy(d, &e->used, 8); UNLOCK; d[9] = a; d[10] = n; }
static API void e_debug(engine *e, const void *c, void *r) {}
int32_t f4_xaudio2_create(void **out)
{
    static const void *const vt[] = {e_qi, e_add, e_release, e_count, e_device, e_init, e_listen, e_unlisten, e_source, e_submix, e_master, e_start, e_stop, e_commit, e_performance, e_debug};
    engine *e = calloc(1, sizeof *e); if (!e) return HR(0x8007000e); e->vt = vt; e->refs = 1; LOCK; e->next = g_e; g_e = e; UNLOCK; *out = e; return 0;
}
