// xinput1_3 (by number: 2 XInputGetState, 3 XInputSetState, 4 XInputGetCapabilities), hid and setupapi (no such devices).
// How the game picks the controller: BSPCGamepadDeviceHandler (0x141b31cf0) asks XInputGetCapabilities for users 0 to 3 while bGamepadEnable:General is 1
// (the default; also the tick box in the game's settings) and takes the first that answers; from then on menus show controller buttons. It asks again
// every frame while there is none. XInputGetState saying "not connected" (1167) sends it back to keyboard and mouse. So the pad here never goes away
// (option pad_always=1): with the controllers off it rests. The game does its own dead zones; the Switch's sticks have XInput's range already.
// Options: buttons = letters (A is A, as the game's prompts say; default) or position (the lower button is A); rumble = 0..100; input_script = file.
//
// The script, for tests, one event a line; the time in seconds, or +seconds after the line before. Lines added while the game runs are played too:
//   2.0 pad A 0.2        hold A for 0.2 s (A B X Y LB RB BACK START LS RS UP DOWN LEFT RIGHT LT RT; several with +: LB+RB)
//   +1 stick L 0 1 1.5   left stick up for 1.5 s (x and y from -1 to 1)
//   +1 key E 0.1         a key: a letter, digit, or ENTER ESC TAB SPACE SHIFT CTRL ALT UP DOWN LEFT RIGHT BACKSPACE F1..F12, or 0x.. (its Windows number)
//   +1 mouse 10 -5       move the mouse;  +1 click L 0.1 (L R M);  +1 wheel 120
//   +1 connect 0         controller away (1: back);  +1 active 0  (the window loses the focus);  +5 quit
#include "f4_dev.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __SWITCH__
#include <switch.h>
#endif
typedef struct { uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; } pad;   // XINPUT_GAMEPAD
typedef struct { uint32_t packet; pad p; } pad_state; typedef struct { uint16_t low, high; } rumble; typedef struct { uint8_t type, sub; uint16_t flags; pad p; rumble r; } pad_caps;
static pthread_mutex_t g_l = PTHREAD_MUTEX_INITIALIZER; static pad g_last; static uint32_t g_packet; static volatile uint8_t g_key[256];

// The script
enum { E_PAD, E_STICK, E_KEY, E_MOUSE, E_CLICK, E_WHEEL, E_CONNECT, E_ACTIVE, E_QUIT };
typedef struct { double at, end; int what, a, state; uint32_t frame; float x, y; } event;
static event g_e[256]; static int g_n, g_opened, g_gone; static uint32_t g_frames;   // the game asks for the controller's state once a frame
 static FILE *g_f; static double g_prev; static char g_line[200]; static size_t g_len;
