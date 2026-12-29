// The game's big ranges side by side in a few large blocks of the Switch's heap (f4_mem.c; test: host/pool_test.c).
// Why: libounce's mimalloc hands out its memory in pieces of 32 MB, each for one class of sizes. A block of 64 MB from malloc takes 64 MB + 64 KB, so it spoils
// the third piece, and 20 ranges cost about 600 MB that nothing else could use: the driver's malloc of a few hundred bytes failed with 972 MB "free".
// Every range still has its full size, and nothing else ever lies inside it.
typedef struct { char *at, *end; } pool_seg;
static pool_seg pool_segs[24]; static int pool_count;
static char *pool_fit(pool_seg *s, size_t n)
{
    char *p = s->at;
    for (range *r = ranges; r;) {
        size_t have = (r->size + GRAIN - 1) & -GRAIN;
        if (r->at < p + n && p < r->at + have) { p = r->at + have; if (p > s->end || (size_t)(s->end - p) < n) return NULL; r = ranges; } else r = r->next;
    }
    return (size_t)(s->end - p) >= n ? p : NULL;
}
static char *pool_take(size_t size)
{
    size_t n = (size + GRAIN - 1) & -GRAIN; char *p;
    for (int i = 0; i < pool_count; i++) if (p = pool_fit(&pool_segs[i], n)) return p;
    if (pool_count == 24) return NULL;
    size_t want = pool_count == 0 ? 4032ull << 20 : pool_count == 1 ? 1024ull << 20 : 256ull << 20; if (want < n) want = n;
    if (!(p = malloc(want))) { if (want == n || !(p = malloc(want = n))) return NULL; }
    char *at = (char *)(((uintptr_t)p + GRAIN - 1) & -GRAIN), *end = (char *)((uintptr_t)(p + want) & -GRAIN);   // malloc gives 64 KB alignment for these sizes; if not, the ends are left out
    if ((size_t)(end - at) < n) { free(p); return NULL; }
    pool_segs[pool_count++] = (pool_seg){at, end}; return at;
}
