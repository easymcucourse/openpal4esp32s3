/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 openpal4esp32s3 contributors */

/**
 * @file sdl_esp.c
 * Implementation of the minimal SDL2 subset declared in sdl/SDL.h, on top of
 * FreeRTOS and ESP-IDF. Board-specific I/O goes through the SDLPAL_Port_*
 * hooks in sdlpal_port.h.
 */

#include <stdarg.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#include "SDL.h"
#include "sdlpal_port.h"

static const char *TAG = "sdl";

/* ------------------------------------------------------------------ */
/* Init, errors, hints                                                 */
/* ------------------------------------------------------------------ */

static SemaphoreHandle_t s_audio_lock;
static portMUX_TYPE s_event_mux = portMUX_INITIALIZER_UNLOCKED;

int SDL_Init(Uint32 flags)
{
	(void)flags;
	if (s_audio_lock == NULL) {
		s_audio_lock = xSemaphoreCreateRecursiveMutex();
		if (s_audio_lock == NULL) {
			return SDL_SetError("out of memory");
		}
	}
	return 0;
}

void SDL_Quit(void)
{
}

static char s_error[128];

int SDL_SetError(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(s_error, sizeof(s_error), fmt, ap);
	va_end(ap);
	return -1;
}

const char *SDL_GetError(void)
{
	return s_error;
}

SDL_bool SDL_SetHint(const char *name, const char *value)
{
	(void)name;
	(void)value;
	return SDL_FALSE;
}

