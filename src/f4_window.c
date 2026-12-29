// user32 and gdi32: one screen, on which the game's window lies; the messages the game waits for; keys and mouse from f4_input.c.
// The game (WinProc 0x140d40190, Main::Run_WindowsMessageLoop 0x140d38b40) needs WM_CREATE, WM_ACTIVATE (its main loop stands still while its window is
// not GetActiveWindow's), WM_WINDOWPOSCHANGED (sets the renderer's window size), WM_DESTROY (ends it), WM_INPUT, WM_MOUSEMOVE and WM_CHAR.
#include "f4_dev.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __SWITCH__
#include <switch.h>
#endif
typedef int64_t (*wndproc)(void *w, uint32_t msg, uint64_t wp, int64_t lp);
typedef struct { int32_t left, top, right, bottom; } rect; typedef struct { int32_t x, y; } point;
typedef struct { void *hwnd; uint32_t message; uint64_t wparam; int64_t lparam; uint32_t time; point pt; uint32_t spare; } msg;   // 48 bytes on 64-bit Windows
typedef struct { uint32_t style; wndproc proc; int32_t cls_extra, wnd_extra; void *instance, *icon, *cursor, *background; const char *menu, *name; } wndclass;
typedef struct { void *hwnd, *after; int32_t x, y, cx, cy; uint32_t flags; } windowpos;
typedef struct { int32_t what; } dc;
enum { WM_CREATE = 1, WM_DESTROY, WM_MOVE, WM_SIZE = 5, WM_ACTIVATE, WM_SETFOCUS, WM_KILLFOCUS, WM_CLOSE = 0x10, WM_QUIT = 0x12, WM_ERASEBKGND = 0x14, WM_SHOWWINDOW = 0x18, WM_ACTIVATEAPP = 0x1c, WM_WINDOWPOSCHANGED = 0x47,
       WM_NCCREATE = 0x81, WM_NCDESTROY, WM_NCACTIVATE = 0x86, WM_INPUT = 0xff, WM_KEYDOWN, WM_KEYUP, WM_CHAR, WM_SYSKEYDOWN = 0x104, WM_SYSKEYUP, WM_MOUSEMOVE = 0x200, F4_ACTIVE = 0xbf00, F4_CLOSE };
#define WINDOW 0x574e4457u
typedef struct { uint32_t magic, style, ex; int used, shown; pthread_t owner; wndproc proc; char title[128], cls[64]; int32_t x, y, w, h; int64_t user; } window;
static window g_w[8]; static struct { char name[64]; wndproc proc; } g_c[8]; static pthread_mutex_t g_l = PTHREAD_MUTEX_INITIALIZER;
#define QUEUE 512
static msg g_q[QUEUE]; static uint32_t g_from, g_to; static window *g_active, *g_main; static point g_at; static rect g_clip; static int g_clipped, g_cursor, g_away;
typedef struct { uint32_t type, size; void *device; uint64_t wp; uint8_t data[24]; } raw; static raw g_raw[QUEUE]; static uint32_t g_raws;
static __thread msg t_last;
#define LOCK pthread_mutex_lock(&g_l)
#define UNLOCK pthread_mutex_unlock(&g_l)

void f4_window_size(int *w, int *h) { *w = f4_option_int("width", 1920); *h = f4_option_int("height", 1080); }
void *f4_window_main(void) { return g_main; }
static window *win(void *h) { window *w = h; if (w >= g_w && w < g_w + 8 && w->used && w->magic == WINDOW) return w; f4_set_error(1400); return NULL; }
static uint32_t ms(void) { return (uint32_t)(f4_seconds() * 1000); }
static int64_t send(window *w, uint32_t m, uint64_t wp, int64_t lp) { return w->proc ? w->proc(w, m, wp, lp) : 0; }
static int post(window *w, uint32_t m, uint64_t wp, int64_t lp)
{
    LOCK; int ok = w && g_to - g_from < QUEUE; if (ok) g_q[g_to++ % QUEUE] = (msg){w, m, wp, lp, ms(), g_at, 0}; UNLOCK; return ok;
}
void f4_window_post(uint32_t m, uint64_t wp, int64_t lp) { post(g_main, m, wp, lp); }
void f4_window_active(int on) { g_away = !on; post(g_main, F4_ACTIVE, on != 0, 0); }
void f4_window_close(void) { post(g_main, F4_CLOSE, 0, 0); }

