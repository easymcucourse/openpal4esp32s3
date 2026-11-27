/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file SDL.h
 * Minimal SDL2 subset for running SDLPAL on ESP32-S3 without SDL.
 *
 * SDLPAL includes <SDL.h> (via sdl_compat.h). This header provides only the
 * types, constants and functions that the SDLPAL core uses once video.c,
 * aviplay.c and the optional players are replaced by the files in port/.
 * Declared versions follow SDL 2.0.22 so SDLPAL takes its SDL2 code paths.
 *
 * Values that matter for compatibility (scancodes = USB HID usage IDs,
 * keycodes, event types, audio formats) use the real SDL2 values.
 * Implementation: sdl_esp.c.
 */

#ifndef SDL_ESP_SDL_H
#define SDL_ESP_SDL_H

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <alloca.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Version                                                             */
/* ------------------------------------------------------------------ */

#define SDL_MAJOR_VERSION   2
#define SDL_MINOR_VERSION   0
#define SDL_PATCHLEVEL      22
#define SDL_VERSIONNUM(X, Y, Z)     ((X) * 1000 + (Y) * 100 + (Z))
#define SDL_COMPILEDVERSION SDL_VERSIONNUM(SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_PATCHLEVEL)
#define SDL_VERSION_ATLEAST(X, Y, Z) (SDL_COMPILEDVERSION >= SDL_VERSIONNUM(X, Y, Z))

/* ------------------------------------------------------------------ */
/* Basic types and helpers                                             */
/* ------------------------------------------------------------------ */

typedef int8_t   Sint8;
typedef uint8_t  Uint8;
typedef int16_t  Sint16;
typedef uint16_t Uint16;
typedef int32_t  Sint32;
typedef uint32_t Uint32;
typedef int64_t  Sint64;
typedef uint64_t Uint64;

typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;

#define SDLCALL
#define DECLSPEC
#define SDL_DECLSPEC
#define SDL_INLINE inline
#ifndef SDL_FORCE_INLINE
#define SDL_FORCE_INLINE __attribute__((always_inline)) static __inline__
#endif

#define SDL_ENABLE   1
#define SDL_DISABLE  0

#define SDL_malloc   malloc
#define SDL_calloc   calloc
#define SDL_realloc  realloc
#define SDL_free     free
#define SDL_memset   memset
#define SDL_memcpy   memcpy
#define SDL_strlen   strlen
#define SDL_strcmp   strcmp
#define SDL_strncmp  strncmp
#define SDL_strcasecmp  strcasecmp
#define SDL_strncasecmp strncasecmp
#define SDL_strrchr  strrchr
#define SDL_strdup   strdup
#define SDL_atoi     atoi
#define SDL_getenv   getenv
#define SDL_setenv   setenv
#define SDL_isspace(c) isspace((unsigned char)(c))
#define SDL_stack_alloc(type, count) (type *)alloca(sizeof(type) * (count))
#define SDL_stack_free(data)

/* Byte order: ESP32-S3 (Xtensa LX7) is little endian */
#define SDL_LIL_ENDIAN  1234
#define SDL_BIG_ENDIAN  4321
#define SDL_BYTEORDER   SDL_LIL_ENDIAN

SDL_FORCE_INLINE Uint16 SDL_Swap16(Uint16 x) { return (Uint16)((x << 8) | (x >> 8)); }
SDL_FORCE_INLINE Uint32 SDL_Swap32(Uint32 x) { return __builtin_bswap32(x); }
#define SDL_SwapLE16(X) (X)
#define SDL_SwapLE32(X) (X)
#define SDL_SwapBE16(X) SDL_Swap16(X)
#define SDL_SwapBE32(X) SDL_Swap32(X)

/* ------------------------------------------------------------------ */
/* Init, errors, hints                                                 */
/* ------------------------------------------------------------------ */

#define SDL_INIT_TIMER          0x00000001u
#define SDL_INIT_AUDIO          0x00000010u
#define SDL_INIT_VIDEO          0x00000020u
#define SDL_INIT_JOYSTICK       0x00000200u
#define SDL_INIT_EVENTS         0x00004000u
#define SDL_INIT_NOPARACHUTE    0x00100000u