int SDL_ShowMessageBox(const SDL_MessageBoxData *data, int *buttonid)
{
	if (data != NULL) {
		ESP_LOGW(TAG, "%s: %s", data->title ? data->title : "", data->message ? data->message : "");
	}
	if (buttonid != NULL) {
		*buttonid = (data != NULL && data->numbuttons > 0) ? data->buttons[0].buttonid : -1;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Timer                                                               */
/* ------------------------------------------------------------------ */

Uint32 SDL_GetTicks(void)
{
	return (Uint32)(esp_timer_get_time() / 1000);
}

void SDL_Delay(Uint32 ms)
{
	TickType_t ticks = pdMS_TO_TICKS(ms);

	if (ms == 0) {
		taskYIELD();
		return;
	}
	vTaskDelay(ticks > 0 ? ticks : 1);
}

Uint64 SDL_GetPerformanceCounter(void)
{
	return (Uint64)esp_timer_get_time();
}

Uint64 SDL_GetPerformanceFrequency(void)
{
	return 1000000;
}

/* ------------------------------------------------------------------ */
/* Surfaces                                                            */
/* ------------------------------------------------------------------ */

/* Surface pixels and palettes go to PSRAM; internal RAM is kept for DMA and drivers */
static void *sdl_alloc(size_t size)
{
	return heap_caps_malloc_prefer(size, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_DEFAULT);
}

static void *sdl_calloc(size_t size)
{
	void *p = sdl_alloc(size);
	if (p != NULL) memset(p, 0, size);
	return p;
}

SDL_Surface *SDL_CreateRGBSurfaceFrom(void *pixels, int width, int height, int depth, int pitch,
                                      Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask)
{
	SDL_Surface *s;

	if (width < 0 || height < 0 || (depth != 8 && depth != 16 && depth != 32)) {
		SDL_SetError("unsupported surface %dx%dx%d", width, height, depth);
		return NULL;
	}

	s = calloc(1, sizeof(SDL_Surface) + sizeof(SDL_PixelFormat));
	if (s == NULL) {
		SDL_SetError("out of memory");
		return NULL;
	}

	s->format = (SDL_PixelFormat *)(s + 1);
	s->format->BitsPerPixel = (Uint8)depth;
	s->format->BytesPerPixel = (Uint8)(depth / 8);
	s->format->Rmask = Rmask;
	s->format->Gmask = Gmask;
	s->format->Bmask = Bmask;
	s->format->Amask = Amask;
	s->w = width;
	s->h = height;
	s->pitch = pitch;
	s->pixels = pixels;
	s->flags = SDL_PREALLOC;
	s->clip_rect.w = width;
	s->clip_rect.h = height;
	s->refcount = 1;
	return s;
}

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height, int depth,
                                  Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask)
{
	SDL_Surface *s;
	int pitch = ((width * (depth / 8)) + 3) & ~3;

	(void)flags;

	s = SDL_CreateRGBSurfaceFrom(NULL, width, height, depth, pitch, Rmask, Gmask, Bmask, Amask);
	if (s == NULL) return NULL;

	if (pitch * height > 0) {
		s->pixels = sdl_calloc((size_t)pitch * height);
		if (s->pixels == NULL) {
			free(s);
			SDL_SetError("out of memory for a %dx%d surface", width, height);
			return NULL;
		}
	}
	s->flags = 0;
	return s;
}

void SDL_FreeSurface(SDL_Surface *surface)
{
	if (surface == NULL) return;
	if (--surface->refcount > 0) return;
	if (!(surface->flags & SDL_PREALLOC)) {
		heap_caps_free(surface->pixels);
	}
	free(surface);
}

int SDL_LockSurface(SDL_Surface *surface)
{
	if (surface != NULL) surface->locked++;
	return 0;
}

void SDL_UnlockSurface(SDL_Surface *surface)
{
	if (surface != NULL && surface->locked > 0) surface->locked--;
}

/* Intersect r with the surface's clip rectangle; false if nothing is left */
static bool sdl_clip(const SDL_Surface *s, SDL_Rect *r)
{
	int x0 = r->x > s->clip_rect.x ? r->x : s->clip_rect.x;
	int y0 = r->y > s->clip_rect.y ? r->y : s->clip_rect.y;
	int x1 = r->x + r->w;
	int y1 = r->y + r->h;
	int cx1 = s->clip_rect.x + s->clip_rect.w;
	int cy1 = s->clip_rect.y + s->clip_rect.h;

	if (x1 > cx1) x1 = cx1;
	if (y1 > cy1) y1 = cy1;
	r->x = x0;
	r->y = y0;
	r->w = x1 > x0 ? x1 - x0 : 0;
	r->h = y1 > y0 ? y1 - y0 : 0;
	return r->w > 0 && r->h > 0;
}

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
	SDL_Rect r;
	int bpp, x, y;

	if (dst == NULL || dst->pixels == NULL) return SDL_SetError("SDL_FillRect: no surface");

	if (rect != NULL) {
		r = *rect;
	} else {
		r.x = 0;
		r.y = 0;
		r.w = dst->w;
		r.h = dst->h;
	}
	if (!sdl_clip(dst, &r)) return 0;

	bpp = dst->format->BytesPerPixel;
	for (y = r.y; y < r.y + r.h; y++) {
		Uint8 *row = (Uint8 *)dst->pixels + y * dst->pitch + r.x * bpp;
		switch (bpp) {
		case 1:
			memset(row, (int)(color & 0xFF), (size_t)r.w);
			break;
		case 2:
			for (x = 0; x < r.w; x++) ((Uint16 *)row)[x] = (Uint16)color;
			break;
		default:
			for (x = 0; x < r.w; x++) ((Uint32 *)row)[x] = color;
			break;
		}
	}
	return 0;
}

int SDL_UpperBlit(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect)
{
	SDL_Rect s, d;
	int bpp, y;

	if (src == NULL || dst == NULL || src->pixels == NULL || dst->pixels == NULL) {
		return SDL_SetError("SDL_UpperBlit: passed a NULL surface");
	}
	if (src->format->BitsPerPixel != dst->format->BitsPerPixel) {
		return SDL_SetError("SDL_UpperBlit: %d to %d bpp is not supported",
		                    src->format->BitsPerPixel, dst->format->BitsPerPixel);
	}

	if (srcrect != NULL) {
		s = *srcrect;
	} else {
		s.x = 0;
		s.y = 0;
		s.w = src->w;
		s.h = src->h;
	}

	/* Clip the source to its surface (not to its clip rectangle, as in SDL) */
	if (s.x < 0) { s.w += s.x; s.x = 0; }
	if (s.y < 0) { s.h += s.y; s.y = 0; }
	if (s.x + s.w > src->w) s.w = src->w - s.x;
	if (s.y + s.h > src->h) s.h = src->h - s.y;

	d.x = dstrect ? dstrect->x : 0;
	d.y = dstrect ? dstrect->y : 0;
	d.w = s.w;
	d.h = s.h;

	/* Clip the destination, moving the source by the same amount */
	{
		SDL_Rect c = d;
		if (s.w > 0 && s.h > 0 && sdl_clip(dst, &c)) {
			s.x += c.x - d.x;
			s.y += c.y - d.y;
			s.w = c.w;
			s.h = c.h;
			d = c;
		} else {
			d.w = 0;
			d.h = 0;
		}
	}

	if (dstrect != NULL) *dstrect = d;
	if (d.w <= 0 || d.h <= 0) return 0;

	bpp = src->format->BytesPerPixel;
	for (y = 0; y < d.h; y++) {
		memmove((Uint8 *)dst->pixels + (d.y + y) * dst->pitch + d.x * bpp,
		        (const Uint8 *)src->pixels + (s.y + y) * src->pitch + s.x * bpp,
		        (size_t)d.w * bpp);
	}
	return 0;
}

