/*
 * SDL port: the "video card". The Build engine draws 8-bit pixels into its
 * own buffer; setvisualpage() (sdl/ves2_sdl.h) hands each finished frame to
 * vid_present(), which converts it with the current VGA palette (6 bits per
 * component, as the DAC) and shows it. Every mode is displayed at a 4:3
 * aspect ratio, as on the monitors of 1996 (320x200 is stretched like mode 13h
 * on a CRT). With -hidden (or DUKE3D_HIDDEN=1) no window is created at all;
 * frames are still kept for vid_writepng().
 */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "vid.h"
#include "sys_sdl.h"

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static int texw, texh;
static int hidden = -1, fullscreen, grab = 1, novsync;

static unsigned char pal6[256 * 4];      /* as given by VBE_setPalette: B, G, R, 0 */
static uint32_t pal32[256];              /* ARGB8888 */
static unsigned char palrgb[256 * 3];
static int paldirty;

static unsigned char *frame;             /* last presented frame */
static unsigned char framepal[256 * 3];
static int framew, frameh;
static unsigned int framecount;
static Uint32 lastpresent;

extern void agent_frame(void);

/* the game waits for a key without drawing (e.g. GAME.C:showtwoscreens): agent
   commands still run, from the event loop, when no frame came for 50 ms */
void vid_idle(void)
{
	static int inidle;
	if (inidle || SDL_GetTicks() - lastpresent < 50) return;
	inidle = 1;
	agent_frame();
	inidle = 0;
	lastpresent = SDL_GetTicks();
}

static const int modes[][2] = {
	{ 320, 200 }, { 320, 240 }, { 320, 400 }, { 360, 200 }, { 640, 350 }, { 640, 400 },
	{ 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1152, 864 }, { 1280, 1024 }, { 1600, 1200 },
};
#define NUMMODES ((int)(sizeof(modes) / sizeof(modes[0])))

int vid_modecount(void) { return NUMMODES; }
void vid_mode(int i, int *x, int *y) { *x = modes[i][0]; *y = modes[i][1]; }

int vid_hidden(void)
{
	if (hidden < 0)
	{
		const char *e = getenv("DUKE3D_HIDDEN");
		hidden = sys_checkparm("hidden") || (e && *e && *e != '0');
		novsync = sys_checkparm("novsync") != 0;
		fullscreen = sys_checkparm("fullscreen") != 0;
	}
	return hidden;
}

unsigned int vid_framecount(void) { return framecount; }

static void make_window(int x, int y)
{
	int ww = 960, wh = 720;
	const char *wsize = sys_parmvalue("window");
	if (wsize) sscanf(wsize, "%dx%d", &ww, &wh);
	else
	{
		/* 4:3 window, at least 3x320 wide, at least the mode's width */
		int w = x < 960 ? 960 : x;
		ww = w; wh = w * 3 / 4;
	}
	win = SDL_CreateWindow("Duke Nukem 3D", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww, wh,
	                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
	                       (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
	if (!win) { fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError()); exit(1); }
	ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | (novsync ? 0 : SDL_RENDERER_PRESENTVSYNC));
	if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
	if (!ren) { fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError()); exit(1); }
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
	vid_grabmouse(1);
}

int vid_setmode(int x, int y)
{
	int i, ok = 0;
	for (i = 0; i < NUMMODES; i++) if (modes[i][0] == x && modes[i][1] == y) ok = 1;
	if (!ok) return -1;
	free(frame);
	frame = (unsigned char *)calloc((size_t)x * y, 1);
	framew = x; frameh = y;
	if (vid_hidden()) return 0;
	if (!win) make_window(x, y);
	if (tex && (texw != x || texh != y)) { SDL_DestroyTexture(tex); tex = NULL; }
	if (!tex)
	{
		tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, x, y);
		texw = x; texh = y;
	}
	return 0;
}

void vid_setvmode(int mode) { (void)mode; }

