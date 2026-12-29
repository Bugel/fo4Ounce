// The on-screen keyboard. The game's menus ask for it wherever a text is typed (the player's name, names of weapons and settlements, the search for mods): BSPCVirtualKeyboardDevice,
// slot 6, "Start". On a PC its functions are empty and the letters come from the real keyboard; here Start notes what is asked for, and the device's turn in the
// input manager's round (slot 1, once a frame: 141b2be30) opens the system's keyboard and hands the text over. Not at once in Start: that is called by the menu's own script,
// and the answer goes back into it. The game stands still while the keyboard is open.
// On the PC: nothing, as in the original, unless F4_KEYBOARD=<text> says what "is typed" (a test; empty: as if the keyboard did not open).
#include "f4_win.h"
#include <stdlib.h>
#include <string.h>
#ifdef __SWITCH__
#include <switch.h>
#endif
typedef struct { const char *text; void (*done)(void *, const char *); void (*cancel)(void *); void *user; uint32_t max, width; uint8_t reserved, password; } keyboard_info;
void f4_log(const char *, ...);
static keyboard_info g_k; static char g_text[256]; static int g_open;

extern char f_140bb9220[] __attribute__((weak));   // the name form's "done"
// 1: done, the text is in to; 0: the player went back; -1: there is no keyboard
static int ask(char *to, size_t size)
{
#ifdef __SWITCH__
    SwkbdConfig k; Result r = swkbdCreate(&k, 0); if (R_FAILED(r)) { f4_log("keyboard: not there (%#x)\n", r); return -1; }
    if (g_k.password) swkbdConfigMakePresetPassword(&k); else swkbdConfigMakePresetDefault(&k);
    swkbdConfigSetInitialText(&k, g_text); swkbdConfigSetStringLenMax(&k, g_k.max && g_k.max < 64 ? g_k.max : 64); swkbdConfigSetStringLenMin(&k, 1);
    r = swkbdShow(&k, to, size); swkbdClose(&k); if (R_FAILED(r)) f4_log("keyboard: closed without a text (%#x)\n", r);
    if (R_FAILED(r) && r != MAKERESULT(Module_Libnx, LibnxError_LibAppletBadExit)) return -1;   // that one is the player going back; all others: it did not open
    return R_SUCCEEDED(r) && to[0];
#else
    const char *e = getenv("F4_KEYBOARD"); if (!e || !*e) return -1; strncpy(to, e, size - 1); return 1;
#endif
}
uint64_t f_141b31a40(void *self, const keyboard_info *k)   // Start
{
#ifndef __SWITCH__
    if (!getenv("F4_KEYBOARD")) return 0;
#endif
    if (!k || !k->done) return 0; g_k = *k; g_text[0] = 0; if (k->text) { strncpy(g_text, k->text, sizeof g_text - 1); g_text[sizeof g_text - 1] = 0; } g_open = 1; return 0;
}
uint64_t f_141b31a30(void *self, float time)   // the device's turn
{
    if (!g_open) return 0; g_open = 0; char to[256] = {0}; keyboard_info k = g_k; int r = ask(to, sizeof to); f4_log("keyboard: %s\n", r > 0 ? "a text" : r ? "none, the old text stays" : "the player went back");
    if (r < 0 && !g_text[0] && (void *)k.done == (void *)f_140bb9220) { strcpy(to, "Survivor"); r = 1; f4_log("keyboard: the name is Survivor, the form takes no empty one\n"); }   // SPECIALMenu::TryAccept: nobody would get past it
    if (r > 0) k.done(k.user, to); else if (k.cancel) k.cancel(k.user); else k.done(k.user, g_text); return 0;
}
