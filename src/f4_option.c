// Options, time and chance.
#include "f4_dev.h"
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <sys/random.h>
#endif
static struct { char name[40], value[200]; } g_o[96]; static int g_n; static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static void load(void)
{
    const char *names[] = {getenv("F4_OPTIONS"),
#ifdef __SWITCH__
        "sdmc:/switch/fo4/fo4_options.txt",
#endif
        "fo4_options.txt"};
    FILE *f = NULL; for (size_t i = 0; i < sizeof names / sizeof *names && !f; i++) if (names[i]) f = fopen(names[i], "r");
    char l[300]; if (!f) return;
    while (g_n < 96 && fgets(l, sizeof l, f))
    {
        char *p = l; while (isspace((uint8_t)*p)) p++;
        char *eq = strchr(p, '='); if (*p == '#' || *p == ';' || !eq) continue;
        char *e = eq; while (e > p && isspace((uint8_t)e[-1])) e--;
        char *v = eq + 1; while (isspace((uint8_t)*v)) v++;
        char *z = v + strlen(v); while (z > v && isspace((uint8_t)z[-1])) z--;
        if (e - p >= 40 || z - v >= 200) continue;
        memcpy(g_o[g_n].name, p, e - p); memcpy(g_o[g_n].value, v, z - v); g_n++;
    }
    fclose(f);
}
const char *f4_option(const char *name, const char *def)
{
    char e[64] = "F4_"; int i = 3; for (const char *p = name; *p && i < 63; p++) e[i++] = toupper((uint8_t)*p); e[i] = 0;
    const char *v = getenv(e); if (v) return v;
    pthread_once(&g_once, load);
    for (int k = 0; k < g_n; k++) if (!strcmp(g_o[k].name, name)) return g_o[k].value;
    return def;
}
int f4_option_int(const char *name, int def) { const char *v = f4_option(name, NULL); return v && *v ? (int)strtol(v, NULL, 0) : def; }
double f4_seconds(void)
{
    static volatile int64_t start; struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); int64_t n = t.tv_sec * 1000000000ll + t.tv_nsec, none = 0;
    if (!start) __atomic_compare_exchange_n(&start, &none, n, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return (n - start) / 1e9;
}
void f4_random(void *to, size_t n)
{
#ifdef __SWITCH__
    randomGet(to, n);
#else
    uint8_t *p = to; while (n) { ssize_t k = getrandom(p, n > 256 ? 256 : n, 0); if (k <= 0) continue; p += k; n -= k; }
#endif
}
