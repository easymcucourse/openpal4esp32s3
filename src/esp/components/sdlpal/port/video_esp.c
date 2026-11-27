/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Copyright (c) 2009-2011, Wei Mingzhi <whistler_wmz@users.sf.net>.
 * Copyright (c) 2011-2026, SDLPAL development team.
 * Copyright (C) 2026 openpal4esp32s3 contributors
 */

/**
 * @file video_esp.c
 * SDLPAL video driver for ESP32-S3: implements video.h in place of the
 * upstream video.c (which needs an SDL renderer, OpenGL or SDL_GPU).
 *
 * gpScreen and gpScreenBak stay 8bpp surfaces in PSRAM, exactly as upstream.
 * Instead of blitting to a 32-bit gpScreenReal and a texture, updated areas are
 * handed to the board as 8bpp rectangles plus an RGB565 palette
 * (SDLPAL_Port_DrawRect / SDLPAL_Port_Present); the LCD driver converts them.
 *
 * The screen effects (shake, switch, fade) follow upstream video.c.
 */

#include "main.h"
#include "sdlpal_port.h"

#define SCREEN_W SDLPAL_SCREEN_WIDTH
#define SCREEN_H SDLPAL_SCREEN_HEIGHT

SDL_Surface *gpScreen = NULL;
SDL_Surface *gpScreenBak = NULL;

/* util.c passes it to SDL_ShowMessageBox(); there is no window */
SDL_Window *gpWindow = NULL;

volatile BOOL g_bRenderPaused = FALSE;
volatile BOOL g_bAppInBackground = FALSE;

static SDL_Palette *gpPalette = NULL;

/* RGB565, byte-swapped for SPI panels (big-endian on the wire) */
static uint16_t s_pal565[256];

static WORD g_wShakeTime = 0;
static WORD g_wShakeLevel = 0;

static void VIDEO_UpdatePal565(const SDL_Color *colors)
{
	int i;

	for (i = 0; i < 256; i++) {
		uint16_t c = (uint16_t)(((colors[i].r & 0xF8) << 8) | ((colors[i].g & 0xFC) << 3) | (colors[i].b >> 3));
		s_pal565[i] = (uint16_t)((c >> 8) | (c << 8));
	}
}

static void VIDEO_DrawSurfaceRect(SDL_Surface *src, int sx, int sy, int dx, int dy, int w, int h)
{
	if (w <= 0 || h <= 0) return;
	SDLPAL_Port_DrawRect((const uint8_t *)src->pixels + sy * src->pitch + sx, src->pitch, dx, dy, w, h, s_pal565);
}

static void VIDEO_DrawBlack(int y, int h)
{
	if (h <= 0) return;
	SDLPAL_Port_DrawRect(NULL, 0, 0, y, SCREEN_W, h, s_pal565);
}

/* One frame of the screen shake (upstream VIDEO_UpdateScreen) */
static void VIDEO_DrawShaken(SDL_Surface *src)
{
	int level = g_wShakeLevel > SCREEN_H ? SCREEN_H : g_wShakeLevel;

	if (g_wShakeTime & 1) {
		VIDEO_DrawSurfaceRect(src, 0, level, 0, 0, SCREEN_W, SCREEN_H - level);
		VIDEO_DrawBlack(SCREEN_H - level, level);
	} else {
		VIDEO_DrawSurfaceRect(src, 0, 0, 0, level, SCREEN_W, SCREEN_H - level);
		VIDEO_DrawBlack(0, level);
	}
	g_wShakeTime--;
}

INT
VIDEO_Startup(
	VOID
)
{
	gpScreen = SDL_CreateRGBSurface(SDL_SWSURFACE, SCREEN_W, SCREEN_H, 8, 0, 0, 0, 0);
	gpScreenBak = SDL_CreateRGBSurface(SDL_SWSURFACE, SCREEN_W, SCREEN_H, 8, 0, 0, 0, 0);
	gpPalette = SDL_AllocPalette(256);

	if (gpScreen == NULL || gpScreenBak == NULL || gpPalette == NULL) {
		VIDEO_Shutdown();
		return -2;
	}

	SDL_SetSurfacePalette(gpScreen, gpPalette);
	SDL_SetSurfacePalette(gpScreenBak, gpPalette);
	memset(s_pal565, 0, sizeof(s_pal565));
	return 0;
}

