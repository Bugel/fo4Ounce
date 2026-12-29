// x3daudio1_7: where a sound is heard. The formulas are the documented ones (X3DAudioCalculate, X3DAUDIO_EMITTER): straight lines between the points of a
// curve; without curves volume falls as 1/distance, the direct filter from 1 to 0.75, the reverb from 1 to 0; Doppler from the speeds along the line
// between the two; a source is shared linearly between the two speakers on its sides, and among all when it is within InnerRadius or on the listener.
#include "f4_dev.h"
#include <math.h>
#include <string.h>
#pragma pack(push, 1)
typedef struct { float x, y, z; } vec; typedef struct { float d, v; } point; typedef struct { point *p; uint32_t n; } curve;
typedef struct { float inner, outer, inner_vol, outer_vol, inner_lpf, outer_lpf, inner_rev, outer_rev; } cone;
typedef struct { vec front, top, at, speed; cone *cone; } listener;
typedef struct { cone *cone; vec front, top, at, speed; float inner_radius, inner_angle; uint32_t channels; float channel_radius; float *azimuths; curve *volume, *lfe, *lpf_direct, *lpf_reverb, *reverb; float scale, doppler; } emitter;
typedef struct { float *matrix, *delays; uint32_t src, dst; float lpf_direct, lpf_reverb, reverb, doppler, angle, distance, emitter_speed, listener_speed; } settings;
typedef struct { uint32_t mask, speakers; float speed, spare[2]; } handle;   // the 20 bytes the game keeps for it
#pragma pack(pop)
#define PI 3.14159265358979f
static float dot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static vec sub(vec a, vec b) { return (vec){a.x - b.x, a.y - b.y, a.z - b.z}; }
static vec cross(vec a, vec b) { return (vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float at_curve(const curve *c, float d, float def)
{
    if (!c || !c->p || !c->n) return def; const point *p = c->p; if (d <= p[0].d) return p[0].v;
    for (uint32_t i = 1; i < c->n; i++) if (d < p[i].d) return p[i - 1].v + (p[i].v - p[i - 1].v) * (d - p[i - 1].d) / (p[i].d - p[i - 1].d);
    return p[c->n - 1].v;
}
static float in_cone(float angle, float inner, float outer, float a, float b) { inner *= 0.5f; outer *= 0.5f; if (angle <= inner) return a; if (angle >= outer) return b; return a + (b - a) * (angle - inner) / (outer - inner); }
static int speakers(uint32_t mask, float az[18], int lfe[18])   // angles to the right of straight ahead, in the order of the output channels
{
    static const float deg[18] = {-45, 45, 0, 0, -135, 135, -22.5f, 22.5f, 180, -90, 90, 0, -45, 0, 45, -135, 180, 135}; int n = 0;
    for (int i = 0; i < 18; i++) if (mask >> i & 1) { az[n] = deg[i] * PI / 180; lfe[n++] = i == 3; }
    if (mask == 3) az[0] = -PI / 2, az[1] = PI / 2;   // two speakers count as left and right ears
    return n;
}
static void share(float *g, int n, const float *az, const int *lfe, float a)   // a source at angle a: weights that add up to 1
{
    int lo = -1, hi = -1; float dl = 7, dh = 7;
    for (int i = 0; i < n; i++) { if (lfe[i]) continue; float d = a - az[i]; while (d < 0) d += 2 * PI; while (d >= 2 * PI) d -= 2 * PI; if (d < dl) dl = d, lo = i; float e = d == 0 ? 0 : 2 * PI - d; if (e < dh) dh = e, hi = i; }
    for (int i = 0; i < n; i++) g[i] = 0; if (lo < 0) return;
    if (lo == hi || dl + dh <= 0) g[lo] = 1; else g[lo] = dh / (dl + dh), g[hi] = dl / (dl + dh);
}
API int32_t w_X3DAudioInitialize(uint32_t mask, float speed, handle *h) { memset(h, 0, 20); h->mask = mask; h->speed = speed; h->speakers = __builtin_popcount(mask); return 0; }
API void w_X3DAudioCalculate(const handle *h, const listener *l, const emitter *e, uint32_t flags, settings *s)
{
    vec to = sub(e->at, l->at), right = cross(l->top, l->front); float dist = sqrtf(dot(to, to)), nd = dist / (e->scale > 0 ? e->scale : 1); s->distance = dist;
    float vol = 1, lpf = 1, rlpf = 1, rev = 1, angle = 0;
    if (dist > 0) { float c = -dot(to, e->front) / dist; angle = acosf(c < -1 ? -1 : c > 1 ? 1 : c); }
    if (flags & 0x40) s->angle = angle;
    if (e->cone && e->channels == 1) { const cone *c = e->cone; vol = in_cone(angle, c->inner, c->outer, c->inner_vol, c->outer_vol); lpf = rlpf = in_cone(angle, c->inner, c->outer, c->inner_lpf, c->outer_lpf); rev = in_cone(angle, c->inner, c->outer, c->inner_rev, c->outer_rev); }
    if (l->cone && dist > 0) { const cone *c = l->cone; float k = dot(to, l->front) / dist, b = acosf(k < -1 ? -1 : k > 1 ? 1 : k), m = in_cone(b, c->inner, c->outer, c->inner_lpf, c->outer_lpf); vol *= in_cone(b, c->inner, c->outer, c->inner_vol, c->outer_vol); lpf *= m; rlpf *= m; rev *= in_cone(b, c->inner, c->outer, c->inner_rev, c->outer_rev); }
    if (flags & 1 && s->matrix)
    {
        float az[18], g[18], v = vol * at_curve(e->volume, nd, nd > 1 ? 1 / nd : 1), low = vol * at_curve(e->lfe, nd, nd > 1 ? 1 / nd : 1); int lfe[18], n = speakers(h->mask, az, lfe), real = 0; for (int i = 0; i < n; i++) real += !lfe[i];
        vec er = cross(e->top, e->front);
        for (uint32_t c = 0; c < s->src; c++)
        {
            vec p = to; float a = c < e->channels && e->azimuths ? e->azimuths[c] : 0;
            if (e->channels > 1 && e->azimuths && a >= 2 * PI - 1e-4f) { for (uint32_t o = 0; o < s->dst; o++) s->matrix[s->src * o + c] = (int)o < n && lfe[o] ? low : 0; continue; }   // the channel for the subwoofer
            if (e->channels > 1 && e->azimuths && e->channel_radius > 0) { float k = cosf(a) * e->channel_radius, r = sinf(a) * e->channel_radius; p.x += e->front.x * k + er.x * r; p.y += e->front.y * k + er.y * r; p.z += e->front.z * k + er.z * r; }
            float x = dot(p, right), z = dot(p, l->front), flat = sqrtf(x * x + z * z), all = real ? 1.f / real : 0, near = e->inner_radius > 0 && dist < e->inner_radius ? dist / e->inner_radius : 1;
            if (flat <= 1e-6f * (1 + dist)) for (int i = 0; i < n; i++) g[i] = lfe[i] ? 0 : all; else share(g, n, az, lfe, atan2f(x, z));
            for (uint32_t o = 0; o < s->dst; o++) s->matrix[s->src * o + c] = (int)o < n ? v * (lfe[o] ? 0 : g[o] * near + all * (1 - near)) : 0;
        }
    }
    if (flags & 2 && s->delays) for (uint32_t i = 0; i < s->dst; i++) s->delays[i] = 0;
    if (flags & 4) s->lpf_direct = lpf * at_curve(e->lpf_direct, nd, nd < 1 ? 1 - 0.25f * nd : 0.75f);
    if (flags & 8) s->lpf_reverb = rlpf * at_curve(e->lpf_reverb, nd, 0.75f);
    if (flags & 16) s->reverb = rev * at_curve(e->reverb, nd, nd < 1 ? 1 - nd : 0);
    if (flags & 32)
    {
        float lv = dist > 0 ? dot(to, l->speed) / dist : 0, ev = dist > 0 ? dot(to, e->speed) / dist : 0; s->listener_speed = -lv; s->emitter_speed = -ev; s->doppler = 1;   // reported along the line from the emitter to the listener
        if (e->doppler > 0 && h->speed > 0) { float most = h->speed / e->doppler * 0.999f; lv = lv > most ? most : lv < -most ? -most : lv; ev = ev > most ? most : ev < -most ? -most : ev; s->doppler = (h->speed + e->doppler * lv) / (h->speed + e->doppler * ev); }
    }
}