static void activate(window *w, int on)
{
    if (on && g_active == w) return;
    if (!on && g_active != w) return;
    if (on) { g_active = w; send(w, WM_ACTIVATEAPP, 1, 0); send(w, WM_NCACTIVATE, 1, 0); send(w, WM_ACTIVATE, 1, 0); send(w, WM_SETFOCUS, 0, 0); }
    else { send(w, WM_NCACTIVATE, 0, 0); g_active = NULL; send(w, WM_ACTIVATE, 0, 0); send(w, WM_ACTIVATEAPP, 0, 0); send(w, WM_KILLFOCUS, 0, 0); }
}
static void placed(window *w) { windowpos p = {w, NULL, w->x, w->y, w->w, w->h, 0}; send(w, WM_WINDOWPOSCHANGED, 0, (int64_t)(intptr_t)&p); send(w, WM_SIZE, 0, (int64_t)((uint32_t)w->h << 16 | (w->w & 0xffff))); send(w, WM_MOVE, 0, (int64_t)((uint32_t)w->y << 16 | (w->x & 0xffff))); }
#ifdef __SWITCH__
static AppletHookCookie g_hook;   // called from appletMainLoop, which the app's main thread runs
static void hook(AppletHookType t, void *p)
{
    if (t == AppletHookType_OnFocusState) f4_window_active(appletGetFocusState() == AppletFocusState_InFocus);
    if (t == AppletHookType_OnExitRequest) f4_window_close();
}
#endif

