/*
 * SDL port: C versions of the Watcom "#pragma aux" inline assembly in
 * SRC/PRAGMAS.H and source/PRAGMAS.H (Build engine fixed-point math, memory
 * fills/copies, VGA port and timer access).
 *
 * Each function computes exactly what the x86 instructions did with 32-bit
 * registers: products are formed in 64 bits ("imul" -> edx:eax), shifted
 * ("shrd") and truncated to 32 bits; "idiv" divides the 64-bit value.
 * Arguments that carry addresses are intptr_t (on DOS they were 32-bit longs).
 * Port I/O and the 1 MHz PIT timer have no meaning here and do nothing.
 *
 * Included by PRAGMAS.H when not compiling with Watcom C; `long` is the 32-bit
 * int of sdl/compat.h at that point, so this file uses int32_t/int64_t.
 */
#ifndef SDLPORT_PRAGMAS_C_H
#define SDLPORT_PRAGMAS_C_H

#include <stdint.h>

#define PRAGMA_INLINE static inline __attribute__((unused))

static int32_t dmval;

PRAGMA_INLINE int32_t sqr(int32_t a) { return (int32_t)((uint32_t)a * (uint32_t)a); }
PRAGMA_INLINE int32_t scale(int32_t a, int32_t b, int32_t c)
	{ return (int32_t)(((int64_t)a * b) / c); }

PRAGMA_INLINE int32_t mulscale(int32_t a, int32_t b, int32_t c)
	{ return (int32_t)(((int64_t)a * b) >> (c & 31)); }
PRAGMA_INLINE int32_t dmulscale(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e)
	{ return (int32_t)(((int64_t)a * b + (int64_t)c * d) >> (e & 31)); }
PRAGMA_INLINE int32_t divscale(int32_t a, int32_t b, int32_t c)
	{ return (int32_t)(((int64_t)a << (c & 31)) / b); }

#define SDLPORT_MULSCALE(s) \
	PRAGMA_INLINE int32_t mulscale##s(int32_t a, int32_t b) \
		{ return (int32_t)(((int64_t)a * b) >> s); } \
	PRAGMA_INLINE int32_t dmulscale##s(int32_t a, int32_t b, int32_t c, int32_t d) \
		{ return (int32_t)(((int64_t)a * b + (int64_t)c * d) >> s); } \
	PRAGMA_INLINE int32_t tmulscale##s(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f) \
		{ return (int32_t)(((int64_t)a * b + (int64_t)c * d + (int64_t)e * f) >> s); } \
	PRAGMA_INLINE int32_t divscale##s(int32_t a, int32_t b) \
		{ return (int32_t)(((int64_t)a << s) / b); }

SDLPORT_MULSCALE(1)  SDLPORT_MULSCALE(2)  SDLPORT_MULSCALE(3)  SDLPORT_MULSCALE(4)
SDLPORT_MULSCALE(5)  SDLPORT_MULSCALE(6)  SDLPORT_MULSCALE(7)  SDLPORT_MULSCALE(8)
SDLPORT_MULSCALE(9)  SDLPORT_MULSCALE(10) SDLPORT_MULSCALE(11) SDLPORT_MULSCALE(12)
SDLPORT_MULSCALE(13) SDLPORT_MULSCALE(14) SDLPORT_MULSCALE(15) SDLPORT_MULSCALE(16)
SDLPORT_MULSCALE(17) SDLPORT_MULSCALE(18) SDLPORT_MULSCALE(19) SDLPORT_MULSCALE(20)
SDLPORT_MULSCALE(21) SDLPORT_MULSCALE(22) SDLPORT_MULSCALE(23) SDLPORT_MULSCALE(24)
SDLPORT_MULSCALE(25) SDLPORT_MULSCALE(26) SDLPORT_MULSCALE(27) SDLPORT_MULSCALE(28)
SDLPORT_MULSCALE(29) SDLPORT_MULSCALE(30) SDLPORT_MULSCALE(31) SDLPORT_MULSCALE(32)
#undef SDLPORT_MULSCALE

	/* mulscale with saturation: 0x7fffffff / 0x80000000 if the result does not fit */
PRAGMA_INLINE int32_t boundmulscale(int32_t a, int32_t b, int32_t c)
{
	int64_t p = ((int64_t)a * b) >> (c & 31);
	if (p > 0x7fffffffLL || p < -0x80000000LL)
		return (int32_t)(((uint32_t)(((int64_t)a * b) >> 63)) ^ 0x7fffffffU);
	return (int32_t)p;
}

	/* Mouse through int 33h: the Build editor only. Duke uses the MACT mouse. */
