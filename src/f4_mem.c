// VirtualAlloc and the system's heaps.
//
// How the game uses VirtualAlloc: it reserves a range for each of its own heaps (0x2000, always at an address we choose), commits it piece by piece as the
// heap grows (0x1000), gives pieces back (VirtualFree 0x4000) and in the end the range (0x8000). Always readable and writable, never by address of its own.
// It relies on: 64 KB alignment, zeros in a fresh or recommitted piece, committing twice being harmless, and what was given back not costing memory.
//   Linux: a range is an inaccessible mapping; committing makes pieces accessible, decommitting puts fresh inaccessible pages there.
//   Switch: there is no memory that comes into being on first use, and the system refuses svcMapPhysicalMemory to us. See "Switch" below.
#ifndef __SWITCH__
#define _GNU_SOURCE
#endif
#include "f4_thread.h"
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#ifdef __SWITCH__
#include <switch2/memory/heap.h>
#endif
#ifndef __SWITCH__
#include <sys/mman.h>
#include <unistd.h>
#endif
#define GRAIN 0x10000ull
#define PAGE 0x1000ull
#define COMMIT 0x1000u
#define RESERVE 0x2000u
#define DECOMMIT 0x4000u
#define RELEASE 0x8000u
#define RESET 0x80000u
typedef struct range { struct range *next; char *at; size_t size, committed; uint64_t *map; void *raw; void *phys; size_t room, top; } range;
// room is always the whole size: a range with less memory than the game was told would have other blocks of the heap in its rest, and the game, which asks "is this address in my range?", would take them for its own
static size_t room_of(size_t n) { return n; }
int f4_pool_on = 1;   // 0: every range is a block of its own again
static range *ranges; static volatile uint32_t lock_word; size_t f4_vm_reserved, f4_vm_committed, f4_vm_peak;
static void lock(void) { while (__atomic_exchange_n(&lock_word, 2, __ATOMIC_ACQUIRE)) f4_sleep_on(&lock_word, 2, -1); }
static void unlock(void) { __atomic_store_n(&lock_word, 0, __ATOMIC_RELEASE); f4_wake(&lock_word, 1); }
static int bit(range *r, size_t p) { return r->map[p / 64] >> p % 64 & 1; }