static const char *const names[] = {"UP", "DOWN", "LEFT", "RIGHT", "START", "BACK", "LS", "RS", "LB", "RB", "LT", "RT", "A", "B", "X", "Y"};   // the bit of each in XInput; LT and RT are two unused ones
static int pad_bits(char *s) { int b = 0; for (char *p, *t = strtok_r(s, "+", &p); t; t = strtok_r(NULL, "+", &p)) for (int i = 0; i < 16; i++) if (!strcmp(t, names[i])) b |= 1 << i; return b; }
static int key_of(const char *s)
{
    static const struct { const char *n; int k; } K[] = {{"ENTER", 13}, {"ESC", 27}, {"TAB", 9}, {"SPACE", 32}, {"SHIFT", 16}, {"CTRL", 17}, {"ALT", 18}, {"UP", 38}, {"DOWN", 40}, {"LEFT", 37}, {"RIGHT", 39}, {"BACKSPACE", 8}, {"TILDE", 0xc0}};
    if (s[0] == '0' && s[1] == 'x') return strtol(s, NULL, 16) & 255; if (s[0] && !s[1]) return s[0]; if (s[0] == 'F' && atoi(s + 1)) return 0x6f + atoi(s + 1);
    for (size_t i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(s, K[i].n)) return K[i].k; return 0;
}
static void line(char *l)
{
    double now = f4_seconds(), t; char w[16] = "", a[64] = ""; float x = 0, y = 0, d = -1; char *p = l; while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == '#') return; int rel = *p == '+', n = 0; if (sscanf(p + rel, "%lf %15s%n", &t, w, &n) < 2 || g_n == 256) { f4_log("input script: not understood: %s\n", l); return; }
    p += rel + n; event e = {0}; e.at = rel ? (g_prev > now - 0.5 ? g_prev : now) + t : t; g_prev = e.at; int ok = 1;
    if (!strcmp(w, "pad")) { e.what = E_PAD; d = 0.1f; ok = sscanf(p, "%63s %f", a, &d) >= 1 && (e.a = pad_bits(a)); }
    else if (!strcmp(w, "stick")) { e.what = E_STICK; d = 0.5f; ok = sscanf(p, "%63s %f %f %f", a, &x, &y, &d) >= 3; e.a = *a == 'R'; }
    else if (!strcmp(w, "key")) { e.what = E_KEY; d = 0.1f; ok = sscanf(p, "%63s %f", a, &d) >= 1 && (e.a = key_of(a)); }
    else if (!strcmp(w, "click")) { e.what = E_CLICK; d = 0.1f; ok = sscanf(p, "%63s %f", a, &d) >= 1; e.a = *a == 'R' ? 4 : *a == 'M' ? 16 : 1; }
    else if (!strcmp(w, "mouse")) { e.what = E_MOUSE; ok = sscanf(p, "%f %f", &x, &y) == 2; }
    else if (!strcmp(w, "wheel")) { e.what = E_WHEEL; ok = sscanf(p, "%f", &x) == 1; }
    else if (!strcmp(w, "connect") || !strcmp(w, "active")) { e.what = *w == 'c' ? E_CONNECT : E_ACTIVE; ok = sscanf(p, "%f", &x) == 1; }
    else if (!strcmp(w, "quit")) e.what = E_QUIT; else ok = 0;
    if (!ok) { f4_log("input script: not understood: %s\n", l); return; }
    e.x = x; e.y = y; e.end = d >= 0 ? e.at + d : e.at; g_e[g_n++] = e;
}
static int scripted(void)   // is there a script: opens it, and reads what was added
{
    if (!g_opened) { g_opened = 1; const char *n = f4_option("input_script", ""); if (*n && !(g_f = fopen(n, "r"))) f4_log("input script: %s cannot be opened\n", n); }
    if (!g_f) return 0; int c; clearerr(g_f);
    while ((c = fgetc(g_f)) != EOF) if (c == '\n') { g_line[g_len] = 0; g_len = 0; line(g_line); } else if (c != '\r' && g_len < sizeof g_line - 1) g_line[g_len++] = c;
    return 1;
}
int f4_key_state(int vk) { return vk >= 0 && vk < 256 && g_key[vk]; }
void f4_input_poll(void)
{
    static double next; double now = f4_seconds(); if (now < next && next - now < 1) return; event due[32]; int n = 0;
    pthread_mutex_lock(&g_l); next = now + 0.004; if (!scripted()) { next = now + 0.5; pthread_mutex_unlock(&g_l); return; }
    for (int i = 0; i < g_n; i++)
    {
        event *e = &g_e[i]; int gone = 0;
        if (!e->state && now >= e->at) { e->state = 1; e->frame = g_frames; if (e->what != E_PAD && e->what != E_STICK && n < 32) due[n++] = *e; gone = e->end <= e->at && e->what > E_KEY && e->what != E_CLICK; }
        else if (e->state == 1 && now >= e->end && (g_frames - e->frame >= 2 || now >= e->end + 5)) {   // however slow the game is, it sees every press
             e->state = 2; if ((e->what == E_KEY || e->what == E_CLICK) && n < 32) due[n++] = *e; gone = 1; }
        if (gone) { memmove(e, e + 1, (g_n - i - 1) * sizeof *e); g_n--; i--; }
    }
    for (int i = 0; i < n; i++) if (due[i].what == E_CONNECT) g_gone = !due[i].x;
    pthread_mutex_unlock(&g_l);
    for (int i = 0; i < n; i++)
    {
        event *e = &due[i]; int down = e->state == 1;
        switch (e->what)
        {
        case E_KEY: g_key[e->a] = down; f4_raw_key(e->a, down); break;
        case E_CLICK: g_key[e->a == 1 ? 1 : e->a == 4 ? 2 : 4] = down; f4_raw_mouse(0, 0, down ? e->a : e->a * 2, 0); break;
        case E_MOUSE: f4_raw_mouse((int)e->x, (int)e->y, 0, 0); break;
        case E_WHEEL: f4_raw_mouse(0, 0, 0, (int)e->x); break;
        case E_ACTIVE: f4_window_active(e->x != 0); break;
        case E_QUIT: f4_log("input script: quit\n"); f4_window_close(); break;
        }
    }
}
static int16_t axis(float v) { v *= 32767; return (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v); }

