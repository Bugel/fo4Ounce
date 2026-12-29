// bink2w64: the game's videos. Bink 2 has no decoder for ARM, so the .bk2 files are converted on the PC (video/convert.sh: decoded by the game's own bink2w64.dll) to .f4v files, which are
// H.264 with 16-bit sound between the pictures (their layout: video/pack.c). They lie next to the .bk2 files, or in the folder of the option video_dir. A video without one is not played.
// One thread reads ahead, one decodes ahead; the game's thread only takes finished pictures and never waits for more than the first one. The sound is mixed in by f4_audio.c and is the clock;
// without sound (the picture behind the main menu) the system's clock is. Decoder: FFmpeg 7.1's h264 (LGPL 2.1 or later; as built in the Switch toolchain GPL 2 or later).
// Options: videos = on, off; video_dir = <folder>; video_threads = 1..4.
#include "f4_dev.h"
#include "f4_fs.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if (defined(__SWITCH__) || defined(F4_AVCODEC)) && __has_include(<libavcodec/avcodec.h>)
#define HAVE 1
#include <arm_neon.h>
#include <libavcodec/avcodec.h>
extern const AVCodec ff_h264_decoder;
enum { AHEAD = 6, RING = 16 << 20, PIECE = 256 << 10, SOUND = 48000 * 10 };   // pictures, bytes of the file, bytes of one reading, frames of sound
typedef int piece(AVCodecContext *, void *); typedef struct { piece *what; int (*all)(AVCodecContext *, piece *, void *, int *, int, int); } sharing;
typedef struct film
{
    struct { uint32_t w, h, frames, num, last, rate, div, pad[57]; } b;        // what the game may look at: Bink's own start of its structure
    struct film *next; char name[64]; f4_native_file file; int64_t size; uint32_t biggest; int sound; pthread_mutex_t l; pthread_cond_t c; pthread_t reader, decoder; int threads; volatile int stop, dead;
    uint8_t *ring; uint64_t in, out;                                           // bytes read, bytes taken
    AVCodecContext *cc; sharing sh; AVPacket *pk; AVFrame *q[AHEAD], *cur; uint64_t qi, qo; // pictures decoded, taken
    int have; uint64_t n;                                                      // cur is picture n; n counts on when the film starts again
    int16_t *pcm; uint64_t si, so, last; int live, over; double heard; float vol, now_vol;   // sound: put in, taken; the time of the last pass
    int started, paused; double pos, then; uint32_t skipped, starved; double most, used;
} film;
static film *g_films; static pthread_mutex_t g_l = PTHREAD_MUTEX_INITIALIZER; static int g_tracks = -1;
#ifdef __SWITCH__
static double latency(void) { return f4_option_int("audio_buffers", 5) * .01; }
static void place(int core) { u64 can = 0; svcGetInfo(&can, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0); if (!(can >> core & 1)) for (core = 0; !(can >> core & 1); core++) {} svcSetThreadCoreMask(CUR_THREAD_HANDLE, core, (u32)can); svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2b); }
#else
static double latency(void) { return 0; }
static void place(int core) {}
#endif
// Every picture is in four slices: two threads share them (option video_threads). FFmpeg makes the second one; it goes to a core of its own with its first piece of work.
static __thread int t_placed;
static int one_piece(AVCodecContext *c, void *p) { if (!t_placed) { t_placed = 1; place(3); } return ((sharing *)c->opaque)->what(c, p); }
static int share(AVCodecContext *c, piece *f, void *a, int *r, int n, int size) { sharing *s = c->opaque; s->what = f; return s->all(c, one_piece, a, r, n, size); }
static double wall(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void nap(film *f) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_nsec += 20000000; if (t.tv_nsec >= 1000000000) t.tv_nsec -= 1000000000, t.tv_sec++; pthread_cond_timedwait(&f->c, &f->l, &t); }

