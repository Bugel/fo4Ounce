// WMA 2 (format 0x161), in which all of the game's speech, music and most effects are (XWMA files: 44.1 kHz mono 32 and 48 kbit/s, 48 kHz stereo 48 and 64).
// Decoder: FFmpeg 7.1's wmav2 (libavcodec/wmadec.c, wma.c: LGPL 2.1 or later). The library of the Switch toolchain, which is used here, was built with
// --enable-gpl, so as built it counts as GPL 2 or later. It is linked without its list of codecs: only the parts for WMA 2 get in.
// On the PC: the same library, fetched by tools/avcodec.sh. Without it sounds of this kind play as silence of the right length.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "f4_dev.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if (defined(__SWITCH__) || defined(F4_AVCODEC)) && __has_include(<libavcodec/avcodec.h>)
#define HAVE 1
#include <libavcodec/avcodec.h>
extern const AVCodec ff_wmav2_decoder; extern const char ff_null_bsf[];
// these stand in for the library's lists of everything
const AVCodec *avcodec_find_decoder(enum AVCodecID id) { return id == AV_CODEC_ID_WMAV2 ? &ff_wmav2_decoder : NULL; }
const AVCodec *avcodec_find_encoder(enum AVCodecID id) { return NULL; }
const AVCodec *avcodec_find_decoder_by_name(const char *n) { return NULL; }
const AVCodec *avcodec_find_encoder_by_name(const char *n) { return NULL; }
const AVCodec *av_codec_iterate(void **o) { return NULL; }
const void *av_bsf_get_by_name(const char *n) { return ff_null_bsf; }
const void *av_bsf_iterate(void **o) { return NULL; }
void av_log(void *c, int level, const char *f, ...) { if (level > AV_LOG_ERROR) return; char t[300]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); f4_log("sound decoder: %s", t); }
#ifndef __SWITCH__   // what the Switch's build of the library wants of the Switch's C library (tools/avcodec.sh gives these names); each decoder is only used by one thread at a time
#include <errno.h>
#include <pthread.h>
int *ffc_errno(void) { return &errno; } void *ffc_getreent(void) { static long r[256]; return r; } long ffc_svcGetInfo(void) { return -1; }
int ffc_pthread_mutex_init(void *m, void *a) { return 0; } int ffc_pthread_mutex_destroy(void *m) { return 0; } int ffc_pthread_mutex_lock(void *m) { return 0; } int ffc_pthread_mutex_unlock(void *m) { return 0; }
static pthread_mutex_t g_once = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;   // several game threads make voices, and one table's start may need another's
int ffc_pthread_once(int *o, void (*f)(void)) { static int *done[64]; int r = 1; pthread_mutex_lock(&g_once); for (int i = 0; i < 64 && r; i++) { if (done[i] == o) r = 0; else if (!done[i]) { f(); for (; done[i]; i++) {} done[i] = o; r = 0; } } pthread_mutex_unlock(&g_once); return r; }
int ffc_pthread_cond_init(void *c, void *a) { return 0; } int ffc_pthread_cond_destroy(void *c) { return 0; } int ffc_pthread_cond_signal(void *c) { return 0; } int ffc_pthread_cond_broadcast(void *c) { return 0; }
int ffc_pthread_cond_wait(void *c, void *m) { return 0; } int ffc_pthread_create(void *t, void *a, void *f, void *p) { return 11; } int ffc_pthread_join(void *t, void **r) { return 3; }
#endif
#endif
struct f4_wma { int ch, bytes, frame, flushed;
#ifdef HAVE
    AVCodecContext *c; AVPacket *p; AVFrame *f;
#endif
};
int f4_wma_works(void)
{
#ifdef HAVE
    return 1;
#else
    return 0;
#endif
}
f4_wma *f4_wma_open(int rate, int ch, int bytes_per_second, int packet)
{
    f4_wma *w = calloc(1, sizeof *w); if (!w || ch < 1 || ch > 2 || rate < 8000 || rate > 48000 || packet < 1 || packet > 65536) { free(w); return NULL; }
    w->ch = ch; w->bytes = packet; w->frame = rate <= 16000 ? 512 : rate <= 22050 ? 1024 : 2048;
#ifdef HAVE
    AVCodecContext *c = w->c = avcodec_alloc_context3(&ff_wmav2_decoder); w->p = av_packet_alloc(); w->f = av_frame_alloc(); if (!c || !w->p || !w->f) { f4_wma_close(w); return NULL; }
    c->sample_rate = rate; av_channel_layout_default(&c->ch_layout, ch); c->bit_rate = bytes_per_second * 8ll; c->block_align = packet; c->flags2 |= AV_CODEC_FLAG2_SKIP_MANUAL;   // f4_audio.c decides with the files' packet tables what of the start is left out
    c->extradata = av_mallocz(6 + AV_INPUT_BUFFER_PADDING_SIZE); c->extradata_size = 6; c->extradata[4] = 31;   // XWMA files leave these flags out; they are always the same
    c->thread_count = 1; if (avcodec_open2(c, &ff_wmav2_decoder, NULL)) { f4_wma_close(w); return NULL; }
#endif
    return w;
}
int f4_wma_frame(const f4_wma *w) { return w->frame; }
int f4_wma_decode(f4_wma *w, const void *packet, float *out)
{
#ifdef HAVE
    if (w->flushed) { if (!packet) return 0; avcodec_flush_buffers(w->c); w->flushed = 0; }
    if (packet) { if (av_new_packet(w->p, w->bytes)) return 0; memcpy(w->p->data, packet, w->bytes); int e = avcodec_send_packet(w->c, w->p); av_packet_unref(w->p); if (e) return 0; }
    else { avcodec_send_packet(w->c, NULL); w->flushed = 1; }
    int n = 0;
    while (!avcodec_receive_frame(w->c, w->f))
    {
        int k = w->f->nb_samples; if (n + k > F4_WMA_MOST) k = F4_WMA_MOST - n; const float *a = (const float *)w->f->extended_data[0];
        if (w->ch == 1) memcpy(out + n, a, k * 4); else { const float *b = (const float *)w->f->extended_data[1]; for (int i = 0; i < k; i++) out[2 * (n + i)] = a[i], out[2 * (n + i) + 1] = b[i]; }
        n += k;
    }
    return n;
#else
    return 0;
#endif
}
void f4_wma_reset(f4_wma *w)
{
#ifdef HAVE
    avcodec_flush_buffers(w->c); w->flushed = 0;
#endif
}
void f4_wma_close(f4_wma *w)
{
    if (!w) return;
#ifdef HAVE
    avcodec_free_context(&w->c); av_packet_free(&w->p); av_frame_free(&w->f);
#endif
    free(w);
}