#ifdef __SWITCH__
static PadState g_pad; static int g_ready, g_position; static HidVibrationDeviceHandle g_v[3][2]; static int g_has[3]; static rumble g_sent; static uint64_t g_sent_at;
static const HidNpadStyleTag styles[3] = {HidNpadStyleTag_NpadFullKey, HidNpadStyleTag_NpadHandheld, HidNpadStyleTag_NpadJoyDual};
static void ready(void)
{
    if (g_ready) return; g_ready = 1; padConfigureInput(1, HidNpadStyleSet_NpadStandard); padInitializeDefault(&g_pad); g_position = !strcmp(f4_option("buttons", "letters"), "position");
    for (int i = 0; i < 3; i++) g_has[i] = R_SUCCEEDED(hidInitializeVibrationDevices(g_v[i], 2, i == 1 ? HidNpadIdType_Handheld : HidNpadIdType_No1, styles[i]));
}
static int read_pad(pad *p)
{
    ready(); padUpdate(&g_pad); memset(p, 0, sizeof *p); if (!padIsConnected(&g_pad)) return 0; uint64_t k = padGetButtons(&g_pad);
    static const uint64_t from[14] = {HidNpadButton_Up, HidNpadButton_Down, HidNpadButton_Left, HidNpadButton_Right, HidNpadButton_Plus, HidNpadButton_Minus, HidNpadButton_StickL, HidNpadButton_StickR, HidNpadButton_L, HidNpadButton_R};
    for (int i = 0; i < 10; i++) if (k & from[i]) p->buttons |= 1 << i;
    static const uint64_t face[2][4] = {{HidNpadButton_A, HidNpadButton_B, HidNpadButton_X, HidNpadButton_Y}, {HidNpadButton_B, HidNpadButton_A, HidNpadButton_Y, HidNpadButton_X}};
    for (int i = 0; i < 4; i++) if (k & face[g_position][i]) p->buttons |= 0x1000 << i;
    p->lt = k & HidNpadButton_ZL ? 255 : 0; p->rt = k & HidNpadButton_ZR ? 255 : 0;
    HidAnalogStickState l = padGetStickPos(&g_pad, 0), r = padGetStickPos(&g_pad, 1); p->lx = axis(l.x / 32767.f); p->ly = axis(l.y / 32767.f); p->rx = axis(r.x / 32767.f); p->ry = axis(r.y / 32767.f); return 1;
}
static void shake(rumble r)
{
    ready(); uint64_t now = armTicksToNs(armGetSystemTick()); if (!memcmp(&r, &g_sent, sizeof r) && now - g_sent_at < 1000000000ull) return; g_sent = r; g_sent_at = now;
    float k = f4_option_int("rumble", 100) / 100.f; uint32_t have = padGetStyleSet(&g_pad); int hand = padIsHandheld(&g_pad);
    for (int i = 0; i < 3; i++)
    {
        if (!g_has[i] || (i == 1 ? !hand : hand || !(have & styles[i]))) continue; HidVibrationValue v[2];
        for (int s = 0; s < 2; s++) v[s] = (HidVibrationValue){k * r.low / 65535.f, 160, k * r.high / 65535.f, 320};   // the big motor is the low one; a controller has both in each half
        hidSendVibrationValues(g_v[i], v, 2);
    }
}
#else
static int read_pad(pad *p) { memset(p, 0, sizeof *p); return 1; }
static void shake(rumble r) { static rumble was; if (memcmp(&r, &was, sizeof r)) { was = r; if (f4_option_int("log_rumble", 0)) f4_log("rumble: %u %u\n", r.low, r.high); } }
#endif
static int away(uint32_t user)   // error 1167: no such controller
{
    if (user) return 1;
#ifdef __SWITCH__
    if (!f4_option_int("pad_always", 1)) { pthread_mutex_lock(&g_l); pad p; int on = read_pad(&p); pthread_mutex_unlock(&g_l); if (!on) return 1; }
#else
    if (!g_opened) { pthread_mutex_lock(&g_l); scripted(); pthread_mutex_unlock(&g_l); }
    if (!g_f && !f4_option_int("pad", 1)) return 1;
#endif
    return g_gone;
}
API uint32_t w_xinput1_3_2(uint32_t user, pad_state *s)
{
    if (!s) return 87; f4_input_poll(); g_frames++; if (away(user)) return 1167; pad p; pthread_mutex_lock(&g_l); read_pad(&p);
    for (int i = 0; i < g_n; i++) if (g_e[i].state == 1)
    {
        event *e = &g_e[i];
        if (e->what == E_PAD) { p.buttons |= e->a & 0xf3ff; if (e->a & 0x400) p.lt = 255; if (e->a & 0x800) p.rt = 255; }
        if (e->what == E_STICK) { if (e->a) p.rx = axis(e->x), p.ry = axis(e->y); else p.lx = axis(e->x), p.ly = axis(e->y); }
    }
    if (memcmp(&p, &g_last, sizeof p)) { g_last = p; g_packet++; } s->packet = g_packet; s->p = p; pthread_mutex_unlock(&g_l); return 0;
}
API uint32_t w_xinput1_3_3(uint32_t user, const rumble *r) { if (!r) return 87; if (away(user)) return 1167; pthread_mutex_lock(&g_l); shake(*r); pthread_mutex_unlock(&g_l); return 0; }
API uint32_t w_xinput1_3_4(uint32_t user, uint32_t flags, pad_caps *c)
{
    if (!c || flags > 1) return 87; if (away(user)) return 1167;
    memset(c, 0, sizeof *c); c->type = c->sub = 1; c->p = (pad){0xf3ff, 255, 255, 0x7fff, 0x7fff, 0x7fff, 0x7fff}; c->r = (rumble){0xffff, 0xffff}; return 0;
}