// ---- the two threads
static void *read_ahead(void *p)   // the file into the ring, over and over: after its end comes its start (behind the head)
{
    film *f = p; place(1); int64_t at = 64;
    for (;;)
    {
        pthread_mutex_lock(&f->l); while (!f->stop && f->in - f->out > RING - PIECE) nap(f); int stop = f->stop; uint64_t in = f->in; pthread_mutex_unlock(&f->l); if (stop) return NULL;
        int64_t k = PIECE - (int64_t)(in % PIECE); if (k > f->size - at) k = f->size - at; int64_t got = f4_os_read(&f->file, f->ring + in % RING, k, at);
        pthread_mutex_lock(&f->l); if (got <= 0) { f4_log("video: %s cannot be read at %lld (%lld)\n", f->name, (long long)at, (long long)got); f->dead = 1; } else f->in += got; pthread_cond_broadcast(&f->c); pthread_mutex_unlock(&f->l); if (got <= 0) return NULL;
        at += got; if (at >= f->size) at = 64;
    }
}
static int take(film *f, void *to, uint32_t n)
{
    while (n)
    {
        pthread_mutex_lock(&f->l); while (!f->stop && !f->dead && f->in == f->out) nap(f); uint64_t k = f->in - f->out, out = f->out; pthread_mutex_unlock(&f->l); if (f->stop || !k) return 0;
        if (k > n) k = n; if (k > RING - out % RING) k = RING - out % RING; memcpy(to, f->ring + out % RING, k); to = (char *)to + k; n -= k;
        pthread_mutex_lock(&f->l); f->out += k; pthread_cond_broadcast(&f->c); pthread_mutex_unlock(&f->l);
    }
    return 1;
}
static int pictures(film *f)   // what the decoder has ready, into the queue; 0: stop
{
    for (;;)
    {
        pthread_mutex_lock(&f->l); while (!f->stop && f->qi - f->qo >= AHEAD) nap(f); AVFrame *a = f->q[f->qi % AHEAD]; pthread_mutex_unlock(&f->l); if (f->stop) return 0;
        if (avcodec_receive_frame(f->cc, a)) return 1;
        if (a->width != (int)f->b.w || a->height != (int)f->b.h || (a->format != AV_PIX_FMT_YUV420P && a->format != AV_PIX_FMT_YUVJ420P)) { f4_log("video: %s: a picture of %dx%d, format %d\n", f->name, a->width, a->height, a->format); return 0; }
        pthread_mutex_lock(&f->l); f->qi++; pthread_cond_broadcast(&f->c); pthread_mutex_unlock(&f->l);
    }
}
static void *decode_ahead(void *p)
{
    film *f = p; place(2); t_placed = 1; static const char what[] = "the film ends in the middle"; int16_t *s = malloc(48000 * 8); const char *bad = NULL; if (!s) bad = "no memory";
    while (!bad && !f->stop)
    {
        for (uint32_t i = 0; i < f->b.frames && !bad && !f->stop; i++)
        {
            uint32_t h[4]; if (!take(f, h, 16)) { bad = what; break; } if (h[0] > f->biggest || h[1] > 48000 * 8 || h[1] & 3 || av_new_packet(f->pk, h[0])) { bad = "damaged"; break; }
            if (!take(f, f->pk->data, h[0]) || !take(f, s, h[1])) { bad = what; break; } if (h[2] & 1) f->pk->flags |= AV_PKT_FLAG_KEY;
            if (h[1] && f->sound)
            {
                uint32_t n = h[1] / 4; pthread_mutex_lock(&f->l); while (!f->stop && f->si - f->so + n > SOUND) nap(f); pthread_mutex_unlock(&f->l); if (f->stop) break;
                uint32_t at = f->si % SOUND, k = n < SOUND - at ? n : SOUND - at; memcpy(f->pcm + 2 * at, s, k * 4); memcpy(f->pcm, s + 2 * k, (n - k) * 4); pthread_mutex_lock(&f->l); f->si += n; pthread_mutex_unlock(&f->l);
            }
            double t = wall(); int r = avcodec_send_packet(f->cc, f->pk); av_packet_unref(f->pk); if (r) { bad = "the decoder refuses it"; break; } t = wall() - t; f->used += t; if (t > f->most) f->most = t; if (!pictures(f)) { bad = what; break; }
        }
        if (bad || f->stop) break; f->last = f->si; __atomic_store_n(&f->over, 1, __ATOMIC_RELEASE);   // no more sound (the films that start again have none)
        avcodec_send_packet(f->cc, NULL); if (!pictures(f)) break; avcodec_flush_buffers(f->cc);
    }
    if (bad && !f->stop) f4_log("video: %s: %s\n", f->name, bad); free(s); pthread_mutex_lock(&f->l); f->last = f->si; f->over = 1; f->dead = 1; pthread_cond_broadcast(&f->c); pthread_mutex_unlock(&f->l); return NULL;
}