API uint16_t w_RegisterClassA(const wndclass *c)
{
    if (!c || !c->name || (uintptr_t)c->name < 65536) { f4_set_error(87); return 0; }
    LOCK; int k = -1; for (int i = 0; i < 8; i++) { if (g_c[i].proc && !strcmp(g_c[i].name, c->name)) { UNLOCK; f4_set_error(1410); return 0; } if (!g_c[i].proc && k < 0) k = i; }
    if (k >= 0) { snprintf(g_c[k].name, 64, "%s", c->name); g_c[k].proc = c->proc; } UNLOCK; return k < 0 ? 0 : 0xc000 + k;
}
API int w_UnregisterClassA(const char *n, void *inst)
{
    LOCK; int ok = 0; for (int i = 0; i < 8; i++) if (g_c[i].proc && ((uintptr_t)n < 65536 ? (uintptr_t)n == 0xc000u + i : !strcmp(g_c[i].name, n))) { g_c[i].proc = NULL; ok = 1; } UNLOCK; if (!ok) f4_set_error(1411); return ok;
}
API void *w_CreateWindowExA(uint32_t ex, const char *cls, const char *title, uint32_t style, int x, int y, int cx, int cy, void *parent, void *menu, void *inst, void *param)
{
    LOCK; int c = -1; window *w = NULL;
    for (int i = 0; i < 8; i++) if (g_c[i].proc && ((uintptr_t)cls < 65536 ? (uintptr_t)cls == 0xc000u + i : !strcmp(g_c[i].name, cls))) c = i;
    for (int i = 0; i < 8 && c >= 0 && !w; i++) if (!g_w[i].used) { w = &g_w[i]; memset(w, 0, sizeof *w); w->used = 1; }
    if (!w) { UNLOCK; f4_log("window: no class or too many windows\n"); f4_set_error(c < 0 ? 1407 : 1158); return NULL; }
    int sw, sh; f4_window_size(&sw, &sh); if (cx == INT32_MIN || cx <= 0) cx = sw; if (cy == INT32_MIN || cy <= 0) cy = sh; if (x == INT32_MIN) x = 0; if (y == INT32_MIN) y = 0;
    w->magic = WINDOW; w->style = style; w->ex = ex; w->owner = pthread_self(); w->proc = g_c[c].proc; w->x = x; w->y = y; w->w = cx; w->h = cy;
    snprintf(w->title, sizeof w->title, "%s", title ? title : ""); snprintf(w->cls, sizeof w->cls, "%s", g_c[c].name); int first = !g_main; if (first) { g_main = w; g_at = (point){sw / 2, sh / 2}; } UNLOCK;
    f4_log("window: \"%s\", %d x %d at %d,%d (screen %d x %d)\n", w->title, cx, cy, x, y, sw, sh);
    struct { void *param, *instance, *menu, *parent; int32_t cy, cx, y, x, style; const char *name, *cls; uint32_t ex; } cs = {param, inst, menu, parent, cy, cx, y, x, (int32_t)style, w->title, w->cls, ex};
    if (!send(w, WM_NCCREATE, 0, (int64_t)(intptr_t)&cs) || send(w, WM_CREATE, 0, (int64_t)(intptr_t)&cs) == -1) { if (g_main == w) g_main = NULL; w->used = 0; return NULL; }
#ifdef __SWITCH__
    if (first) appletHook(&g_hook, hook, NULL);
#endif
    if (style & 0x10000000) { w->shown = 1; activate(w, 1); }
    return w;
}
API int w_DestroyWindow(void *h)
{
    window *w = win(h); if (!w) return 0; if (g_active == w) activate(w, 0);
    send(w, WM_DESTROY, 0, 0); send(w, WM_NCDESTROY, 0, 0); LOCK; if (g_main == w) g_main = NULL; w->used = 0; w->magic = 0;
    uint32_t to = g_from; for (uint32_t i = g_from; i != g_to; i++) if (g_q[i % QUEUE].hwnd != w) g_q[to++ % QUEUE] = g_q[i % QUEUE]; g_to = to; UNLOCK; return 1;
}
API int64_t w_DefWindowProcA(void *h, uint32_t m, uint64_t wp, int64_t lp)
{
    switch (m) { case WM_NCCREATE: case WM_ERASEBKGND: case WM_NCACTIVATE: return 1; case WM_CLOSE: w_DestroyWindow(h); return 0; } return 0;
}
API int w_ShowWindow(void *h, int how)
{
    window *w = win(h); if (!w) return 0; int was = w->shown, now = how != 0;
    if (was != now) { w->shown = now; send(w, WM_SHOWWINDOW, now, 0); if (now) { if (!g_away) activate(w, 1); placed(w); } else activate(w, 0); }
    return was;
}
API int w_SetWindowPos(void *h, void *after, int x, int y, int cx, int cy, uint32_t flags)
{
    window *w = win(h); if (!w) return 0; int32_t was[4] = {w->x, w->y, w->w, w->h};
    if (!(flags & 2)) w->x = x, w->y = y; if (!(flags & 1)) w->w = cx, w->h = cy;
    if (flags & 0x40 && !w->shown) return w_ShowWindow(h, 5), 1;
    if (was[0] != w->x || was[1] != w->y || was[2] != w->w || was[3] != w->h) placed(w);
    return 1;
}
API int w_SetWindowTextA(void *h, const char *t) { window *w = win(h); if (!w) return 0; if (strncmp(w->title, t ? t : "", 127)) { snprintf(w->title, sizeof w->title, "%s", t ? t : ""); f4_log("window title: %s\n", w->title); } return 1; }
API void *w_FindWindowA(const char *cls, const char *name)   // the game looks for another copy of itself with it
{
    for (int i = 0; i < 8; i++) if (g_w[i].used && (!cls || !strcmp(cls, g_w[i].cls)) && (!name || !strcmp(name, g_w[i].title))) return &g_w[i];
    f4_set_error(2); return NULL;
}
API int w_SetForegroundWindow(void *h) { window *w = win(h); if (!w) return 0; if (!g_away) activate(w, 1); return 1; }
API void *w_SetFocus(void *h) { void *was = g_active; if (h && win(h) && !g_away) activate(h, 1); return was; }
API void *w_GetForegroundWindow(void) { return g_active; }
API void *w_GetActiveWindow(void) { return g_active && pthread_equal(g_active->owner, pthread_self()) ? g_active : NULL; }
API int w_IsIconic(void *h) { return 0; }
API int w_SetRect(rect *r, int a, int b, int c, int d) { if (!r) return 0; *r = (rect){a, b, c, d}; return 1; }
API int w_AdjustWindowRect(rect *r, uint32_t style, int menu) { return r != NULL; }   // no frame here
API int w_GetWindowRect(void *h, rect *r) { window *w = win(h); if (!w || !r) return 0; *r = (rect){w->x, w->y, w->x + w->w, w->y + w->h}; return 1; }
API int w_GetClientRect(void *h, rect *r) { window *w = win(h); if (!w || !r) return 0; *r = (rect){0, 0, w->w, w->h}; return 1; }
API int w_ClientToScreen(void *h, point *p) { window *w = win(h); if (!w || !p) return 0; p->x += w->x; p->y += w->y; return 1; }
API int w_GetSystemMetrics(int i)
{
    int w, h; f4_window_size(&w, &h);
    switch (i) { case 0: case 16: case 61: case 78: return w; case 1: case 17: case 62: case 79: return h; case 13: case 14: return 32; case 19: case 75: case 80: case 81: return 1; case 43: return 5; } return 0;
}
static dc g_dc = {1};
API void *w_GetDC(void *h) { return &g_dc; }
API void *w_GetStockObject(int i) { static int32_t o[20]; return i >= 0 && i < 20 ? &o[i] : NULL; }
API int w_GetDeviceCaps(void *d, int i)
{
    int w, h; f4_window_size(&w, &h);
    switch (i) { case 2: return 1; case 4: return w * 254 / 960; case 6: return h * 254 / 960; case 8: case 118: return w; case 10: case 117: return h; case 12: return 32; case 14: return 1; case 88: case 90: return 96; case 116: return f4_option_int("refresh", 60); } return 0;
}