SDL_Palette *SDL_AllocPalette(int ncolors)
{
	SDL_Palette *p;

	if (ncolors < 1) {
		SDL_SetError("SDL_AllocPalette: bad number of colors");
		return NULL;
	}
	p = calloc(1, sizeof(SDL_Palette));
	if (p == NULL) return NULL;
	p->colors = sdl_calloc(sizeof(SDL_Color) * ncolors);
	if (p->colors == NULL) {
		free(p);
		return NULL;
	}
	memset(p->colors, 0xFF, sizeof(SDL_Color) * ncolors);
	p->ncolors = ncolors;
	p->version = 1;
	p->refcount = 1;
	return p;
}

void SDL_FreePalette(SDL_Palette *palette)
{
	if (palette == NULL) return;
	heap_caps_free(palette->colors);
	free(palette);
}

int SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors, int firstcolor, int ncolors)
{
	if (palette == NULL || colors == NULL) return SDL_SetError("SDL_SetPaletteColors: NULL");
	if (firstcolor < 0 || firstcolor >= palette->ncolors) return 0;
	if (firstcolor + ncolors > palette->ncolors) ncolors = palette->ncolors - firstcolor;
	if (colors != palette->colors + firstcolor) {
		memcpy(palette->colors + firstcolor, colors, sizeof(SDL_Color) * ncolors);
	}
	palette->version++;
	return 0;
}

/* Surfaces only borrow palettes; the video driver owns and frees the global one */
int SDL_SetSurfacePalette(SDL_Surface *surface, SDL_Palette *palette)
{
	if (surface == NULL) return SDL_SetError("SDL_SetSurfacePalette: NULL surface");
	surface->format->palette = palette;
	return 0;
}

/* ------------------------------------------------------------------ */
/* Keyboard and events                                                  */
/* ------------------------------------------------------------------ */

#define EVENT_QUEUE_SIZE 64

static SDL_Event s_events[EVENT_QUEUE_SIZE];
static unsigned s_event_head;   /* next to read */
static unsigned s_event_count;
static Uint8 s_keystate[SDL_NUM_SCANCODES];

const Uint8 *SDL_GetKeyboardState(int *numkeys)
{
	if (numkeys != NULL) *numkeys = SDL_NUM_SCANCODES;
	return s_keystate;
}

/* ASCII keycodes <-> scancodes; everything else is SDL_SCANCODE_TO_KEYCODE() */
static const struct { char key; Uint8 scancode; } s_ascii_keys[] = {
	{ '\r', SDL_SCANCODE_RETURN }, { '\033', SDL_SCANCODE_ESCAPE },
	{ '\b', SDL_SCANCODE_BACKSPACE }, { '\t', SDL_SCANCODE_TAB },
	{ ' ', SDL_SCANCODE_SPACE }, { ',', SDL_SCANCODE_COMMA },
	{ '.', SDL_SCANCODE_PERIOD }, { '0', SDL_SCANCODE_0 },
	{ '\177', SDL_SCANCODE_DELETE },
};

SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode key)
{
	size_t i;

	if (key & SDLK_SCANCODE_MASK) {
		key &= ~SDLK_SCANCODE_MASK;
		return (key > 0 && key < SDL_NUM_SCANCODES) ? (SDL_Scancode)key : SDL_SCANCODE_UNKNOWN;
	}
	if (key >= 'a' && key <= 'z') return (SDL_Scancode)(SDL_SCANCODE_A + (key - 'a'));
	if (key >= '1' && key <= '9') return (SDL_Scancode)(SDL_SCANCODE_1 + (key - '1'));
	for (i = 0; i < sizeof(s_ascii_keys) / sizeof(s_ascii_keys[0]); i++) {
		if (s_ascii_keys[i].key == key) return (SDL_Scancode)s_ascii_keys[i].scancode;
	}
	return SDL_SCANCODE_UNKNOWN;
}

SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode scancode)
{
	size_t i;

	if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) return 'a' + (scancode - SDL_SCANCODE_A);
	if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9) return '1' + (scancode - SDL_SCANCODE_1);
	for (i = 0; i < sizeof(s_ascii_keys) / sizeof(s_ascii_keys[0]); i++) {
		if (s_ascii_keys[i].scancode == scancode) return s_ascii_keys[i].key;
	}
	if (scancode <= SDL_SCANCODE_UNKNOWN || scancode >= SDL_NUM_SCANCODES) return SDLK_UNKNOWN;
	return SDL_SCANCODE_TO_KEYCODE(scancode);
}

SDL_Keymod SDL_GetModState(void)
{
	unsigned mod = KMOD_NONE;

	if (s_keystate[SDL_SCANCODE_LSHIFT]) mod |= KMOD_LSHIFT;
	if (s_keystate[SDL_SCANCODE_RSHIFT]) mod |= KMOD_RSHIFT;
	if (s_keystate[SDL_SCANCODE_LCTRL])  mod |= KMOD_LCTRL;
	if (s_keystate[SDL_SCANCODE_RCTRL])  mod |= KMOD_RCTRL;
	if (s_keystate[SDL_SCANCODE_LALT])   mod |= KMOD_LALT;
	if (s_keystate[SDL_SCANCODE_RALT])   mod |= KMOD_RALT;
	return (SDL_Keymod)mod;
}

int SDL_PushEvent(SDL_Event *event)
{
	int ret = 1;

	portENTER_CRITICAL(&s_event_mux);
	if (s_event_count < EVENT_QUEUE_SIZE) {
		s_events[(s_event_head + s_event_count) % EVENT_QUEUE_SIZE] = *event;
		s_event_count++;
	} else {
		ret = 0;  /* queue full: drop, as SDL does */
	}
	portEXIT_CRITICAL(&s_event_mux);
	return ret;
}

void SDL_PumpEvents(void)
{
	SDLPAL_Port_PollInput();
}

int SDL_PollEvent(SDL_Event *event)
{
	SDL_Event ev;
	bool have = false;
	int pass;

	for (pass = 0; pass < 2 && !have; pass++) {
		if (pass == 1) SDL_PumpEvents();
		portENTER_CRITICAL(&s_event_mux);
		if (s_event_count > 0) {
			ev = s_events[s_event_head];
			s_event_head = (s_event_head + 1) % EVENT_QUEUE_SIZE;
			s_event_count--;
			have = true;
		}
		portEXIT_CRITICAL(&s_event_mux);
	}
	if (!have) return 0;

	/* As in SDL, the keyboard state follows the events as they are taken from the queue */
	if (ev.type == SDL_KEYDOWN || ev.type == SDL_KEYUP) {
		s_keystate[ev.key.keysym.scancode] = (ev.type == SDL_KEYDOWN) ? 1 : 0;
		ev.key.keysym.mod = (Uint16)SDL_GetModState();
	}

	if (event != NULL) *event = ev;
	return 1;
}

void SDLPAL_PushKey(uint16_t scancode, bool pressed)
{
	SDL_Event ev;

	if (scancode == SDL_SCANCODE_UNKNOWN || scancode >= SDL_NUM_SCANCODES) return;

	memset(&ev, 0, sizeof(ev));
	ev.key.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
	ev.key.timestamp = SDL_GetTicks();
	ev.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
	ev.key.keysym.scancode = (SDL_Scancode)scancode;
	ev.key.keysym.sym = SDL_GetKeyFromScancode((SDL_Scancode)scancode);
	SDL_PushEvent(&ev);
}

void SDLPAL_PushQuit(void)
{
	SDL_Event ev;

	memset(&ev, 0, sizeof(ev));
	ev.type = SDL_QUIT;
	ev.key.timestamp = SDL_GetTicks();
	SDL_PushEvent(&ev);
}

/* ------------------------------------------------------------------ */
/* Audio                                                               */
/* ------------------------------------------------------------------ */

#define AUDIO_DEVICE_ID 1