// ---- time and sound
static double now(film *f)   // seconds of the film; with f->l
{
    double t = wall(), d = t - f->then; f->then = t; if (!f->started || f->paused) return f->pos; if (d > .25) d = .25; f->pos += d;   // the game stood still: the film did too
    if (f->sound && f->live && !(f->over && f->so >= f->last))
    {
        if (t - f->heard > .15) f->live = 0;   // nobody plays it
        else { double s = f->so / 48000. - latency() + (t - f->heard < .01 ? t - f->heard : .01), e = s - f->pos; if (s < 0) s = e = 0; if (e > .1 || e < -.1) f->pos = s; else f->pos += e * .05; }
    }
    return f->pos;
}
void f4_film_mix(float *stereo, int n)   // the sound thread, every 10 ms
{
    pthread_mutex_lock(&g_l);
    for (film *f = g_films; f; f = f->next)
    {
        if (!f->sound) continue; pthread_mutex_lock(&f->l);
        if (f->started && !f->paused)
        {
            double t = wall(); if (!f->live) { now(f); uint64_t s = (uint64_t)((f->pos + latency()) * 48000); if (f->pos > .05 && s > f->so) f->so = s < f->si ? s : f->si; f->live = 1; }
            uint64_t k = f->si - f->so; if (k > (uint64_t)n) k = n; float v = f->now_vol, d = (f->vol - v) / n; for (uint64_t i = 0; i < k; i++) { const int16_t *s = f->pcm + 2 * ((f->so + i) % SOUND); v += d; stereo[2 * i] += s[0] * v * (1.f / 32768); stereo[2 * i + 1] += s[1] * v * (1.f / 32768); }
            f->now_vol = f->vol; f->so += k; f->heard = t; if (k < (uint64_t)n && !f->over) f->starved++; if (k) pthread_cond_broadcast(&f->c);
        }
        pthread_mutex_unlock(&f->l);
    }
    pthread_mutex_unlock(&g_l);
}
static double due(film *f, uint64_t n) { return (double)n * f->b.div / f->b.rate; }