VOID
VIDEO_Shutdown(
	VOID
)
{
	SDL_FreeSurface(gpScreen);
	gpScreen = NULL;
	SDL_FreeSurface(gpScreenBak);
	gpScreenBak = NULL;
	SDL_FreePalette(gpPalette);
	gpPalette = NULL;
}

VOID
VIDEO_UpdateScreen(
	const SDL_Rect *lpRect
)
{
	if (g_bRenderPaused || gpScreen == NULL) return;

	if (lpRect != NULL) {
		SDL_Rect r = *lpRect;

		if (r.x < 0) { r.w += r.x; r.x = 0; }
		if (r.y < 0) { r.h += r.y; r.y = 0; }
		if (r.x + r.w > SCREEN_W) r.w = SCREEN_W - r.x;
		if (r.y + r.h > SCREEN_H) r.h = SCREEN_H - r.y;
		VIDEO_DrawSurfaceRect(gpScreen, r.x, r.y, r.x, r.y, r.w, r.h);
	} else if (g_wShakeTime != 0) {
		VIDEO_DrawShaken(gpScreen);
	} else {
		VIDEO_DrawSurfaceRect(gpScreen, 0, 0, 0, 0, SCREEN_W, SCREEN_H);
	}

	SDLPAL_Port_Present();
}

VOID
VIDEO_SetPalette(
	SDL_Color rgPalette[256]
)
{
	SDL_Rect rect = { 0, 0, SCREEN_W, SCREEN_H };

	SDL_SetPaletteColors(gpPalette, rgPalette, 0, 256);
	VIDEO_UpdatePal565(gpPalette->colors);
	VIDEO_UpdateScreen(&rect);
}

BOOL
VIDEO_SetPaletteFade(
	INT              iMode,
	const SDL_Color *rgPalette,
	const SDL_Color *rgPaletteTo,
	INT              iStep,
	BYTE             bColor
)
{
	/* No backend that fades by itself: palette.c computes each step */
	(void)iMode;
	(void)rgPalette;
	(void)rgPaletteTo;
	(void)iStep;
	(void)bColor;
	return FALSE;
}

SDL_Color *
VIDEO_GetPalette(
	VOID
)
{
	return gpPalette->colors;
}

VOID
VIDEO_Blit(
	SDL_Surface    *lpSrc,
	const SDL_Rect *lpSrcRect,
	SDL_Surface    *lpDst,
	const SDL_Rect *lpDstRect
)
{
	SDL_Rect dstrect;

	if (lpDstRect != NULL) dstrect = *lpDstRect;
	SDL_BlitSurface(lpSrc, lpSrcRect, lpDst, (lpDstRect != NULL) ? &dstrect : NULL);
}

VOID
VIDEO_FillRect(
	SDL_Surface    *lpDst,
	const SDL_Rect *lpRect,
	BYTE            bColor
)
{
	SDL_FillRect(lpDst, lpRect, bColor);
}

VOID
VIDEO_CrossFadeStep(
	SDL_Surface *lpFrom,
	SDL_Surface *lpTo,
	INT          iPhase,
	BOOL         fStep
)
{
	int  k;
	BYTE a, b;

	for (k = iPhase; k < lpTo->pitch * lpTo->h; k += 6) {
		a = ((LPBYTE)(lpFrom->pixels))[k];
		b = ((LPBYTE)(lpTo->pixels))[k];

		if (fStep) {
			if ((a & 0x0F) > (b & 0x0F)) {
				b++;
			} else if ((a & 0x0F) < (b & 0x0F)) {
				b--;
			}
		}

		((LPBYTE)(lpTo->pixels))[k] = ((a & 0xF0) | (b & 0x0F));
	}
}

VOID
VIDEO_FreeSurface(
	SDL_Surface *lpSurface
)
{
	SDL_FreeSurface(lpSurface);
}

VOID
VIDEO_Resize(
	INT w,
	INT h
)
{
	(void)w;
	(void)h;
}

VOID
VIDEO_ToggleFullscreen(
	VOID
)
{
}

VOID
VIDEO_ChangeDepth(
	INT bpp
)
{
	(void)bpp;
}

VOID
VIDEO_SaveScreenshot(
	VOID
)
{
	/* M5: write gpScreen as an 8bpp BMP to the save directory */
}

VOID
VIDEO_ShakeScreen(
	WORD wShakeTime,
	WORD wShakeLevel
)
{
	g_wShakeTime = wShakeTime;
	g_wShakeLevel = wShakeLevel;
}