#if !defined __SWITCH__ && defined F4_PLAIN
// the PC with the Switch's kind of ranges (tools/host.sh with F4_DEF=-DF4_PLAIN): plain memory from the pool, so that faults of that layout show up here too
#include "f4_pool.h"
static int sys_reserve(range *r) { if (r->size >= 16u << 20 && (r->at = pool_take(r->size))) { r->raw = NULL; return 1; } r->raw = malloc(r->size + GRAIN); r->at = (char *)(((uintptr_t)r->raw + GRAIN - 1) & -GRAIN); return r->raw != NULL; }
static int sys_commit(range *r, size_t page, size_t n) { memset(r->at + page * PAGE, 0, n * PAGE); return 1; }
static void sys_decommit(range *r, size_t page, size_t n) { }
static void sys_release(range *r) { free(r->raw); }
static size_t sys_total(void) { return 9148ull << 20; }
#elif !defined __SWITCH__
static int sys_reserve(range *r)
{
    char *p = mmap(NULL, r->size + GRAIN, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); if (p == MAP_FAILED) return 0;
    r->raw = p; r->at = (char *)(((uintptr_t)p + GRAIN - 1) & -GRAIN); return 1;
}
static int sys_commit(range *r, size_t page, size_t n) { return !mprotect(r->at + page * PAGE, n * PAGE, PROT_READ | PROT_WRITE); }
static void sys_decommit(range *r, size_t page, size_t n) { if (mmap(r->at + page * PAGE, n * PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0) == MAP_FAILED) f4_log("VirtualFree: the system took nothing back\n"); }
static void sys_release(range *r) { munmap(r->raw, r->size + GRAIN); }
static size_t sys_total(void) { return 9148ull << 20; }                    // what the game gets on the Switch
#else
// Switch. The address space is large, the memory is one heap that belongs to the app from the start (9 GB). A range gets addresses without memory from
// virtmem; a commit takes 64 KB blocks from malloc's heap and maps them there, a decommit unmaps them and gives them back. The system calls for this
// (svcMapProcessCodeMemory, then svcSetProcessMemoryPermission to make it writable) need the app's own process handle, which the homebrew loader gives.
// If that does not work on some system (tried once at the start), a range is a plain block of the heap, at its full size: more memory used, else the same.
// The console ends an app that asks for this mapping, without a word. So it is off, and every range is a plain block of the heap at
// its full size (malloc gives blocks of 4 GB; memalign does not give such large ones, so the 64 KB are found by hand).
#include "f4_pool.h"
static int mapped_mode = 0; static Handle proc;
static int map_blocks(char *to, char *from, size_t n)
{
    if (R_FAILED(svcMapProcessCodeMemory(proc, (u64)to, (u64)from, n))) return 0;
    if (R_SUCCEEDED(svcSetProcessMemoryPermission(proc, (u64)to, n, Perm_Rw))) return 1;
    svcUnmapProcessCodeMemory(proc, (u64)to, (u64)from, n); return 0;
}
static int try_mapping(void)
{
    proc = envGetOwnProcessHandle(); if (proc == INVALID_HANDLE) return 0;
    char *b = memalign(GRAIN, GRAIN); if (!b) return 0; b[5] = 7; virtmemLock(); char *v = virtmemFindCodeMemory(GRAIN, GRAIN); int ok = v && map_blocks(v, b, GRAIN); virtmemUnlock();
    if (ok) { ok = v[5] == 7; v[5] = 9; svcUnmapProcessCodeMemory(proc, (u64)v, (u64)b, GRAIN); ok = ok && b[5] == 9; }
    free(b); return ok;
}
static int sys_reserve(range *r)
{
    if (mapped_mode < 0) { mapped_mode = try_mapping(); f4_log("VirtualAlloc: %s\n", mapped_mode ? "pieces are mapped as the game needs them" : "whole ranges are taken from the heap at once"); }
    if (!mapped_mode && f4_pool_on && r->size >= 16u << 20 && (r->at = pool_take(r->size))) { r->raw = NULL; return 1; }   // raw NULL: lies in a block of the pool, which stays
    if (!mapped_mode) { r->raw = malloc(r->room + GRAIN); r->at = (char *)(((uintptr_t)r->raw + GRAIN - 1) & -GRAIN); if (!r->raw) f4_log("VirtualAlloc: the heap has %llu MB left\n", (unsigned long long)heapGetFreeSize() >> 20); return r->raw != NULL; }
    size_t blocks = (r->size + GRAIN - 1) / GRAIN; r->phys = calloc(blocks, sizeof(char *) + sizeof(uint32_t)); if (!r->phys) return 0;   // a pointer and a page count for every block
    virtmemLock(); char *v = virtmemFindCodeMemory(blocks * GRAIN + GRAIN, GRAIN); if (v) { r->at = (char *)(((uintptr_t)v + GRAIN - 1) & -GRAIN); r->raw = virtmemAddReservation(r->at, blocks * GRAIN); } virtmemUnlock();
    if (!v || !r->raw) { free(r->phys); return 0; } return 1;
}
#define BLOCK_AT(r, b) (((char **)(r)->phys)[b])
#define BLOCK_USED(r, b) (((uint32_t *)((char **)(r)->phys + ((r)->size + GRAIN - 1) / GRAIN))[b])
static void drop_block(range *r, size_t b) { char *m = BLOCK_AT(r, b); if (!m) return; if (R_FAILED(svcUnmapProcessCodeMemory(proc, (u64)r->at + b * GRAIN, (u64)m, GRAIN))) { f4_log("VirtualFree: a block could not be unmapped\n"); f4_stop(); } free(m); BLOCK_AT(r, b) = NULL; }
static void sys_decommit(range *r, size_t page, size_t n)
{
    if (!mapped_mode) return;                                             // zeroed at the next commit
    for (size_t p = page; p < page + n; p++) if (!--BLOCK_USED(r, p / 16)) drop_block(r, p / 16);
}
static int sys_commit(range *r, size_t page, size_t n)
{
    if (!mapped_mode) { memset(r->at + page * PAGE, 0, n * PAGE); return 1; }
    size_t p = page;
    for (; p < page + n; p++) {
        size_t b = p / 16; if (!BLOCK_AT(r, b)) { char *m = memalign(GRAIN, GRAIN); if (!m) break; if (!map_blocks(r->at + b * GRAIN, m, GRAIN)) { free(m); break; } BLOCK_AT(r, b) = m; }
        BLOCK_USED(r, b)++; memset(r->at + p * PAGE, 0, PAGE);
    }
    if (p == page + n) return 1; if (p > page) sys_decommit(r, page, p - page); return 0;
}
static void sys_release(range *r)
{
    if (!mapped_mode) { free(r->raw); return; }
    for (size_t b = 0; b < (r->size + GRAIN - 1) / GRAIN; b++) drop_block(r, b); virtmemLock(); virtmemRemoveReservation(r->raw); virtmemUnlock(); free(r->phys);
}
static size_t sys_total(void) { u64 v = 0; svcGetInfo(&v, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0); return v; }
#endif