// Messages
API int w_PeekMessageA(msg *m, void *h, uint32_t lo, uint32_t hi, uint32_t remove)
{
    f4_input_poll(); int got = 0; LOCK;
    if (g_main && pthread_equal(g_main->owner, pthread_self())) for (uint32_t i = g_from; i != g_to; i++)
    {
        msg *q = &g_q[i % QUEUE]; if ((h && q->hwnd != h) || ((lo || hi) && (q->message < lo || q->message > hi) && q->message < F4_ACTIVE)) continue;
        *m = *q; got = 1; if (remove & 1 || q->message >= F4_ACTIVE) { for (uint32_t k = i; k != g_from; k--) g_q[k % QUEUE] = g_q[(k - 1) % QUEUE]; g_from++; } break;
    }
    UNLOCK; if (!got) return 0;
    if (m->message == F4_ACTIVE || m->message == F4_CLOSE)   // ours: done here, the game sees their results
    {
        window *w = win(m->hwnd); if (w && m->message == F4_ACTIVE) activate(w, (int)m->wparam); else if (w) send(w, WM_CLOSE, 0, 0);
        return w_PeekMessageA(m, h, lo, hi, remove);
    }
    return 1;
}
API int64_t w_DispatchMessageA(const msg *m) { window *w = m && m->hwnd ? win(m->hwnd) : NULL; return w ? send(w, m->message, m->wparam, m->lparam) : 0; }
// raw input: one keyboard and one mouse, whose events f4_input.c makes
static int raw_put(uint32_t type, const void *data, uint32_t n)
{
    if (!g_main) return 0; LOCK; uint32_t k = g_raws++; raw *r = &g_raw[k % QUEUE]; r->type = type; r->size = 24 + n; r->device = (void *)(uintptr_t)(0x10001 + type); r->wp = 0; memset(r->data, 0, 24); memcpy(r->data, data, n); UNLOCK;
    return post(g_main, WM_INPUT, 0, 0x52000000 | (k % QUEUE));
}
API int w_RegisterRawInputDevices(const void *d, uint32_t n, uint32_t size) { return size == 16; }
API uint32_t w_GetRawInputData(void *h, uint32_t cmd, void *to, uint32_t *size, uint32_t head)
{
    uint64_t k = (uint64_t)(uintptr_t)h; if (k >> 24 != 0x52 || (k & 0xffffff) >= QUEUE || !size || head != 24) { f4_set_error(6); return (uint32_t)-1; }
    raw *r = &g_raw[k & 0xffffff]; uint32_t n = cmd == 0x10000005 ? 24 : r->size; if (!to) { *size = n; return 0; }
    if (*size < n) { *size = n; f4_set_error(122); return (uint32_t)-1; } memcpy(to, r, n); return n;
}
int f4_raw_key(int vk, int down)
{
    static const uint8_t scan[256] = {[8] = 0xe, [9] = 0xf, [0xd] = 0x1c, [0x10] = 0x2a, [0x11] = 0x1d, [0x12] = 0x38, [0x14] = 0x3a, [0x1b] = 1, [0x20] = 0x39, [0x21] = 0x49, [0x22] = 0x51, [0x23] = 0x4f, [0x24] = 0x47, [0x25] = 0x4b, [0x26] = 0x48, [0x27] = 0x4d, [0x28] = 0x50, [0x2d] = 0x52, [0x2e] = 0x53,
        ['0'] = 11, ['1'] = 2, 3, 4, 5, 6, 7, 8, 9, 10, ['A'] = 0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c, [0x70] = 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58,
        [0xba] = 0x27, 0xd, 0x33, 0xc, 0x34, 0x35, 0x29, [0xdb] = 0x1a, 0x2b, 0x1b, 0x28};
    vk &= 255; struct { uint16_t make, flags, reserved, key; uint32_t message, extra; } d = {scan[vk], (uint16_t)((down ? 0 : 1) | ((vk >= 0x21 && vk <= 0x28) || vk == 0x2d || vk == 0x2e ? 2 : 0)), 0, (uint16_t)vk, down ? WM_KEYDOWN : WM_KEYUP, 0};
    return raw_put(1, &d, 16) && post(g_main, d.message, vk, 1 | (int64_t)d.make << 16 | (down ? 0 : 0xc0000000));
}
int f4_raw_mouse(int dx, int dy, uint32_t buttons, int wheel)
{
    struct { uint16_t flags, pad, button, data; uint32_t raw; int32_t x, y; uint32_t extra; } d = {0, 0, (uint16_t)(buttons | (wheel ? 0x400 : 0)), (uint16_t)wheel, 0, dx, dy, 0};
    if (!raw_put(0, &d, 24)) return 0; if (!dx && !dy) return 1; int w, h; f4_window_size(&w, &h); LOCK; rect c = g_clipped ? g_clip : (rect){0, 0, w, h};
    g_at.x += dx; g_at.y += dy; if (g_at.x >= c.right) g_at.x = c.right - 1; if (g_at.y >= c.bottom) g_at.y = c.bottom - 1; if (g_at.x < c.left) g_at.x = c.left; if (g_at.y < c.top) g_at.y = c.top;
    int64_t at = (int64_t)(uint32_t)((g_at.y - g_main->y) << 16 | ((g_at.x - g_main->x) & 0xffff)); UNLOCK; return post(g_main, WM_MOUSEMOVE, 0, at);
}
API int w_TranslateMessage(const msg *m)
{
    if (!m || m->message != WM_KEYDOWN) return 0; int k = (int)m->wparam, sh = f4_key_state(0x10) != 0, c = 0;
    if (f4_key_state(0x11) || f4_key_state(0x12)) return 1;
    if (k >= 'A' && k <= 'Z') c = sh ? k : k + 32; else if (k >= '0' && k <= '9') c = sh ? ")!@#$%^&*("[k - '0'] : k; else if (k == 8 || k == 9 || k == 13 || k == 27 || k == 32) c = k;
    else if (k >= 0xba && k <= 0xc0) c = (sh ? ":+<_>?~" : ";=,-./`")[k - 0xba]; else if (k >= 0xdb && k <= 0xde) c = (sh ? "{|}\"" : "[\\]'")[k - 0xdb];
    if (c) post(m->hwnd, WM_CHAR, c, m->lparam); return 1;
}
API uint32_t w_MapVirtualKeyA(uint32_t code, uint32_t type)
{
    if (type == 3 || type == 1) { if (code == 0x2a) return type == 3 ? 0xa0 : 0x10; if (code == 0x36) return type == 3 ? 0xa1 : 0x10; } return 0;   // all the game asks: which Shift key
}
API int w_GetKeyboardLayoutNameA(char *n) { strcpy(n, "00000409"); return 1; }
API int16_t w_GetAsyncKeyState(int vk) { return f4_key_state(vk) ? (int16_t)0x8000 : 0; }