PRAGMA_INLINE int32_t setupmouse(void) { return 0; }
PRAGMA_INLINE void readmousexy(short *x, short *y) { *x = 0; *y = 0; }
PRAGMA_INLINE void readmousebstatus(short *b) { *b = 0; }

PRAGMA_INLINE int32_t readpixel(intptr_t p) { return *(uint8_t *)p; }
PRAGMA_INLINE void drawpixel(intptr_t p, int32_t c) { *(uint8_t *)p = (uint8_t)c; }
PRAGMA_INLINE void drawpixels(intptr_t p, int32_t c) { *(uint16_t *)p = (uint16_t)c; }
PRAGMA_INLINE void drawpixelses(intptr_t p, int32_t c) { *(uint32_t *)p = (uint32_t)c; }

	/* rep stosd */
PRAGMA_INLINE void clearbuf(intptr_t d, int32_t c, int32_t a)
{
	uint32_t *p = (uint32_t *)d;
	while (c-- > 0) *p++ = (uint32_t)a;
}

	/* stosb/stosw/stosd in the order of the asm: which byte of the 32-bit
	   pattern lands where depends on the alignment of the destination. */
PRAGMA_INLINE void clearbufbyte(intptr_t d, int32_t c, int32_t a)
{
	uint8_t *p = (uint8_t *)d;
	uint32_t v = (uint32_t)a;
	uint32_t n = (uint32_t)c;
	if (n < 4)
	{
		if (n & 1) *p++ = (uint8_t)v;
		for (n >>= 1; n > 0; n--) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p += 2; }
		return;
	}
	if ((intptr_t)p & 1) { *p++ = (uint8_t)v; n--; }
	if ((intptr_t)p & 2) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p += 2; n -= 2; }
	{
		uint32_t k = n >> 2;
		for (; k > 0; k--) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); p += 4; }
	}
	if (n & 2) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p += 2; }
	if (n & 1) *p = (uint8_t)v;
}

	/* rep movsd / movsb: forward copies (also when the buffers overlap) */
PRAGMA_INLINE void copybuf(intptr_t s, intptr_t d, int32_t c)
{
	const uint32_t *src = (const uint32_t *)s;
	uint32_t *dst = (uint32_t *)d;
	while (c-- > 0) *dst++ = *src++;
}
PRAGMA_INLINE void copybufbyte(intptr_t s, intptr_t d, int32_t c)
{
	const uint8_t *src = (const uint8_t *)s;
	uint8_t *dst = (uint8_t *)d;
	while (c-- > 0) *dst++ = *src++;
}
	/* source runs backwards, destination forwards */
PRAGMA_INLINE void copybufreverse(intptr_t s, intptr_t d, int32_t c)
{
	const uint8_t *src = (const uint8_t *)s;
	uint8_t *dst = (uint8_t *)d;
	while (c-- > 0) *dst++ = *src--;
}

PRAGMA_INLINE void qinterpolatedown16(intptr_t bufptr, int32_t num, int32_t val, int32_t add)
{
	int32_t *p = (int32_t *)bufptr;
	for (; num > 0; num--) { *p++ = val >> 16; val += add; }
}
PRAGMA_INLINE void qinterpolatedown16short(intptr_t bufptr, int32_t num, int32_t val, int32_t add)
{
	short *p = (short *)bufptr;
	for (; num > 0; num--) { *p++ = (short)(val >> 16); val += add; }
}

	/* 16-color (EGA/VGA planar) modes: the Build editor only */
PRAGMA_INLINE void setcolor16(int32_t c) { (void)c; }
PRAGMA_INLINE void vlin16first(intptr_t p, int32_t c) { (void)p; (void)c; }
PRAGMA_INLINE void vlin16(intptr_t p, int32_t c) { (void)p; (void)c; }
PRAGMA_INLINE void drawpixel16(int32_t p) { (void)p; }
PRAGMA_INLINE void fillscreen16(int32_t p, int32_t c, int32_t n) { (void)p; (void)c; (void)n; }

PRAGMA_INLINE void koutp(int32_t port, int32_t v) { (void)port; (void)v; }
PRAGMA_INLINE void koutpw(int32_t port, int32_t v) { (void)port; (void)v; }
PRAGMA_INLINE int32_t kinp(int32_t port) { (void)port; return 0; }