static range *range_at(const void *p) { for (range *r = ranges; r; r = r->next) if ((const char *)p >= r->at && (const char *)p < r->at + r->size) return r; return NULL; }
// the pages first..last become committed (1) or not (0); runs that are already so are left alone
static int change(range *r, size_t first, size_t last, int to)
{
    for (size_t p = first; p <= last;) {
        if (bit(r, p) == to) { p++; continue; }
        size_t e = p; while (e <= last && bit(r, e) != to) e++;
        if (to && e * PAGE > r->room) { f4_log("VirtualAlloc: a range of %zu MB has memory for %zu MB only and is asked for more (%zu MB in use)\n", r->size >> 20, r->room >> 20, r->committed >> 20); return 0; }
        if (to && e * PAGE > r->top) r->top = e * PAGE;
        if (to) { if (!sys_commit(r, p, e - p)) return 0; } else sys_decommit(r, p, e - p);
        for (size_t i = p; i < e; i++) r->map[i / 64] ^= 1ull << i % 64;
        size_t b = (e - p) * PAGE; if (to) { r->committed += b; f4_vm_committed += b; if (f4_vm_committed > f4_vm_peak) f4_vm_peak = f4_vm_committed; } else { r->committed -= b; f4_vm_committed -= b; }
        p = e;
    }
    return 1;
}
API void *w_VirtualAlloc(void *at, size_t size, uint32_t type, uint32_t protect)
{
    if (!size || !(type & (COMMIT | RESERVE | RESET))) { f4_set_error(87); return NULL; }
    if (protect != 4 && protect != 0x40 && protect != 1 && protect != 2) f4_log("VirtualAlloc: protection %#x is taken as read and write\n", protect);
    if (type & RESET) return at;
    range *r; lock();
    if (type & RESERVE || !at) {
        size = (size + PAGE - 1) & -PAGE;
        if (at) { unlock(); f4_log("VirtualAlloc: a range at the fixed address %p was asked for\n", at); f4_set_error(487); return NULL; }
        if (size >= 32u << 20) f4_log("VirtualAlloc: %zu MB reserved by %p\n", size >> 20, __builtin_return_address(0));
        r = calloc(1, sizeof *r); if (r) { r->size = size; r->room = room_of(size); r->map = calloc((size / PAGE + 63) / 64, 8); }
        if (!r || !r->map || !sys_reserve(r)) { unlock(); if (r) free(r->map); free(r); f4_log("VirtualAlloc: no room for %zu KB\n", size >> 10); f4_set_error(8); return NULL; }
        r->next = ranges; ranges = r; f4_vm_reserved += size;
        if (type & COMMIT && !change(r, 0, size / PAGE - 1, 1)) { ranges = r->next; f4_vm_reserved -= size; sys_release(r); free(r->map); free(r); unlock(); f4_set_error(8); return NULL; }
        void *p = r->at; unlock(); return p;
    }
    r = range_at(at); size_t a = r ? (char *)at - r->at : 0;
    if (!r || size > r->size - a) { unlock(); f4_set_error(487); return NULL; }
    int ok = change(r, a / PAGE, (a + size - 1) / PAGE, 1); unlock();
    if (!ok) { f4_log("VirtualAlloc: no memory for %zu KB more (%zu MB in use)\n", size >> 10, f4_vm_committed >> 20); f4_set_error(1455); return NULL; }
    return r->at + a / PAGE * PAGE;
}
API int w_VirtualFree(void *at, size_t size, uint32_t type)
{
    lock(); range *r = range_at(at); size_t a = r ? (char *)at - r->at : 0;
    if (!r) { unlock(); f4_set_error(487); return 0; }
    if (type == RELEASE) {
        if (size || a) { unlock(); f4_set_error(size ? 87 : 487); return 0; }
        for (range **q = &ranges; *q; q = &(*q)->next) if (*q == r) { *q = r->next; break; }
        f4_vm_reserved -= r->size; f4_vm_committed -= r->committed; sys_release(r); unlock(); free(r->map); free(r); return 1;
    }
    if (type != DECOMMIT) { unlock(); f4_set_error(87); return 0; }
    if (!size) { if (a) { unlock(); f4_set_error(487); return 0; } size = r->size; }
    if (size > r->size - a) { unlock(); f4_set_error(487); return 0; }
    change(r, a / PAGE, (a + size - 1) / PAGE, 0); unlock(); return 1;
}
void f4_vm_report(void)
{
    lock(); for (range *r = ranges; r; r = r->next) f4_log("   range %p: %zu KB reserved, %zu KB in use, up to %zu KB\n", r->at, r->size >> 10, r->committed >> 10, r->top >> 10); unlock();
    f4_log("   together %zu MB reserved, %zu MB in use, at most %zu MB\n", f4_vm_reserved >> 20, f4_vm_committed >> 20, f4_vm_peak >> 20);
}