int  SDL_Init(Uint32 flags);
void SDL_Quit(void);

int  SDL_SetError(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
const char *SDL_GetError(void);

#define SDL_HINT_RENDER_SCALE_QUALITY "SDL_RENDER_SCALE_QUALITY"
SDL_bool SDL_SetHint(const char *name, const char *value);

/* ------------------------------------------------------------------ */
/* Timer                                                               */
/* ------------------------------------------------------------------ */

Uint32 SDL_GetTicks(void);
void   SDL_Delay(Uint32 ms);
Uint64 SDL_GetPerformanceCounter(void);
Uint64 SDL_GetPerformanceFrequency(void);
#define SDL_TICKS_PASSED(A, B)  ((Sint32)((B) - (A)) <= 0)

/* ------------------------------------------------------------------ */
/* Video: 8bpp software surfaces only                                  */
/* ------------------------------------------------------------------ */

typedef struct SDL_Rect { int x, y, w, h; } SDL_Rect;

typedef struct SDL_Color { Uint8 r, g, b, a; } SDL_Color;
#define SDL_Colour SDL_Color

typedef struct SDL_Palette {
	int        ncolors;
	SDL_Color *colors;
	Uint32     version;
	int        refcount;
} SDL_Palette;

typedef struct SDL_PixelFormat {
	Uint32       format;
	SDL_Palette *palette;
	Uint8        BitsPerPixel;
	Uint8        BytesPerPixel;
	Uint32       Rmask, Gmask, Bmask, Amask;
} SDL_PixelFormat;

typedef struct SDL_Surface {
	Uint32           flags;
	SDL_PixelFormat *format;
	int              w, h;
	int              pitch;
	void            *pixels;
	void            *userdata;
	int              locked;
	SDL_Rect         clip_rect;
	int              refcount;
} SDL_Surface;

#define SDL_SWSURFACE   0
#define SDL_PREALLOC    0x00000001u
#define SDL_MUSTLOCK(S) 0

typedef struct SDL_Window SDL_Window;  /* never defined: there is no window */

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height, int depth,
                                  Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask);
SDL_Surface *SDL_CreateRGBSurfaceFrom(void *pixels, int width, int height, int depth, int pitch,
                                      Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask);
void SDL_FreeSurface(SDL_Surface *surface);
int  SDL_LockSurface(SDL_Surface *surface);
void SDL_UnlockSurface(SDL_Surface *surface);
int  SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
int  SDL_UpperBlit(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect);
#define SDL_BlitSurface SDL_UpperBlit

SDL_Palette *SDL_AllocPalette(int ncolors);
void SDL_FreePalette(SDL_Palette *palette);
int  SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors, int firstcolor, int ncolors);
int  SDL_SetSurfacePalette(SDL_Surface *surface, SDL_Palette *palette);

/* ------------------------------------------------------------------ */
/* Message boxes (printed to the console)                              */
/* ------------------------------------------------------------------ */

typedef enum {
	SDL_MESSAGEBOX_ERROR       = 0x10,
	SDL_MESSAGEBOX_WARNING     = 0x20,
	SDL_MESSAGEBOX_INFORMATION = 0x40
} SDL_MessageBoxFlags;

typedef struct {
	Uint32      flags;
	int         buttonid;
	const char *text;
} SDL_MessageBoxButtonData;

typedef struct {
	Uint32                          flags;
	SDL_Window                     *window;
	const char                     *title;
	const char                     *message;
	int                             numbuttons;
	const SDL_MessageBoxButtonData *buttons;
	const void                     *colorScheme;
} SDL_MessageBoxData;

int SDL_ShowMessageBox(const SDL_MessageBoxData *messageboxdata, int *buttonid);

/* ------------------------------------------------------------------ */
/* RWops (type only; SDLPAL uses it in the native MIDI path, disabled)  */
/* ------------------------------------------------------------------ */