static SDL_AudioSpec s_audio_spec;
static volatile bool s_audio_open;
static volatile bool s_audio_paused = true;

int SDL_GetNumAudioDrivers(void)
{
	return 1;
}

const char *SDL_GetAudioDriver(int index)
{
	return index == 0 ? "esp32" : NULL;
}

const char *SDL_GetCurrentAudioDriver(void)
{
	return "esp32";
}

int SDL_GetNumAudioDevices(int iscapture)
{
	return iscapture ? 0 : 1;
}

const char *SDL_GetAudioDeviceName(int index, int iscapture)
{
	return (index == 0 && !iscapture) ? "i2s" : NULL;
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
                                      const SDL_AudioSpec *desired, SDL_AudioSpec *obtained,
                                      int allowed_changes)
{
	SDL_AudioSpec spec;

	(void)device;
	(void)allowed_changes;

	if (iscapture || desired == NULL || desired->callback == NULL) {
		SDL_SetError("SDL_OpenAudioDevice: only playback with a callback is supported");
		return 0;
	}
	if (s_audio_open) {
		SDL_SetError("SDL_OpenAudioDevice: already open");
		return 0;
	}
	if (desired->format != AUDIO_S16SYS || desired->channels < 1 || desired->channels > 2) {
		SDL_SetError("SDL_OpenAudioDevice: need signed 16-bit mono or stereo");
		return 0;
	}

	spec = *desired;
	if (spec.samples == 0) spec.samples = 512;
	spec.silence = 0;
	spec.size = (Uint32)spec.samples * spec.channels * sizeof(int16_t);

	if (!SDLPAL_Port_AudioOpen(spec.freq, spec.channels, spec.samples)) {
		SDL_SetError("no audio output on this board");
		return 0;
	}

	xSemaphoreTakeRecursive(s_audio_lock, portMAX_DELAY);
	s_audio_spec = spec;
	s_audio_paused = true;
	s_audio_open = true;
	xSemaphoreGiveRecursive(s_audio_lock);

	if (obtained != NULL) *obtained = spec;
	ESP_LOGI(TAG, "audio: %d Hz, %d ch, %d frames per block", spec.freq, spec.channels, spec.samples);
	return AUDIO_DEVICE_ID;
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID dev)
{
	if (dev != AUDIO_DEVICE_ID || !s_audio_open) return;

	/* After this no callback is running or will run */
	xSemaphoreTakeRecursive(s_audio_lock, portMAX_DELAY);
	s_audio_open = false;
	s_audio_paused = true;
	xSemaphoreGiveRecursive(s_audio_lock);

	SDLPAL_Port_AudioClose();
}

void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on)
{
	if (dev != AUDIO_DEVICE_ID || !s_audio_open) return;
	s_audio_paused = pause_on != 0;
	SDLPAL_Port_AudioPause(pause_on != 0);
}

void SDL_LockAudioDevice(SDL_AudioDeviceID dev)
{
	(void)dev;
	if (s_audio_lock != NULL) xSemaphoreTakeRecursive(s_audio_lock, portMAX_DELAY);
}

void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev)
{
	(void)dev;
	if (s_audio_lock != NULL) xSemaphoreGiveRecursive(s_audio_lock);
}

void SDLPAL_AudioRender(int16_t *buf, int frames)
{
	int channels;

	if (buf == NULL || frames <= 0) return;

	if (s_audio_lock == NULL || !s_audio_open || s_audio_paused) {
		/* channels as last opened (the board only calls this after SDLPAL_Port_AudioOpen()) */
		memset(buf, 0, (size_t)frames * (s_audio_spec.channels ? s_audio_spec.channels : 1) * sizeof(int16_t));
		return;
	}

	xSemaphoreTakeRecursive(s_audio_lock, portMAX_DELAY);
	channels = s_audio_spec.channels;
	while (frames > 0) {
		int n = frames > s_audio_spec.samples ? s_audio_spec.samples : frames;
		int len = n * channels * (int)sizeof(int16_t);

		if (s_audio_open && !s_audio_paused) {
			s_audio_spec.callback(s_audio_spec.userdata, (Uint8 *)buf, len);
		} else {
			memset(buf, 0, (size_t)len);
		}
		buf += n * channels;
		frames -= n;
	}
	xSemaphoreGiveRecursive(s_audio_lock);
}