// ---- heaps: all are malloc's. A block of GlobalAlloc or LocalAlloc is its own address, movable or not
API void *w_malloc(size_t n); API void w_free(void *p); API size_t w__msize(void *p);
static char process_heap;
API void *w_GetProcessHeap(void) { return &process_heap; }
API void *w_HeapAlloc(void *heap, uint32_t flags, size_t n) { void *p = w_malloc(n); if (p && flags & 8) memset(p, 0, n); return p; }
API int w_HeapFree(void *heap, uint32_t flags, void *p) { w_free(p); return 1; }
API void *w_GlobalAlloc(uint32_t flags, size_t n) { void *p = w_malloc(n); if (!p) f4_set_error(8); else if (flags & 0x40) memset(p, 0, n); return p; }
API void *w_GlobalLock(void *p) { return p; }
API int w_GlobalUnlock(void *p) { f4_set_error(0); return 0; }
API void *w_GlobalFree(void *p) { w_free(p); return NULL; }
API void *w_LocalAlloc(uint32_t flags, size_t n) { return w_GlobalAlloc(flags, n); }
API void *w_LocalFree(void *p) { w_free(p); return NULL; }

typedef struct { uint32_t size, load; uint64_t phys, phys_free, page, page_free, virt, virt_free, ext; } memory_status;
API int w_GlobalMemoryStatusEx(void *p)
{
    memory_status *m = p; if (m->size != sizeof *m) { f4_set_error(87); return 0; }
    uint64_t all = sys_total(), used = f4_vm_committed;
#ifndef __SWITCH__
    struct mallinfo2 i = mallinfo2(); used += i.uordblks + i.hblkhd;
#else
    u64 heapGetFreeSize(void); uint64_t left = heapGetFreeSize(); used = left < all ? all - left : 0;   // what VirtualAlloc took comes from there too
#endif
    m->phys = m->page = all; m->phys_free = m->page_free = used < all ? all - used : 0; m->load = all ? (uint32_t)((all - m->phys_free) * 100 / all) : 0; m->virt = 0x7fffffe0000; m->virt_free = m->virt - f4_vm_reserved; m->ext = 0; return 1;
}