// ---- Bink's functions
API void w_BinkClose(void *b)
{
    film *f = b; if (!f) return; pthread_mutex_lock(&g_l); for (film **p = &g_films; *p; p = &(*p)->next) if (*p == f) { *p = f->next; break; } pthread_mutex_unlock(&g_l);
    pthread_mutex_lock(&f->l); f->stop = 1; pthread_cond_broadcast(&f->c); pthread_mutex_unlock(&f->l); if (f->threads > 0) pthread_join(f->reader, NULL); if (f->threads > 1) pthread_join(f->decoder, NULL);
    if (f->threads > 1) f4_log("video: %s ends at picture %llu of %u; %u left out, %u times no sound ready; decoding %.1f ms a picture, at most %.1f\n", f->name, (unsigned long long)f->n + f->have, f->b.frames, f->skipped, f->starved, f->qi ? f->used * 1000 / f->qi : 0, f->most * 1000);
    if (f->size) f4_os_close(&f->file); for (int i = 0; i < AHEAD; i++) av_frame_free(&f->q[i]); av_frame_free(&f->cur); av_packet_free(&f->pk); avcodec_free_context(&f->cc); free(f->ring); free(f->pcm); pthread_mutex_destroy(&f->l); pthread_cond_destroy(&f->c); free(f);
}
API void *w_BinkOpen(const char *name, uint32_t flags)
{
    if ((uintptr_t)name < 65536 || !strcmp(f4_option("videos", "on"), "off")) return NULL; char u[F4_PATH], full[F4_PATH], host[F4_PATH + 80]; f4_from_ansi(u, sizeof u - 4, name); char *dot = strrchr(u, '.'), *cut = strrchr(u, '\\'); if (!dot || dot < cut) return NULL; strcpy(dot, ".f4v");
    const char *own = f4_option("video_dir", ""), *file = cut ? cut + 1 : u; if (*own) snprintf(host, sizeof host, "%s/%s", own, file); else if (f4_full(u, full) || f4_host(full, host)) return NULL;
    film *f = calloc(1, sizeof *f); if (!f) return NULL; snprintf(f->name, sizeof f->name, "%s", file); pthread_mutex_init(&f->l, NULL); pthread_cond_init(&f->c, NULL); f->vol = f->now_vol = 1;
    uint32_t h[16]; int e = f4_os_open(host, 0, &f->file); if (e) { f4_log("video: %s is not played: %s is not there (%d)\n", name, host, e); w_BinkClose(f); return NULL; } f->size = f4_os_size(&f->file); if (f->size < 1) f->size = 1;
    if (f4_os_read(&f->file, h, 64, 0) != 64 || h[0] != 0x31563446 || !h[1] || !h[2] || h[1] > 4096 || h[2] > 4096 || h[1] & 1 || h[2] & 1 || !h[3] || !h[4] || !h[5] || h[7] > RING) { f4_log("video: %s is damaged\n", host); w_BinkClose(f); return NULL; }
    f->b.w = h[1]; f->b.h = h[2]; f->b.frames = h[3]; f->b.num = 1; f->b.rate = h[4]; f->b.div = h[5]; f->biggest = h[7]; f->sound = h[6] && g_tracks; f->ring = malloc(RING); if (f->sound) f->pcm = malloc(SOUND * 4);
    int ok = f->ring && (!f->sound || f->pcm); for (int i = 0; i < AHEAD; i++) ok &= !!(f->q[i] = av_frame_alloc()); ok &= !!(f->cur = av_frame_alloc()); ok &= !!(f->pk = av_packet_alloc()); ok &= !!(f->cc = avcodec_alloc_context3(&ff_h264_decoder));
    if (ok) { int n = f4_option_int("video_threads", 2); f->cc->thread_count = n < 1 ? 1 : n > 4 ? 4 : n; f->cc->thread_type = FF_THREAD_SLICE; ok = !avcodec_open2(f->cc, &ff_h264_decoder, NULL); if (ok && f->cc->active_thread_type == FF_THREAD_SLICE) { f->cc->opaque = &f->sh; f->sh.all = f->cc->execute; f->cc->execute = share; } }
    if (ok) { pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 1 << 20); if (!pthread_create(&f->reader, &a, read_ahead, f)) { f->threads = 1; if (!pthread_create(&f->decoder, &a, decode_ahead, f)) f->threads = 2; } pthread_attr_destroy(&a); ok = f->threads == 2; }
    if (!ok) { f4_log("video: %s: no memory\n", f->name); w_BinkClose(f); return NULL; }
    f4_log("video: %s, %ux%u, %u pictures, %.2f a second, sound: %s, %d threads\n", f->name, f->b.w, f->b.h, f->b.frames, (double)f->b.rate / f->b.div, f->sound ? "yes" : "no", f->cc->thread_count); if (f->sound) f4_audio_wanted();
    pthread_mutex_lock(&g_l); f->next = g_films; g_films = f; pthread_mutex_unlock(&g_l); return f;
}
API int w_BinkPause(void *b, int on) { film *f = b; if (!f) return 0; pthread_mutex_lock(&f->l); now(f); f->paused = on != 0; if (on) f->live = 0; pthread_mutex_unlock(&f->l); return on; }
API int w_BinkWait(void *b)   // 1: it is not time yet
{
    film *f = b; pthread_mutex_lock(&f->l); double t = now(f); int wait = f->paused || (!f->have && f->qi == f->qo && !f->dead) || (f->started && t < due(f, f->n)); pthread_mutex_unlock(&f->l); return wait;
}
API int w_BinkDoFrame(void *b)
{
    film *f = b; pthread_mutex_lock(&f->l); double t0 = wall();
    if (!f->have)
    {
        while (f->qi == f->qo && !f->dead && wall() - t0 < 3) nap(f);
        if (f->qi != f->qo) { AVFrame **q = &f->q[f->qo % AHEAD], *a = *q; *q = f->cur; f->cur = a; f->qo++; pthread_cond_broadcast(&f->c); } f->have = 1;   // a film that broke off keeps its last picture and ends when it should
        if (!f->started) { f->started = 1; f->then = wall(); f->pos = 0; }
    }
    pthread_mutex_unlock(&f->l); return 0;
}
API void w_BinkNextFrame(void *b) { film *f = b; pthread_mutex_lock(&f->l); f->have = 0; f->n++; f->b.last = f->b.num; f->b.num = (uint32_t)(f->n % f->b.frames) + 1; pthread_mutex_unlock(&f->l); }
API int w_BinkShouldSkip(void *b)   // the picture after this one is due already, and ready
{
    film *f = b; pthread_mutex_lock(&f->l); int skip = f->started && !f->paused && f->qi != f->qo && now(f) >= due(f, f->n + 1) && (f->n + 1) % f->b.frames; if (skip) f->skipped++; pthread_mutex_unlock(&f->l); return skip;
}
static inline uint8_t in8(int x) { return x < 0 ? 0 : x > 255 ? 255 : x; }
static void row(const uint8_t *y, const uint8_t *u, const uint8_t *v, uint8_t *o, uint32_t n)   // BT.601, full range, to B G R 0; every colour sample for two pixels, as Bink does it
{
    uint32_t x = 0; const int16x8_t half = vdupq_n_s16(128); uint8x16x4_t p; p.val[3] = vdupq_n_u8(0);
    for (; x + 16 <= n; x += 16, o += 64)
    {
        uint8x16_t l = vld1q_u8(y + x); int16x8_t b = vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(vld1_u8(u + x / 2))), half), r = vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(vld1_u8(v + x / 2))), half);
        int16x8_t rb = vaddq_s16(b, vqrdmulhq_n_s16(b, 25297)), rr = vaddq_s16(r, vqrdmulhq_n_s16(r, 13173)), rg = vcombine_s16(vrshrn_n_s32(vmlal_n_s16(vmull_n_s16(vget_low_s16(b), 11277), vget_low_s16(r), 23401), 15), vrshrn_n_s32(vmlal_n_s16(vmull_n_s16(vget_high_s16(b), 11277), vget_high_s16(r), 23401), 15));
        int16x8_t a = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(l))), z = vreinterpretq_s16_u16(vmovl_u8(vget_high_u8(l)));
        p.val[0] = vcombine_u8(vqmovun_s16(vaddq_s16(a, vzip1q_s16(rb, rb))), vqmovun_s16(vaddq_s16(z, vzip2q_s16(rb, rb)))); p.val[1] = vcombine_u8(vqmovun_s16(vsubq_s16(a, vzip1q_s16(rg, rg))), vqmovun_s16(vsubq_s16(z, vzip2q_s16(rg, rg))));
        p.val[2] = vcombine_u8(vqmovun_s16(vaddq_s16(a, vzip1q_s16(rr, rr))), vqmovun_s16(vaddq_s16(z, vzip2q_s16(rr, rr)))); vst4q_u8(o, p);
    }
    for (; x < n; x++, o += 4) { int l = y[x], b = u[x / 2] - 128, r = v[x / 2] - 128; o[0] = in8(l + b + ((b * 25297 + 16384) >> 15)); o[1] = in8(l - ((b * 11277 + r * 23401 + 16384) >> 15)); o[2] = in8(l + r + ((r * 13173 + 16384) >> 15)); o[3] = 0; }
}
API int w_BinkCopyToBufferRect(void *b, void *to, uint32_t pitch, uint32_t h, uint32_t x, uint32_t y, uint32_t sx, uint32_t sy, uint32_t sw, uint32_t sh, uint32_t flags)   // the game: 32 bits, B first; 0: done
{
    film *f = b; AVFrame *a = f->cur; if (sx & 1 || sx >= f->b.w || sy >= f->b.h) return 0; if (sw > f->b.w - sx) sw = f->b.w - sx; if (sh > f->b.h - sy) sh = f->b.h - sy;
    for (uint32_t i = 0; i < sh; i++) { uint8_t *o = (uint8_t *)to + (size_t)(y + i) * pitch + x * 4; uint32_t l = sy + i; if (!a->data[0]) memset(o, 0, sw * 4); else row(a->data[0] + (size_t)l * a->linesize[0] + sx, a->data[1] + (size_t)(l / 2) * a->linesize[1] + sx / 2, a->data[2] + (size_t)(l / 2) * a->linesize[2] + sx / 2, o, sw); }
    return 0;
}
API void w_BinkSetVolume(void *b, uint32_t track, int32_t v) { film *f = b; if (!f) return; pthread_mutex_lock(&f->l); f->vol = v < 0 ? 0 : v > 65536 ? 2 : v / 32768.f; if (!f->started) f->now_vol = f->vol; pthread_mutex_unlock(&f->l); }
API void w_BinkSetSoundTrack(uint32_t n, uint32_t *t) { g_tracks = (int)n; if (n && t && t[0] != 1) f4_log("video: speech %u is asked for; the files have the English one\n", t[0]); }
#else
void f4_film_mix(float *stereo, int n) {}
API void *w_BinkOpen(const char *name, uint32_t flags) { f4_log("video: %s is not played: no decoder in this program\n", (uintptr_t)name > 65536 ? name : "(from memory)"); return NULL; }
API void w_BinkClose(void *b) {}
API int w_BinkPause(void *b, int on) { return on; }
API int w_BinkWait(void *b) { return 0; }
API int w_BinkDoFrame(void *b) { return 1; }
API void w_BinkNextFrame(void *b) {}
API int w_BinkShouldSkip(void *b) { return 0; }
API int w_BinkCopyToBufferRect(void *b, void *to, uint32_t pitch, uint32_t h, uint32_t x, uint32_t y, uint32_t sx, uint32_t sy, uint32_t sw, uint32_t sh, uint32_t flags) { return 1; }
API void w_BinkSetVolume(void *b, uint32_t track, int32_t v) {}
API void w_BinkSetSoundTrack(uint32_t n, uint32_t *t) {}
#endif
API int w_BinkSetSoundSystem(void *open, uint64_t p) { return 1; }
API void *w_BinkOpenDirectSound(uint64_t p) { return NULL; }
