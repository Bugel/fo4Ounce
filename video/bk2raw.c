// bk2raw.exe <file.bk2> <sound file or -> <track id> [frames]: a Bink 2 video, decoded by the game's own bink2w64.dll (from the current folder), to stdout: Y, Cb, Cr (4:2:0, full range,
// BT.601) of every frame, 1920x1080 as shown; the sound track with this id as 16-bit stereo to the file. First "w h frames rate div" as text on stderr.
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <io.h>
#include <fcntl.h>
typedef struct { uint32_t w, h, frames, num, last, rate, div; } BK;
typedef struct { int32_t alloc; void *buf; uint32_t pitch; } PL; typedef struct { int32_t total; uint32_t yw, yh, cw, ch, num; PL p[2][4]; } FB;   // plane 1 is cR, plane 2 cB
#define F(r, n, a) typedef r (WINAPI *t_##n) a; static t_##n n;
F(BK *, BinkOpen, (const char *, uint32_t)) F(int, BinkDoFrame, (BK *)) F(void, BinkNextFrame, (BK *)) F(void, BinkGetFrameBuffersInfo, (BK *, FB *)) F(void, BinkRegisterFrameBuffers, (BK *, FB *)) F(const char *, BinkGetError, (void))
F(uint32_t, BinkGetTrackID, (BK *, uint32_t)) F(uint32_t *, BinkOpenTrack, (BK *, uint32_t)) F(uint32_t, BinkGetTrackData, (uint32_t *, void *))
static void put(const void *d, size_t n) { if (fwrite(d, 1, n, stdout) != n) exit(3); }
int main(int c, char **v)
{
    HMODULE m = LoadLibraryA("bink2w64.dll"); if (!m) return 1; _setmode(1, _O_BINARY); setvbuf(stdout, NULL, _IOFBF, 1 << 20);
#define G(n) if (!(n = (t_##n)GetProcAddress(m, #n))) return 1;
    G(BinkOpen) G(BinkDoFrame) G(BinkNextFrame) G(BinkGetFrameBuffersInfo) G(BinkRegisterFrameBuffers) G(BinkGetError) G(BinkGetTrackID) G(BinkOpenTrack) G(BinkGetTrackData)
    BK *b = BinkOpen(v[1], 0x400); if (!b) { fprintf(stderr, "%s\n", BinkGetError()); return 1; } static FB f; BinkGetFrameBuffersInfo(b, &f);
    for (int i = 0; i < f.total; i++) for (int k = 0; k < 4; k++) if (f.p[i][k].alloc) { int l = k == 0 || k == 3; uint32_t w = l ? f.yw : f.cw, h = l ? f.yh : f.ch; f.p[i][k].buf = _aligned_malloc(w * h + 256, 128); memset(f.p[i][k].buf, 0, w * h); f.p[i][k].pitch = w; }
    BinkRegisterFrameBuffers(b, &f); uint32_t *t = NULL; int id = atoi(v[3]); FILE *a = NULL; char *pcm = NULL; uint64_t bytes = 0;
    if (strcmp(v[2], "-")) for (uint32_t i = 0; i < 16; i++) { uint32_t *x = BinkOpenTrack(b, i); if (!x) break; if ((int)BinkGetTrackID(b, i) == id) { t = x; break; } }
    if (t) { if (t[0] != 48000 || t[1] != 16 || t[2] != 2) { fprintf(stderr, "sound %u Hz %u bits %u channels\n", t[0], t[1], t[2]); return 2; } pcm = malloc(t[3] + 65536); a = fopen(v[2], "wb"); if (!a) return 2; }
    uint32_t n = c > 4 ? atoi(v[4]) : b->frames; if (n > b->frames) n = b->frames; fprintf(stderr, "%u %u %u %u %u\n", b->w, b->h, n, b->rate, b->div); fflush(stderr);
    for (uint32_t i = 0; i < n; i++)
    {
        BinkDoFrame(b); if (f.num > 1) { fprintf(stderr, "buffer %u\n", f.num); return 2; } PL *p = f.p[f.num]; for (uint32_t y = 0; y < b->h; y++) put((char *)p[0].buf + y * p[0].pitch, b->w);
        for (int k = 2; k > 0; k--) for (uint32_t y = 0; y < b->h / 2; y++) put((char *)p[k].buf + y * p[k].pitch, b->w / 2);
        if (t) { uint32_t g = BinkGetTrackData(t, pcm); fwrite(pcm, 1, g, a); bytes += g; } if (i + 1 < n) BinkNextFrame(b);
    }
    fflush(stdout); if (a) fclose(a); fprintf(stderr, "sound %.3f s, picture %.3f s\n", bytes / 192000., n * (double)b->div / b->rate); ExitProcess(0);
}
