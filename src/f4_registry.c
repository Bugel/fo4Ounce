// advapi32: the registry and the user's name; shell32's ShellExecute; winmm's clock.
// The registry is empty at start and forgets at the end. The game asks for: its own key Software\Bethesda Softworks\Fallout4 (settings of the kind RegSettingCollection,
// 0x141cf7800; without them the built-in values stay) and Windows' MachineGuid (Bethesda.net's client, which does without).
#include "f4_dev.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
typedef struct value { struct value *next; char *name; uint32_t type, size; uint8_t data[]; } value; typedef struct key { struct key *next; char *name; value *v; } key;
static key *g_keys; static pthread_mutex_t g_l = PTHREAD_MUTEX_INITIALIZER;
static key *open_key(void *root, const char *sub, int make)
{
    char n[600]; uint64_t r = (uint64_t)(uintptr_t)root; const char *base = "";
    if ((r & 0xffffffff) >= 0x80000000 && (r & 0xffffffff) < 0x80000010) snprintf(n, sizeof n, "%x\\%s", (uint32_t)r, sub ? sub : ""); else { for (key *k = g_keys; k; k = k->next) if (k == root) base = k->name; snprintf(n, sizeof n, "%s\\%s", base, sub ? sub : ""); }
    for (key *k = g_keys; k; k = k->next) if (!strcasecmp(k->name, n)) return k;
    if (!make) return NULL; key *k = calloc(1, sizeof *k); k->name = strdup(n); k->next = g_keys; g_keys = k; return k;
}
static key *is_key(void *h) { for (key *k = g_keys; k; k = k->next) if (k == h) return k; return NULL; }
API int32_t w_RegOpenKeyExA(void *root, const char *sub, uint32_t o, uint32_t access, void **out) { pthread_mutex_lock(&g_l); key *k = open_key(root, sub, 0); pthread_mutex_unlock(&g_l); if (out) *out = k; return k ? 0 : 2; }
API int32_t w_RegCreateKeyExA(void *root, const char *sub, uint32_t r, char *cls, uint32_t o, uint32_t access, void *sec, void **out, uint32_t *how)
{
    pthread_mutex_lock(&g_l); key *was = open_key(root, sub, 0), *k = was ? was : open_key(root, sub, 1); pthread_mutex_unlock(&g_l); if (how) *how = was ? 2 : 1; if (out) *out = k; return 0;
}
API int32_t w_RegQueryValueExA(void *h, const char *name, uint32_t *r, uint32_t *type, uint8_t *data, uint32_t *size)
{
    int32_t e = 2; pthread_mutex_lock(&g_l); key *k = is_key(h); if (!k) e = 6;
    for (value *v = k ? k->v : NULL; v; v = v->next) if (!strcasecmp(v->name, name ? name : "")) { e = 0; if (type) *type = v->type; if (data && size && *size < v->size) e = 234; else if (data) memcpy(data, v->data, v->size); if (size) *size = v->size; break; }
    pthread_mutex_unlock(&g_l); return e;
}
API int32_t w_RegSetValueExA(void *h, const char *name, uint32_t r, uint32_t type, const uint8_t *data, uint32_t size)
{
    pthread_mutex_lock(&g_l); key *k = is_key(h); if (!k) { pthread_mutex_unlock(&g_l); return 6; } if (!name) name = "";
    for (value **p = &k->v; *p; p = &(*p)->next) if (!strcasecmp((*p)->name, name)) { value *v = *p; *p = v->next; free(v->name); free(v); break; }
    value *v = malloc(sizeof *v + size); v->name = strdup(name); v->type = type; v->size = size; if (size) memcpy(v->data, data, size); v->next = k->v; k->v = v; pthread_mutex_unlock(&g_l); return 0;
}
API int32_t w_RegCloseKey(void *h) { return 0; }
API int w_GetUserNameA(char *to, uint32_t *n) { const char *u = f4_option("user", "Player"); uint32_t k = strlen(u) + 1, room = n ? *n : 0; if (n) *n = k; if (!to || room < k) { f4_set_error(122); return 0; } memcpy(to, u, k); return 1; }
API __attribute__((weak)) void *w_ShellExecuteA(void *w, const char *verb, const char *file, const char *args, const char *dir, int show) { f4_log("asked to open %s: not done\n", file ? file : "nothing"); return (void *)(uintptr_t)2; }
F4_WEAK uint32_t w_timeGetTime(void); F4_WEAK uint32_t w_timeBeginPeriod(uint32_t); F4_WEAK uint32_t w_timeEndPeriod(uint32_t); F4_WEAK uint32_t w_timeGetDevCaps(uint32_t *, uint32_t);   // another file may have them
API uint32_t w_timeGetTime(void) { return (uint32_t)(int64_t)(f4_seconds() * 1000); }
API uint32_t w_timeBeginPeriod(uint32_t ms) { return 0; }
API uint32_t w_timeEndPeriod(uint32_t ms) { return 0; }
API uint32_t w_timeGetDevCaps(uint32_t *c, uint32_t n) { if (!c || n < 8) return 129; c[0] = 1; c[1] = 1000000; return 0; }