PRAGMA_INLINE int32_t mul3(int32_t a) { return (int32_t)((uint32_t)a * 3U); }
PRAGMA_INLINE int32_t mul5(int32_t a) { return (int32_t)((uint32_t)a * 5U); }
PRAGMA_INLINE int32_t mul9(int32_t a) { return (int32_t)((uint32_t)a * 9U); }

	/* unsigned "div": returns quotient, dmval = remainder (divmod), or the other way round */
PRAGMA_INLINE int32_t divmod(int32_t a, int32_t b)
	{ dmval = (int32_t)((uint32_t)a % (uint32_t)b); return (int32_t)((uint32_t)a / (uint32_t)b); }
PRAGMA_INLINE int32_t moddiv(int32_t a, int32_t b)
	{ dmval = (int32_t)((uint32_t)a / (uint32_t)b); return (int32_t)((uint32_t)a % (uint32_t)b); }

PRAGMA_INLINE int32_t klabs(int32_t a) { return (int32_t)((a < 0) ? -(uint32_t)a : (uint32_t)a); }
PRAGMA_INLINE int32_t ksgn(int32_t b) { return (b > 0) - (b < 0); }

PRAGMA_INLINE int32_t umin(int32_t a, int32_t b) { return ((uint32_t)a < (uint32_t)b) ? a : b; }
PRAGMA_INLINE int32_t umax(int32_t a, int32_t b) { return ((uint32_t)a < (uint32_t)b) ? b : a; }
PRAGMA_INLINE int32_t kmin(int32_t a, int32_t b) { return (a < b) ? a : b; }
PRAGMA_INLINE int32_t kmax(int32_t a, int32_t b) { return (a > b) ? a : b; }

	/* waits for the VGA vertical retrace (70 Hz); sdl/vid.c also shows the
	   palette set since the last frame, as the DAC did */
void sdlport_limitrate(void);
PRAGMA_INLINE void limitrate(void) { sdlport_limitrate(); }
PRAGMA_INLINE int32_t readtimer(void) { return 0; }

	/* red/blue stereo and chained 320x200 blits: modes not offered by this port */
PRAGMA_INLINE void redblueblit(intptr_t b1, intptr_t b2, int32_t n) { (void)b1; (void)b2; (void)n; }
PRAGMA_INLINE void chainblit(intptr_t s, intptr_t d, int32_t c) { (void)s; (void)d; (void)c; }

PRAGMA_INLINE void swapchar(intptr_t a, intptr_t b)
	{ uint8_t t = *(uint8_t *)b; *(uint8_t *)b = *(uint8_t *)a; *(uint8_t *)a = t; }
PRAGMA_INLINE void swapshort(intptr_t a, intptr_t b)
	{ uint16_t t = *(uint16_t *)b; *(uint16_t *)b = *(uint16_t *)a; *(uint16_t *)a = t; }
PRAGMA_INLINE void swaplong(intptr_t a, intptr_t b)
	{ uint32_t t = *(uint32_t *)b; *(uint32_t *)b = *(uint32_t *)a; *(uint32_t *)a = t; }
PRAGMA_INLINE void swapbuf4(intptr_t a, intptr_t b, int32_t c)
{
	uint32_t *p = (uint32_t *)a, *q = (uint32_t *)b, t;
	for (; c > 0; c--) { t = *q; *q++ = *p; *p++ = t; }
}
PRAGMA_INLINE void swap64bit(intptr_t a, intptr_t b)
	{ swaplong(a, b); swaplong(a + 4, b + 4); }
	/* swapchar(ptr1,ptr2); swapchar(ptr1+1,ptr2+xsiz); */
PRAGMA_INLINE void swapchar2(intptr_t a, intptr_t b, int32_t xsiz)
	{ swapchar(a, b); swapchar(a + 1, b + xsiz); }

	/* 1 MHz timer from the PIT: microseconds of a monotonic clock */
int32_t sdlport_microseconds(void);
PRAGMA_INLINE void inittimer1mhz(void) { }
PRAGMA_INLINE void uninittimer1mhz(void) { }
PRAGMA_INLINE int32_t gettime1mhz(void) { return sdlport_microseconds(); }
PRAGMA_INLINE int32_t deltatime1mhz(int32_t t0, int32_t t1) { return t1 - t0; }

	/* int 5: print screen */
PRAGMA_INLINE void int5(void) { }

	/* source/PRAGMAS.H: rep stosw (text mode output) */
PRAGMA_INLINE void printchrasm(intptr_t p, int32_t c, int32_t v)
{
	uint16_t *d = (uint16_t *)p;
	for (; c > 0; c--) *d++ = (uint16_t)v;
}

#endif
