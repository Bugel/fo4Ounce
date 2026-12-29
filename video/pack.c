// pack <raw picture pipe> <sound file or -> <w> <h> <frames> <rate> <div> <out.f4v>: H.264 with the sound between the frames, for src/f4_bink.c.
// The file: 64 bytes "F4V1", w, h, frames, rate, div, sound tracks (0 or 1), biggest frame, frames of sound (u64); then for every frame in decoding order: u32 bytes of picture, u32 bytes of
// sound, u32 flags (1: starts anew), u32 0, the picture (H.264 in Annex B), the sound (48 kHz, 16 bits, stereo; half a second ahead of the picture).
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define AHEAD 24000
static FILE *o, *snd; static uint64_t given, packets; static uint32_t biggest; static int rate, dv, frames;
static void put(AVCodecContext *c, AVPacket *p)
{
    while (!avcodec_receive_packet(c, p))
    {
        static uint8_t pcm[48000 * 8]; uint64_t want = packets + 1 == frames ? ~0ull : (packets + 1) * 48000 * dv / rate + AHEAD; uint32_t n = 0;
        if (snd) { uint64_t k = want == ~0ull ? sizeof pcm / 4 : want - given; if (k > sizeof pcm / 4) k = sizeof pcm / 4; n = fread(pcm, 4, k, snd); given += n; n *= 4; }
        uint32_t h[4] = {p->size, n, !!(p->flags & AV_PKT_FLAG_KEY), 0}; fwrite(h, 4, 4, o); fwrite(p->data, 1, p->size, o); fwrite(pcm, 1, n, o); if (p->size > biggest) biggest = p->size; packets++; av_packet_unref(p);
    }
}
int main(int n, char **v)
{
    if (n < 9) return 1; FILE *f = fopen(v[1], "rb"); snd = strcmp(v[2], "-") ? fopen(v[2], "rb") : NULL; int w = atoi(v[3]), h = atoi(v[4]); frames = atoi(v[5]); rate = atoi(v[6]); dv = atoi(v[7]); o = fopen(v[8], "wb"); if (!f || !o) return 1;
    AVCodecContext *c = avcodec_alloc_context3(avcodec_find_encoder_by_name("libx264")); c->width = w; c->height = h; c->pix_fmt = AV_PIX_FMT_YUV420P; c->color_range = AVCOL_RANGE_JPEG; c->time_base = (AVRational){dv, rate}; c->framerate = (AVRational){rate, dv};
    c->gop_size = 96; c->max_b_frames = 2; c->refs = 3; c->slices = 4; c->thread_count = getenv("THREADS") ? atoi(getenv("THREADS")) : 4; c->rc_max_rate = 32000000; c->rc_buffer_size = 32000000;
    av_opt_set(c->priv_data, "preset", getenv("PRESET") ? getenv("PRESET") : "slow", 0); av_opt_set(c->priv_data, "tune", "fastdecode", 0); av_opt_set(c->priv_data, "crf", getenv("CRF") ? getenv("CRF") : "17", 0); av_opt_set(c->priv_data, "forced-idr", "1", 0);
    if (avcodec_open2(c, NULL, NULL)) return 1; AVPacket *p = av_packet_alloc(); AVFrame *a = av_frame_alloc(); a->width = w; a->height = h; a->format = c->pix_fmt; av_frame_get_buffer(a, 64); static uint8_t zero[64]; fwrite(zero, 1, 64, o); int i = 0;
    for (; i < frames; i++)
    {
        av_frame_make_writable(a); int ok = 1; for (int k = 0; k < 3; k++) for (int y = 0; y < (k ? h / 2 : h); y++) ok &= fread(a->data[k] + y * a->linesize[k], 1, k ? w / 2 : w, f) == (k ? w / 2 : w);
        if (!ok) { fprintf(stderr, "only %d pictures\n", i); return 1; } a->pts = i; if (avcodec_send_frame(c, a)) return 1; put(c, p);
    }
    avcodec_send_frame(c, NULL); put(c, p); uint64_t bytes = ftell(o); uint32_t head[16] = {0x31563446, w, h, frames, rate, dv, given ? 1 : 0, biggest}; memcpy(head + 8, &given, 8); fseek(o, 0, SEEK_SET); fwrite(head, 4, 16, o); if (packets != frames || (snd && fgetc(snd) != EOF)) { fprintf(stderr, "packets %lu of %d\n", packets, frames); return 1; }
    if (fclose(o)) return 1; printf("%s: %d pictures, sound %.2f s, %.1f MB, %.1f Mbit/s, biggest %u KB\n", v[8], frames, given / 48000., bytes / 1e6, bytes * 8. * rate / dv / frames / 1e6, biggest >> 10); return 0;
}