static void update_pal32(void)
{
	int i;
	for (i = 0; i < 256; i++)
	{
		unsigned b = pal6[i * 4 + 0] & 63, g = pal6[i * 4 + 1] & 63, r = pal6[i * 4 + 2] & 63;
		r = (r << 2) | (r >> 4); g = (g << 2) | (g >> 4); b = (b << 2) | (b >> 4);
		palrgb[i * 3 + 0] = (unsigned char)r; palrgb[i * 3 + 1] = (unsigned char)g; palrgb[i * 3 + 2] = (unsigned char)b;
		pal32[i] = 0xff000000u | (r << 16) | (g << 8) | b;
	}
	paldirty = 0;
}

void vid_setpalette(int start, int num, const unsigned char *bgrx6)
{
	if (start < 0 || start + num > 256) return;
	memcpy(&pal6[start * 4], bgrx6, (size_t)num * 4);
	paldirty = 1;
}

void vid_getpalette(int start, int num, unsigned char *bgrx6)
{
	if (start < 0 || start + num > 256) return;
	memcpy(bgrx6, &pal6[start * 4], (size_t)num * 4);
}

static void show(void)
{
	void *pixels;
	int pitch, x, y;
	SDL_Rect dst;
	int ow, oh;

	if (!win || !tex || !frame) return;
	if (SDL_LockTexture(tex, NULL, &pixels, &pitch) == 0)
	{
		for (y = 0; y < frameh; y++)
		{
			uint32_t *d = (uint32_t *)((char *)pixels + (size_t)y * pitch);
			const unsigned char *s = frame + (size_t)y * framew;
			for (x = 0; x < framew; x++) d[x] = pal32[s[x]];
		}
		SDL_UnlockTexture(tex);
	}
	SDL_GetRendererOutputSize(ren, &ow, &oh);
	if (ow * 3 > oh * 4) { dst.h = oh; dst.w = oh * 4 / 3; }
	else { dst.w = ow; dst.h = ow * 3 / 4; }
	dst.x = (ow - dst.w) / 2; dst.y = (oh - dst.h) / 2;
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
	SDL_RenderClear(ren);
	SDL_RenderCopy(ren, tex, NULL, &dst);
	SDL_RenderPresent(ren);
}

void vid_present(unsigned char *buf, int x, int y, int pitch)
{
	int j;
	if (!frame || x != framew || y != frameh) return;
	if (paldirty) update_pal32();
	for (j = 0; j < y; j++) memcpy(frame + (size_t)j * x, buf + (size_t)j * pitch, (size_t)x);
	memcpy(framepal, palrgb, sizeof(framepal));
	framecount++;
	lastpresent = SDL_GetTicks();
	show();
	sys_pumpevents();
	agent_frame();
}

void vid_refresh(void)
{
	if (!paldirty) return;
	update_pal32();
	memcpy(framepal, palrgb, sizeof(framepal));
	show();
}

	/* VGA vertical retrace: 70 Hz in the 320x200 and VESA modes of the time */
void sdlport_limitrate(void)
{
	static uint64_t last;
	uint64_t f = SDL_GetPerformanceFrequency(), period = f * 1000 / 70086, t = SDL_GetPerformanceCounter();
	if (last == 0 || t - last > period * 4) last = t;
	last += period;
	while ((t = SDL_GetPerformanceCounter()) < last)
	{
		uint64_t ms = (last - t) * 1000 / f;
		SDL_Delay(ms > 1 ? (Uint32)(ms - 1) : 0);
		if (ms <= 1) break;
	}
	vid_refresh();
	sys_pumpevents();
}