VOID
VIDEO_SwitchScreen(
	WORD wSpeed
)
{
	int       i, j;
	const int rgIndex[6] = { 0, 3, 1, 5, 2, 4 };

	wSpeed++;
	wSpeed *= 10;

	for (i = 0; i < 6; i++) {
		for (j = rgIndex[i]; j < gpScreen->pitch * gpScreen->h; j += 6) {
			((LPBYTE)(gpScreenBak->pixels))[j] = ((LPBYTE)(gpScreen->pixels))[j];
		}

		VIDEO_DrawSurfaceRect(gpScreenBak, 0, 0, 0, 0, SCREEN_W, SCREEN_H);
		SDLPAL_Port_Present();

		UTIL_Delay(wSpeed);
	}
}

VOID
VIDEO_FadeScreen(
	WORD wSpeed
)
{
	int       i, j;
	DWORD     time;
	const int rgIndex[6] = { 0, 3, 1, 5, 2, 4 };

	time = SDL_GetTicks();

	wSpeed++;
	wSpeed *= 10;

	for (i = 0; i < 12; i++) {
		for (j = 0; j < 6; j++) {
			PAL_ProcessEvent();
			while (!SDL_TICKS_PASSED(SDL_GetTicks(), time)) {
				PAL_ProcessEvent();
				SDL_Delay(5);
			}
			time = SDL_GetTicks() + wSpeed;

			/* Blend the 2 buffers into the backup buffer and show it */
			VIDEO_CrossFadeStep(gpScreen, gpScreenBak, rgIndex[j], i > 0);

			if (g_wShakeTime != 0) {
				VIDEO_DrawShaken(gpScreenBak);
			} else {
				VIDEO_DrawSurfaceRect(gpScreenBak, 0, 0, 0, 0, SCREEN_W, SCREEN_H);
			}
			SDLPAL_Port_Present();
		}
	}

	/* Draw the result buffer to the screen as the final step */
	VIDEO_UpdateScreen(NULL);
}

const char *
VIDEO_GetGPUDriverName(
	VOID
)
{
	return NULL;
}

void
VIDEO_SetWindowTitle(
	const char *pszTitle
)
{
	UTIL_LogOutput(LOGLEVEL_INFO, "%s\n", pszTitle);
}

SDL_Surface *
VIDEO_CreateCompatibleSurface(
	SDL_Surface *pSource
)
{
	return VIDEO_CreateCompatibleSizedSurface(pSource, NULL);
}

SDL_Surface *
VIDEO_CreateCompatibleSizedSurface(
	SDL_Surface    *pSource,
	const SDL_Rect *pSize
)
{
	SDL_Surface *dest = SDL_CreateRGBSurface(pSource->flags,
		pSize ? pSize->w : pSource->w,
		pSize ? pSize->h : pSource->h,
		pSource->format->BitsPerPixel,
		pSource->format->Rmask, pSource->format->Gmask,
		pSource->format->Bmask, pSource->format->Amask);

	if (dest) {
		VIDEO_UpdateSurfacePalette(dest);
	}
	return dest;
}

SDL_Surface *
VIDEO_DuplicateSurface(
	SDL_Surface    *pSource,
	const SDL_Rect *pRect
)
{
	SDL_Surface *dest = VIDEO_CreateCompatibleSizedSurface(pSource, pRect);

	if (dest) {
		VIDEO_CopySurface(pSource, pRect, dest, NULL);
	}
	return dest;
}

void
VIDEO_UpdateSurfacePalette(
	SDL_Surface *pSurface
)
{
	SDL_SetSurfacePalette(pSurface, gpPalette);
}

VOID
VIDEO_DrawSurfaceToScreen(
	SDL_Surface *pSurface
)
{
	if (g_bRenderPaused || g_bAppInBackground || pSurface == NULL) return;

	/* Only 8bpp pictures can be shown; the 16bpp AVI path is not built */
	if (pSurface->format->BitsPerPixel != 8) return;

	VIDEO_DrawSurfaceRect(pSurface, 0, 0, 0, 0,
	                      pSurface->w < SCREEN_W ? pSurface->w : SCREEN_W,
	                      pSurface->h < SCREEN_H ? pSurface->h : SCREEN_H);
	SDLPAL_Port_Present();
}

VOID
VIDEO_RenderCopy(
	VOID
)
{
	SDLPAL_Port_Present();
}

VOID
VIDEO_SetupTouchArea(
	int window_w,
	int window_h,
	int draw_w,
	int draw_h
)
{
	(void)window_w;
	(void)window_h;
	(void)draw_w;
	(void)draw_h;
}