// Cursor
API int w_ShowCursor(int on) { return __atomic_add_fetch(&g_cursor, on ? 1 : -1, __ATOMIC_SEQ_CST); }
API int w_SetCursorPos(int x, int y) { LOCK; g_at = (point){x, y}; UNLOCK; return 1; }
API int w_GetCursorPos(point *p) { if (!p) return 0; LOCK; *p = g_at; UNLOCK; return 1; }
API int w_ClipCursor(const rect *r) { LOCK; g_clipped = r != NULL; if (r) g_clip = *r; UNLOCK; return 1; }
API int w_GetClipCursor(rect *r) { if (!r) return 0; int w, h; f4_window_size(&w, &h); LOCK; *r = g_clipped ? g_clip : (rect){0, 0, w, h}; UNLOCK; return 1; }
// Clipboard: closed; the game's text fields then paste nothing
API int w_OpenClipboard(void *h) { f4_set_error(5); return 0; }
API int w_CloseClipboard(void) { return 1; }
API int w_EmptyClipboard(void) { return 1; }
API int w_IsClipboardFormatAvailable(uint32_t f) { return 0; }
API void *w_GetClipboardData(uint32_t f) { return NULL; }
API void *w_SetClipboardData(uint32_t f, void *d) { return NULL; }

// Message boxes are how the game tells what is wrong. There is nobody to press a button: the answer that goes on is given (ignore, yes, OK).
static int box(const char *text, const char *title, uint32_t type)
{
    static const char *kind[] = {"", "ERROR", "QUESTION", "WARNING", "NOTE"}; static const struct { int n; const char *s; } answer[] = {{1, "OK"}, {1, "OK"}, {5, "Ignore"}, {6, "Yes"}, {6, "Yes"}, {2, "Cancel"}, {11, "Continue"}};
    uint32_t t = type & 15, k = type >> 4 & 15; if (t > 6) t = 0;
    f4_log("\n######## MESSAGE BOX %s: %s\n", k < 5 ? kind[k] : "", title ? title : "Error");
    for (const char *p = text ? text : ""; *p;) { size_t n = strcspn(p, "\r\n"); f4_log("#### %.*s\n", (int)(n > 900 ? 900 : n), p); p += n; if (*p == '\r') p++; if (*p == '\n') p++; }
    f4_log("######## answered: %s\n\n", answer[t].s); return answer[t].n;
}
API int w_MessageBoxA(void *h, const char *text, const char *title, uint32_t type) { return box(text, title, type); }
static void narrow(char *to, size_t n, const uint16_t *s)
{
    size_t k = 0; for (; s && *s && k + 4 < n; s++) { uint32_t c = *s; if (c >= 0xd800 && c < 0xdc00 && s[1] >= 0xdc00) c = 0x10000 + ((c - 0xd800) << 10) + (*++s - 0xdc00); if (c < 0x80) to[k++] = c; else if (c < 0x800) to[k++] = 0xc0 | c >> 6, to[k++] = 0x80 | (c & 63); else if (c < 0x10000) to[k++] = 0xe0 | c >> 12, to[k++] = 0x80 | (c >> 6 & 63), to[k++] = 0x80 | (c & 63); else to[k++] = 0xf0 | c >> 18, to[k++] = 0x80 | (c >> 12 & 63), to[k++] = 0x80 | (c >> 6 & 63), to[k++] = 0x80 | (c & 63); }
    to[k] = 0;
}
API int w_MessageBoxW(void *h, const uint16_t *text, const uint16_t *title, uint32_t type) { char a[2048], b[256]; narrow(a, sizeof a, text); narrow(b, sizeof b, title); return box(a, b, type); }