void vid_togglefullscreen(void)
{
	if (!win) return;
	fullscreen = !fullscreen;
	SDL_SetWindowFullscreen(win, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

void vid_grabmouse(int on)
{
	grab = on;
	if (!win) return;
	SDL_SetRelativeMouseMode((on && !sys_checkparm("nomouse")) ? SDL_TRUE : SDL_FALSE);
}

void vid_shutdown(void)
{
	if (tex) SDL_DestroyTexture(tex);
	if (ren) SDL_DestroyRenderer(ren);
	if (win) SDL_DestroyWindow(win);
	tex = NULL; ren = NULL; win = NULL;
}

int vid_lastframe(const unsigned char **pixels, int *w, int *h, const unsigned char **rgbpal)
{
	if (!frame || !framecount) return 0;
	*pixels = frame; *w = framew; *h = frameh; *rgbpal = framepal;
	return 1;
}

/* ---- PNG without zlib: stored (uncompressed) deflate blocks ---------------- */

static uint32_t crctab[256];
static uint32_t crc32_update(uint32_t c, const unsigned char *p, size_t n)
{
	if (!crctab[1])
	{
		uint32_t i, k, v;
		for (i = 0; i < 256; i++) { v = i; for (k = 0; k < 8; k++) v = (v & 1) ? 0xedb88320u ^ (v >> 1) : v >> 1; crctab[i] = v; }
	}
	while (n--) c = crctab[(c ^ *p++) & 255] ^ (c >> 8);
	return c;
}

static void put32(unsigned char *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

static void chunk(FILE *f, const char *type, const unsigned char *data, uint32_t len)
{
	unsigned char b[8];
	uint32_t c;
	put32(b, len); memcpy(b + 4, type, 4);
	fwrite(b, 1, 8, f);
	if (len) fwrite(data, 1, len, f);
	c = crc32_update(0xffffffffu, (const unsigned char *)type, 4);
	c = crc32_update(c, data, len) ^ 0xffffffffu;
	put32(b, c);
	fwrite(b, 1, 4, f);
}

int vid_writepng(const char *filename)
{
	FILE *f;
	unsigned char hdr[13], *raw, *z;
	size_t rawlen, zlen, i, o, nblocks;
	uint32_t a = 1, b = 0;
	int y, x;

	if (!frame || !framecount) return -1;
	rawlen = (size_t)frameh * (1 + (size_t)framew * 3);
	raw = (unsigned char *)malloc(rawlen);
	for (y = 0, o = 0; y < frameh; y++)
	{
		raw[o++] = 0;
		for (x = 0; x < framew; x++)
		{
			const unsigned char *c = &framepal[frame[(size_t)y * framew + x] * 3];
			raw[o++] = c[0]; raw[o++] = c[1]; raw[o++] = c[2];
		}
	}
	nblocks = (rawlen + 65534) / 65535;
	zlen = 2 + rawlen + nblocks * 5 + 4;
	z = (unsigned char *)malloc(zlen);
	o = 0;
	z[o++] = 0x78; z[o++] = 0x01;
	for (i = 0; i < rawlen; i += 65535)
	{
		size_t n = rawlen - i < 65535 ? rawlen - i : 65535;
		z[o++] = (i + n >= rawlen) ? 1 : 0;
		z[o++] = n & 255; z[o++] = (n >> 8) & 255;
		z[o++] = ~n & 255; z[o++] = (~n >> 8) & 255;
		memcpy(z + o, raw + i, n); o += n;
	}
	for (i = 0; i < rawlen; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
	put32(z + o, (b << 16) | a); o += 4;

	f = fopen(filename, "wb");
	if (!f) { free(raw); free(z); return -1; }
	fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
	put32(hdr, (uint32_t)framew); put32(hdr + 4, (uint32_t)frameh);
	hdr[8] = 8; hdr[9] = 2; hdr[10] = 0; hdr[11] = 0; hdr[12] = 0;
	chunk(f, "IHDR", hdr, 13);
	chunk(f, "IDAT", z, (uint32_t)o);
	chunk(f, "IEND", NULL, 0);
	fclose(f);
	free(raw); free(z);
	return 0;
}
