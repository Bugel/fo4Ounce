// Fallout 4 port: the pieces shared by the Switch app and the PC tests.
#pragma once
#include <stddef.h>
#include <stdint.h>
#define F4_BASE 0x140000000ull
#define F4_SIZE 0x6cb9000u
#ifdef __cplusplus
extern "C" {
#endif
extern unsigned char f4_image[F4_SIZE];                                   // the game's data, at its own offsets
typedef struct { uint32_t rva; int32_t rel; } f4_fn;                      // a function of the game and where its ARM code is (from the entry itself)
extern const f4_fn f4_functions[]; extern const uint32_t f4_function_count, f4_missing_count, f4_listed_count;   // sorted by rva; the missing ones have rel 0
typedef struct { int probes, probes_ok; uint32_t relocs, to_data, to_code, to_missing, to_inside; const char *error; } f4_loaded;
int f4_load(const char *exe, f4_loaded *r);                               // 0 when the image is loaded and every pointer in it corrected
void *f4_native(uint64_t address);                                        // ARM code for a game address, or NULL
extern const f4_fn f4_import_stubs[]; extern const uint32_t f4_import_stub_count;
int64_t f4_rva_of(uint64_t code);                                         // the game function an ARM code address is, or -1 (for the tests)
void *f4_arena(size_t size, size_t align);                                 // the tests' own memory for the game's malloc; NULL outside a test
extern int f4_testing;
void f4_stop(void);                                                        // the game cannot go on
void f4_log(const char *fmt, ...);
typedef struct { uint32_t rva; const char *sig; uint64_t want[2]; } f4_test;
extern const f4_test f4_tests[]; extern const uint32_t f4_test_count;
void f4_test_move(void *to);
uint64_t f4_run_test(void *fn, const char *sig, int variant);             // calls fn on prepared memory; a hash of its result and of what it wrote
#ifdef __cplusplus
}
#endif
