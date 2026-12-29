// Files, below Windows' functions: where a Windows path leads (f4_path.c), and opening, reading, listing there on Linux and on the Switch.
#pragma once
#include "f4_win.h"
#include <pthread.h>
enum { F4_PATH = 1024 };
typedef uint16_t wch;
// Windows' error numbers
enum { E_FILE = 2, E_PATH = 3, E_DENIED = 5, E_HANDLE = 6, E_SHARE = 32, E_EOF = 38, E_EXISTS = 80, E_PARAM = 87, E_FULL = 112, E_SMALL = 122, E_NAME = 123, E_NOTEMPTY = 145, E_ALREADY = 183, E_IO = 1117 };

void f4_roots(const char *game, const char *user);        // the folders behind C:\Fallout4 and C:\Users\Player; call it first (else sdmc:/switch/fo4 or $F4_GAME, $F4_USER)
#define F4_GAME_DIR "C:\\Fallout4"
#define F4_USER_DIR "C:\\Users\\Player"
size_t f4_from_ansi(char *u8, size_t room, const char *a); size_t f4_from_wide(char *u8, size_t room, const wch *w);   // to UTF-8; room is enough or the text is cut
size_t f4_to_ansi(char *a, size_t room, const char *u8); size_t f4_to_wide(wch *w, size_t room, const char *u8);       // the length without the 0, also when it did not fit
int f4_full(const char *u8, char full[F4_PATH]);          // the whole Windows path (C:\...): 0, or Windows' error
int f4_host(const char *full, char host[F4_PATH]);        // where it is here; an existing name is found whatever its case
void f4_names_changed(const char *host);                  // a name was made or removed: forget the listing of its folder

typedef struct { int64_t size, made, changed, used; uint64_t id; int dir, readonly; } f4_info;   // times as Windows counts them: 100 ns since 1601, UTC
typedef struct { char *name; int64_t size; int dir; } f4_entry;
#ifdef __SWITCH__
#include <switch.h>
typedef struct { FsFile f; int write; volatile int64_t size; } f4_native_file;   // size: of one open for writing, which is the only opening of its file then
#else
typedef struct { int fd; int write; } f4_native_file;
#endif
// All give 0 or Windows' error.
enum { F4_KIND = 0, F4_SIZE_TOO = 1, F4_TIMES_TOO = 2, F4_ALL = 3 }; int f4_os_info(const char *host, f4_info *i, int what);   // each thing asked for costs calls on the card
int f4_os_open(const char *host, int write, f4_native_file *f);
int f4_os_create(const char *host);                       // an empty file; E_EXISTS when there is one
void f4_os_close(f4_native_file *f);
int64_t f4_os_read(f4_native_file *f, void *to, int64_t n, int64_t at);       // bytes, or minus an error; any thread, no shared position
int64_t f4_os_write(f4_native_file *f, const void *from, int64_t n, int64_t at);
int64_t f4_os_size(f4_native_file *f); int f4_os_resize(f4_native_file *f, int64_t n); int f4_os_flush(f4_native_file *f);
int f4_os_list(const char *host, f4_entry **out, int *n); // sorted without regard to case, as NTFS gives them; one block, to free
int f4_os_mkdir(const char *host); int f4_os_rmdir(const char *host); int f4_os_delete(const char *host); int f4_os_rename(const char *from, const char *to, int dir);
int f4_os_space(int64_t *free_, int64_t *total); int f4_os_set(const char *host, int readonly, int64_t made, int64_t used, int64_t changed);   // -1: as it is
#define F4_EPOCH 116444736000000000ll                     // 1970 in Windows' time

// An open file (f4_file.c), shared by the Windows handles and stdio.
typedef struct f4_file f4_file;
f4_file *f4_file_open(const char *u8, uint32_t access, uint32_t share, uint32_t how, uint32_t flags, uint32_t *error);
int64_t f4_file_read(f4_file *f, void *to, int64_t n, int64_t at); int64_t f4_file_write(f4_file *f, const void *from, int64_t n, int64_t at); int64_t f4_file_size(f4_file *f);
extern volatile uint32_t f4_write_count;                  // grows with everything that changes a file or a name
int f4_same(const char *a, const char *b);                // names, without regard to case
// Calls that Windows makes in the thread that asked for them, once it waits "alertably" (SleepEx, WaitForSingleObjectEx with TRUE): those call f4_apc_run and
// return 0xc0 when it gave something else than 0.
typedef API void (*f4_apc)(uint32_t error, uint32_t bytes, void *overlapped);
void f4_apc_add(f4_apc fn, uint32_t error, uint32_t bytes, void *overlapped); int f4_apc_run(void);
void f4_ini_flush(const char *full);                      // write what is not written yet: of one file, or of all (NULL; at the end)
int64_t f4_now(void);                                     // Windows' time
int64_t f4_zone(int64_t unix_seconds, int *summer);       // local time minus UTC then, in seconds