typedef struct SDL_RWops SDL_RWops;

/* ------------------------------------------------------------------ */
/* Keyboard                                                            */
/* ------------------------------------------------------------------ */

/* Scancodes are USB HID keyboard usage IDs, exactly as in SDL2 */
typedef enum {
	SDL_SCANCODE_UNKNOWN = 0,
	SDL_SCANCODE_A = 4, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E,
	SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_I, SDL_SCANCODE_J,
	SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O,
	SDL_SCANCODE_P, SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T,
	SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X, SDL_SCANCODE_Y,
	SDL_SCANCODE_Z = 29,
	SDL_SCANCODE_1 = 30, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
	SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0 = 39,
	SDL_SCANCODE_RETURN = 40,
	SDL_SCANCODE_ESCAPE = 41,
	SDL_SCANCODE_BACKSPACE = 42,
	SDL_SCANCODE_TAB = 43,
	SDL_SCANCODE_SPACE = 44,
	SDL_SCANCODE_COMMA = 54,
	SDL_SCANCODE_PERIOD = 55,
	SDL_SCANCODE_F1 = 58, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5,
	SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10,
	SDL_SCANCODE_F11, SDL_SCANCODE_F12 = 69,
	SDL_SCANCODE_INSERT = 73,
	SDL_SCANCODE_HOME = 74,
	SDL_SCANCODE_PAGEUP = 75,
	SDL_SCANCODE_DELETE = 76,
	SDL_SCANCODE_END = 77,
	SDL_SCANCODE_PAGEDOWN = 78,
	SDL_SCANCODE_RIGHT = 79,
	SDL_SCANCODE_LEFT = 80,
	SDL_SCANCODE_DOWN = 81,
	SDL_SCANCODE_UP = 82,
	SDL_SCANCODE_KP_ENTER = 88,
	SDL_SCANCODE_KP_1 = 89, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3, SDL_SCANCODE_KP_4,
	SDL_SCANCODE_KP_5, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_8,
	SDL_SCANCODE_KP_9, SDL_SCANCODE_KP_0 = 98,
	SDL_SCANCODE_LCTRL = 224,
	SDL_SCANCODE_LSHIFT = 225,
	SDL_SCANCODE_LALT = 226,
	SDL_SCANCODE_LGUI = 227,
	SDL_SCANCODE_RCTRL = 228,
	SDL_SCANCODE_RSHIFT = 229,
	SDL_SCANCODE_RALT = 230,
	SDL_SCANCODE_RGUI = 231,
	SDL_NUM_SCANCODES = 512
} SDL_Scancode;

typedef Sint32 SDL_Keycode;

#define SDLK_SCANCODE_MASK (1 << 30)
#define SDL_SCANCODE_TO_KEYCODE(X) ((X) | SDLK_SCANCODE_MASK)