// The game's second way to a controller, Sony's libpad for the DualShock 4: its thread looks for USB devices twice a second and finds none.
API void w_HidD_GetHidGuid(f4_guid *g) { *g = (f4_guid){0x4d1e55b2, 0xf16f, 0x11cf, {0x88, 0xcb, 0, 0x11, 0x11, 0, 0, 0x30}}; }
API void *w_SetupDiGetClassDevsW(const void *g, const uint16_t *e, void *w, uint32_t f) { f4_set_error(259); return NULL; }   // libpad asks for 0, not for -1
API int w_SetupDiEnumDeviceInterfaces(void *s, void *d, const void *g, uint32_t i, void *o) { f4_set_error(259); return 0; }
API int w_SetupDiGetDeviceInterfaceDetailW(void *s, void *i, void *d, uint32_t n, uint32_t *need, void *o) { f4_set_error(259); return 0; }
API int w_SetupDiDestroyDeviceInfoList(void *s) { return 1; }
API uint8_t w_HidD_GetAttributes(void *h, void *a) { f4_set_error(1167); return 0; }
API uint8_t w_HidD_GetPreparsedData(void *h, void **d) { f4_set_error(1167); return 0; }
API uint8_t w_HidD_FreePreparsedData(void *d) { return 1; }
API uint8_t w_HidD_GetFeature(void *h, void *b, uint32_t n) { f4_set_error(1167); return 0; }
API uint8_t w_HidD_SetFeature(void *h, void *b, uint32_t n) { f4_set_error(1167); return 0; }
API uint8_t w_HidD_GetManufacturerString(void *h, void *b, uint32_t n) { f4_set_error(1167); return 0; }
API uint8_t w_HidD_GetProductString(void *h, void *b, uint32_t n) { f4_set_error(1167); return 0; }
API uint8_t w_HidD_GetSerialNumberString(void *h, void *b, uint32_t n) { f4_set_error(1167); return 0; }
#define HIDP_BAD HR(0xc0110001)   // HIDP_STATUS_INVALID_PREPARSED_DATA
API int32_t w_HidP_GetCaps(void *d, void *c) { return HIDP_BAD; }
API int32_t w_HidP_GetValueCaps(int t, void *c, uint16_t *n, void *d) { return HIDP_BAD; }
API int32_t w_HidP_GetButtonCaps(int t, void *c, uint16_t *n, void *d) { return HIDP_BAD; }
