// Window, input, sound and the outside libraries: what these files share, and what the rest of the port may call.
#pragma once
#include "f4_win.h"
#define F4_WEAK __attribute__((weak))          // for functions another file may have too: that one is taken then
#define HR(x) ((int32_t)(x))
typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } f4_guid;

// options (f4_option.c): F4_<NAME> in the environment, else "name = value" in fo4_options.txt next to the game, else the default
const char *f4_option(const char *name, const char *def); int f4_option_int(const char *name, int def);
double f4_seconds(void);                       // since the first call
void f4_random(void *to, size_t n);            // from the system

// window (f4_window.c). The messages are for the thread that made the window; the functions here may be called by any thread.
void f4_window_size(int *w, int *h);           // of the screen: options width, height (1920 x 1080)
void *f4_window_main(void);                    // the game's window or NULL
void f4_window_active(int on);                 // the player went to another app, or came back
void f4_window_close(void);                    // asks the game to end
void f4_window_post(uint32_t msg, uint64_t w, int64_t l);
int f4_raw_key(int vk, int down);              // a key of the PC keyboard, as raw input and as WM_KEYDOWN/UP; 0 when there is no window yet
int f4_raw_mouse(int dx, int dy, uint32_t buttons, int wheel);   // buttons: Windows' RI_MOUSE_* changes

// input (f4_input.c)
void f4_input_poll(void);                      // plays what is due of the test script (option input_script)
int f4_key_state(int vk);

// sound (f4_audio.c, f4_reverb.c, f4_wma.c)
int32_t f4_xaudio2_create(void **out); int32_t f4_reverb_create(void **out);
void f4_audio_render(float *stereo, int passes);   // for tests, with the option audio=manual: 480 frames of 48 kHz stereo each
void f4_film_mix(float *stereo, int frames); void f4_audio_wanted(void);   // the videos' sound (f4_bink.c), added to the rest; the sound thread is started for it
typedef struct f4_wma f4_wma;                  // WMA 2 packets to float samples
#define F4_WMA_MOST 34816                      // frames one packet can give
f4_wma *f4_wma_open(int rate, int channels, int bytes_per_second, int packet_bytes); int f4_wma_frame(const f4_wma *w);
int f4_wma_decode(f4_wma *w, const void *packet, float *out);   // frames written, interleaved; packet NULL: what is left at the end
void f4_wma_reset(f4_wma *w); void f4_wma_close(f4_wma *w); int f4_wma_works(void);