enum {
	SDLK_UNKNOWN   = 0,
	SDLK_RETURN    = '\r',
	SDLK_ESCAPE    = '\033',
	SDLK_BACKSPACE = '\b',
	SDLK_TAB       = '\t',
	SDLK_SPACE     = ' ',
	SDLK_COMMA     = ',',
	SDLK_PERIOD    = '.',
	SDLK_0 = '0', SDLK_1 = '1', SDLK_2 = '2', SDLK_3 = '3', SDLK_4 = '4',
	SDLK_5 = '5', SDLK_6 = '6', SDLK_7 = '7', SDLK_8 = '8', SDLK_9 = '9',
	SDLK_a = 'a', SDLK_b = 'b', SDLK_c = 'c', SDLK_d = 'd', SDLK_e = 'e', SDLK_f = 'f',
	SDLK_g = 'g', SDLK_h = 'h', SDLK_i = 'i', SDLK_j = 'j', SDLK_k = 'k', SDLK_l = 'l',
	SDLK_m = 'm', SDLK_n = 'n', SDLK_o = 'o', SDLK_p = 'p', SDLK_q = 'q', SDLK_r = 'r',
	SDLK_s = 's', SDLK_t = 't', SDLK_u = 'u', SDLK_v = 'v', SDLK_w = 'w', SDLK_x = 'x',
	SDLK_y = 'y', SDLK_z = 'z',
	SDLK_DELETE    = '\177',
	SDLK_F1  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F1),
	SDLK_F2  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F2),
	SDLK_F3  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F3),
	SDLK_F4  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F4),
	SDLK_F5  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F5),
	SDLK_F6  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F6),
	SDLK_F7  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F7),
	SDLK_F8  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F8),
	SDLK_F9  = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F9),
	SDLK_F10 = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F10),
	SDLK_F11 = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F11),
	SDLK_F12 = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_F12),
	SDLK_INSERT   = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_INSERT),
	SDLK_HOME     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_HOME),
	SDLK_PAGEUP   = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAGEUP),
	SDLK_END      = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_END),
	SDLK_PAGEDOWN = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_PAGEDOWN),
	SDLK_RIGHT    = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RIGHT),
	SDLK_LEFT     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LEFT),
	SDLK_DOWN     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_DOWN),
	SDLK_UP       = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_UP),
	SDLK_KP_ENTER = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_ENTER),
	SDLK_KP_1     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_1),
	SDLK_KP_2     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_2),
	SDLK_KP_3     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_3),
	SDLK_KP_4     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_4),
	SDLK_KP_5     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_5),
	SDLK_KP_6     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_6),
	SDLK_KP_7     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_7),
	SDLK_KP_8     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_8),
	SDLK_KP_9     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_9),
	SDLK_KP_0     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_KP_0),
	SDLK_LCTRL    = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LCTRL),
	SDLK_LSHIFT   = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LSHIFT),
	SDLK_LALT     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_LALT),
	SDLK_RCTRL    = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RCTRL),
	SDLK_RSHIFT   = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RSHIFT),
	SDLK_RALT     = SDL_SCANCODE_TO_KEYCODE(SDL_SCANCODE_RALT)
};

typedef enum {
	KMOD_NONE   = 0x0000,
	KMOD_LSHIFT = 0x0001,
	KMOD_RSHIFT = 0x0002,
	KMOD_LCTRL  = 0x0040,
	KMOD_RCTRL  = 0x0080,
	KMOD_LALT   = 0x0100,
	KMOD_RALT   = 0x0200
} SDL_Keymod;
#define KMOD_CTRL  (KMOD_LCTRL | KMOD_RCTRL)
#define KMOD_SHIFT (KMOD_LSHIFT | KMOD_RSHIFT)
#define KMOD_ALT   (KMOD_LALT | KMOD_RALT)

typedef struct SDL_Keysym {
	SDL_Scancode scancode;
	SDL_Keycode  sym;
	Uint16       mod;
	Uint32       unused;
} SDL_Keysym;

const Uint8 *SDL_GetKeyboardState(int *numkeys);
SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode key);
SDL_Keycode  SDL_GetKeyFromScancode(SDL_Scancode scancode);
SDL_Keymod   SDL_GetModState(void);

/* ------------------------------------------------------------------ */
/* Events                                                              */
/* ------------------------------------------------------------------ */

typedef enum {
	SDL_FIRSTEVENT = 0,
	SDL_QUIT = 0x100,
	SDL_APP_TERMINATING,
	SDL_APP_LOWMEMORY,
	SDL_APP_WILLENTERBACKGROUND,
	SDL_APP_DIDENTERBACKGROUND,
	SDL_APP_WILLENTERFOREGROUND,
	SDL_APP_DIDENTERFOREGROUND,
	SDL_WINDOWEVENT = 0x200,
	SDL_KEYDOWN = 0x300,
	SDL_KEYUP,
	SDL_MOUSEMOTION = 0x400,
	SDL_MOUSEBUTTONDOWN,
	SDL_MOUSEBUTTONUP,
	SDL_JOYAXISMOTION = 0x600,
	SDL_JOYBALLMOTION,
	SDL_JOYHATMOTION,
	SDL_JOYBUTTONDOWN,
	SDL_JOYBUTTONUP,
	SDL_JOYDEVICEADDED,
	SDL_JOYDEVICEREMOVED,
	SDL_FINGERDOWN = 0x700,
	SDL_FINGERUP,
	SDL_FINGERMOTION,
	SDL_USEREVENT = 0x8000
} SDL_EventType;

typedef enum {
	SDL_WINDOWEVENT_NONE,
	SDL_WINDOWEVENT_SHOWN,
	SDL_WINDOWEVENT_HIDDEN,
	SDL_WINDOWEVENT_EXPOSED,
	SDL_WINDOWEVENT_MOVED,
	SDL_WINDOWEVENT_RESIZED,
	SDL_WINDOWEVENT_SIZE_CHANGED
} SDL_WindowEventID;

#define SDL_RELEASED 0
#define SDL_PRESSED  1

typedef struct SDL_KeyboardEvent {
	Uint32     type;
	Uint32     timestamp;
	Uint32     windowID;
	Uint8      state;
	Uint8      repeat;
	Uint8      padding2;
	Uint8      padding3;
	SDL_Keysym keysym;
} SDL_KeyboardEvent;

typedef struct SDL_WindowEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint8  event;
	Uint8  padding1, padding2, padding3;
	Sint32 data1;
	Sint32 data2;
} SDL_WindowEvent;

typedef struct SDL_MouseButtonEvent {
	Uint32 type;
	Uint32 timestamp;
	Uint32 windowID;
	Uint32 which;
	Uint8  button;
	Uint8  state;
	Uint8  clicks;
	Uint8  padding1;
	Sint32 x;
	Sint32 y;
} SDL_MouseButtonEvent;

typedef union SDL_Event {
	Uint32               type;
	SDL_KeyboardEvent    key;
	SDL_WindowEvent      window;
	SDL_MouseButtonEvent button;
	Uint8                padding[56];
} SDL_Event;

int  SDL_PollEvent(SDL_Event *event);
void SDL_PumpEvents(void);
int  SDL_PushEvent(SDL_Event *event);

/* ------------------------------------------------------------------ */
/* Audio                                                               */
/* ------------------------------------------------------------------ */

typedef Uint16 SDL_AudioFormat;
#define AUDIO_U8      0x0008
#define AUDIO_S8      0x8008
#define AUDIO_U16LSB  0x0010
#define AUDIO_S16LSB  0x8010
#define AUDIO_U16MSB  0x1010
#define AUDIO_S16MSB  0x9010
#define AUDIO_U16     AUDIO_U16LSB
#define AUDIO_S16     AUDIO_S16LSB
#define AUDIO_U16SYS  AUDIO_U16LSB
#define AUDIO_S16SYS  AUDIO_S16LSB
#define SDL_AUDIO_BITSIZE(x) ((x) & 0xFF)

#define SDL_MIX_MAXVOLUME 128

typedef void (SDLCALL *SDL_AudioCallback)(void *userdata, Uint8 *stream, int len);

typedef struct SDL_AudioSpec {
	int               freq;
	SDL_AudioFormat   format;
	Uint8             channels;
	Uint8             silence;
	Uint16            samples;
	Uint16            padding;
	Uint32            size;
	SDL_AudioCallback callback;
	void             *userdata;
} SDL_AudioSpec;

typedef Uint32 SDL_AudioDeviceID;

int  SDL_GetNumAudioDrivers(void);
const char *SDL_GetAudioDriver(int index);
const char *SDL_GetCurrentAudioDriver(void);
int  SDL_GetNumAudioDevices(int iscapture);
const char *SDL_GetAudioDeviceName(int index, int iscapture);
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
                                      const SDL_AudioSpec *desired, SDL_AudioSpec *obtained,
                                      int allowed_changes);
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev);
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on);
void SDL_LockAudioDevice(SDL_AudioDeviceID dev);
void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev);

#ifdef __cplusplus
}
#endif

#endif /* SDL_ESP_SDL_H */
