// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
// This file has been modified from Ken Silverman's original release

/*
 * SDL port: C version of SRC/A.ASM, the Build engine's inner drawing loops.
 *
 * Based on Ken Silverman's own C conversion (SRC/BUILDC/A.C, "BUILDC.ZIP"),
 * which was written for a different ENGINE.C. The calling conventions,
 * pixel counts, drawing directions and return values here follow A.ASM and
 * the calls in SRC/ENGINE.C (see the comments at each function). The
 * texture coordinate arithmetic is A.C's: plain 32-bit fixed point, without
 * A.ASM's packed-register tricks (vlineasm4, hlineasm4's 4-pixel loop), which
 * Ken describes as optimized forms of the same thing. Shift counts are taken
 * mod 32 like x86 does.
 *
 * The Pentium Pro / II code overlays (mmxoverlay) only switched to other
 * scheduling of the same loops and are not reproduced.
 */

#include <stdint.h>
#include "a_c.h"

	/* globals of ENGINE.C */
extern intptr_t asm1, asm2, asm3, asm4;
extern int32_t globalx3, globaly3;
extern int32_t reciptable[2048];
extern int32_t ylookup[];
extern int32_t vplce[4], vince[4];
extern intptr_t palookupoffse[4], bufplce[4];

static int32_t bpl;                      /* bytes per line (setvlinebpl) */
static int32_t transmode = 0;            /* 0 = normal, 1 = reverse translucency */
static uint8_t *gtrans;                  /* translucency table (fixtransluscence) */

#define SH(x) ((x) & 31)
#define TRANS(dst, col) (transmode ? gtrans[(dst) + ((col) << 8)] : gtrans[((dst) << 8) + (col)])

	//Global variable functions
int32_t setvlinebpl(int32_t dabpl) { bpl = dabpl; return 0; }
int32_t fixtransluscence(intptr_t datransoff) { gtrans = (uint8_t *)datransoff; return 0; }
int32_t settransnormal(void) { transmode = 0; return 0; }
int32_t settransreverse(void) { transmode = 1; return 0; }
int32_t mmxoverlay(void) { return 0; }


	//Ceiling/floor horizontal line functions
static int32_t hl_logx, hl_logy, hl_bxinc, hl_byinc;
static uint8_t *hl_buf, *hl_pal;

int32_t sethlinesizes(int32_t logx, int32_t logy, intptr_t bufplc)
	{ hl_logx = logx; hl_logy = logy; hl_buf = (uint8_t *)bufplc; return 0; }
int32_t setpalookupaddress(intptr_t paladdr) { hl_pal = (uint8_t *)paladdr; return 0; }
int32_t setuphlineasm4(int32_t bxinc, int32_t byinc) { hl_bxinc = bxinc; hl_byinc = byinc; return 0; }

	// cnt+1 pixels from p leftwards; skiploadincs == 0 takes the increments from asm1/asm2
int32_t hlineasm4(int32_t cnt, int32_t skiploadincs, int32_t paloffs, uint32_t by, uint32_t bx, intptr_t p)
{
	uint8_t *palptr = hl_pal + paloffs;
	uint8_t *d = (uint8_t *)p;
	if (!skiploadincs) { hl_bxinc = (int32_t)asm1; hl_byinc = (int32_t)asm2; }
	for (; cnt >= 0; cnt--)
	{
		*d-- = palptr[hl_buf[((bx >> SH(32 - hl_logx)) << SH(hl_logy)) + (by >> SH(32 - hl_logy))]];
		bx -= hl_bxinc;
		by -= hl_byinc;
	}
	return 0;
}


	//Sloped ceiling/floor vertical line functions
#define BITSOFPRECISION 3
#define BITSOFPRECISIONPOW 8
static int32_t sl_logx, sl_logy, sl_pinc;
static uint8_t *sl_buf;
static float sl_asm2;

int32_t setupslopevlin(int32_t logylogx, intptr_t bufplc, int32_t pinc)
{
	sl_logx = (logylogx & 255); sl_logy = ((logylogx >> 8) & 255);
	sl_buf = (uint8_t *)bufplc; sl_pinc = pinc;
	sl_asm2 = (float)(int32_t)asm1;   // "fild dword ptr _asm1; fstp dword ptr _asm2"
	return 0;
}

	// reciprocal of a float via reciptable, as bigslopeloop computes it
static int32_t sloperecip(float f)
{
	union { float f; uint32_t u; } c;
	uint32_t a, e, r;
	int32_t sign;
	c.f = f;
	a = c.u << 1;
	sign = -(int32_t)(c.u >> 31);
	e = a >> 24;
	r = (uint32_t)reciptable[((a & 0x00ffe000) >> 11) >> 2];
	r >>= SH(e - 2);
	return (int32_t)(r ^ (uint32_t)sign);
}

	// cnt pixels from p upwards (pinc = -bytesperline); one palookup per pixel from
	// slopalookup, walking backwards; texture position interpolated over 8 pixels
int32_t slopevlin(intptr_t p, int32_t i, intptr_t slopaloffs, int32_t cnt, int32_t bx, int32_t by)
{
	intptr_t *slopalptr = (intptr_t *)slopaloffs;
	double bz = (double)(int32_t)asm3 + (double)sl_asm2;
	int32_t oldr = i, left = cnt;
	uint32_t u = (uint32_t)bx + (uint32_t)globalx3 * ((uint32_t)i << 3);
	uint32_t v = (uint32_t)by + (uint32_t)globaly3 * ((uint32_t)i << 3);
	uint32_t mask = ((1U << SH(sl_logx)) - 1) << SH(sl_logy);
	uint8_t *d = (uint8_t *)p;

	do
	{
		int32_t nr = sloperecip((float)bz);
		uint32_t xinc = (uint32_t)globalx3 * (uint32_t)(nr - oldr);
		uint32_t yinc = (uint32_t)globaly3 * (uint32_t)(nr - oldr);
		int32_t n = (left < BITSOFPRECISIONPOW) ? left : BITSOFPRECISIONPOW;
		oldr = nr;
		bz += (double)sl_asm2;
		for (; n > 0; n--)
		{
			uint32_t idx = ((u >> SH(32 - sl_logx - sl_logy)) & mask) + (v >> SH(32 - sl_logy));
			u += (xinc & ~0xffU) | (uint32_t)n;   // the low byte of the x increment holds the count
			v += yinc;
			*d = ((uint8_t *)(*slopalptr))[sl_buf[idx]];
			slopalptr--;
			d += sl_pinc;
		}
		left -= BITSOFPRECISIONPOW;
	} while (left > 0);
	return 0;
}


	//Wall,face sprite/wall sprite vertical line functions
static int32_t vl_shift, mvl_shift, tvl_shift;

int32_t setupvlineasm(int32_t neglogy) { vl_shift = neglogy; return 0; }

	// cnt+1 pixels from p downwards; returns the texture position after the last one
int32_t vlineasm1(int32_t vinc, intptr_t paloffs, int32_t cnt, uint32_t vplc, intptr_t bufplc, intptr_t p)
{
	uint8_t *buf = (uint8_t *)bufplc, *pal = (uint8_t *)paloffs, *d = (uint8_t *)p;
	for (; cnt >= 0; cnt--)
	{
		*d = pal[buf[vplc >> SH(vl_shift)]];
		d += bpl;
		vplc += vinc;
	}
	return (int32_t)vplc;
}
int32_t prevlineasm1(int32_t vinc, intptr_t paloffs, int32_t cnt, uint32_t vplc, intptr_t bufplc, intptr_t p)
	{ return vlineasm1(vinc, paloffs, cnt, vplc, bufplc, p); }

	// 4 columns p..p+3, cnt rows, from vplce/vince/palookupoffse/bufplce; updates vplce
int32_t vlineasm4(int32_t cnt, intptr_t p)
{
	int32_t z;
	for (z = 0; z < 4; z++)
		vplce[z] = vlineasm1(vince[z], palookupoffse[z], cnt - 1, (uint32_t)vplce[z], bufplce[z], p + z);
	return 0;
}

int32_t setupmvlineasm(int32_t neglogy) { mvl_shift = neglogy; return 0; }

	// masked (255 = transparent): cnt+1 pixels
int32_t mvlineasm1(int32_t vinc, intptr_t paloffs, int32_t cnt, uint32_t vplc, intptr_t bufplc, intptr_t p)
{
	uint8_t *buf = (uint8_t *)bufplc, *pal = (uint8_t *)paloffs, *d = (uint8_t *)p, ch;
	for (; cnt >= 0; cnt--)
	{
		ch = buf[vplc >> SH(mvl_shift)];
		if (ch != 255) *d = pal[ch];
		d += bpl;
		vplc += vinc;
	}
	return (int32_t)vplc;
}
int32_t mvlineasm4(int32_t cnt, intptr_t p)
{
	int32_t z;
	for (z = 0; z < 4; z++)
		vplce[z] = mvlineasm1(vince[z], palookupoffse[z], cnt - 1, (uint32_t)vplce[z], bufplce[z], p + z);
	return 0;
}

int32_t setuptvlineasm(int32_t neglogy) { tvl_shift = neglogy; return 0; }

	// translucent masked: cnt+1 pixels
int32_t tvlineasm1(int32_t vinc, intptr_t paloffs, int32_t cnt, uint32_t vplc, intptr_t bufplc, intptr_t p)
{
	uint8_t *buf = (uint8_t *)bufplc, *pal = (uint8_t *)paloffs, *d = (uint8_t *)p, ch;
	for (; cnt >= 0; cnt--)
	{
		ch = buf[vplc >> SH(tvl_shift)];
		if (ch != 255) *d = TRANS(*d, pal[ch]);
		d += bpl;
		vplc += vinc;
	}
	return (int32_t)vplc;
}

static int32_t tv2_shift;
static uint8_t *tv2_pal1, *tv2_pal2;
int32_t setuptvlineasm2(int32_t shift, intptr_t pal1, intptr_t pal2)
	{ tv2_shift = shift; tv2_pal1 = (uint8_t *)pal1; tv2_pal2 = (uint8_t *)pal2; return 0; }

	// two translucent columns p and p+1, rows from p down to the row of asm2 (pend);
	// asm1 = vinc2 on entry; returns asm1 = vplc1, asm2 = vplc2
int32_t tvlineasm2(uint32_t vplc2, int32_t vinc1, intptr_t bufplc1, intptr_t bufplc2, uint32_t vplc1, intptr_t p)
{
	uint8_t *buf1 = (uint8_t *)bufplc1, *buf2 = (uint8_t *)bufplc2, *d = (uint8_t *)p, c1, c2;
	int32_t vinc2 = (int32_t)asm1;
	uint8_t *pend = (uint8_t *)asm2 - 1;   // left column of the last row
	for (;;)
	{
		c1 = buf1[vplc1 >> SH(tv2_shift)];
		c2 = buf2[vplc2 >> SH(tv2_shift)];
		vplc1 += vinc1;
		vplc2 += vinc2;
		if (c1 != 255) d[0] = TRANS(d[0], tv2_pal1[c1]);
		if (c2 != 255) d[1] = TRANS(d[1], tv2_pal2[c2]);
		if (d >= pend) break;
		d += bpl;
	}
	asm1 = (int32_t)vplc1;
	asm2 = (int32_t)vplc2;
	return 0;
}


	//Floor sprite horizontal line functions
static int32_t mh_logx, mh_logy, th_logx, th_logy;
static uint8_t *mh_buf, *mh_pal;
static int32_t mh_bxinc, mh_byinc;

int32_t msethlineshift(int32_t logx, int32_t logy) { mh_logx = logx; mh_logy = logy; return 0; }

	// masked: (cntup16>>16)+1 pixels from p rightwards; bx/by step by asm1/asm2,
	// palookup from asm3. mhlineskipmodify reuses the values of the last mhline.
int32_t mhlineskipmodify(intptr_t bufplc, uint32_t bx, int32_t cntup16, int32_t junk, uint32_t by, intptr_t p)
{
	uint8_t *d = (uint8_t *)p, ch;
	int32_t cnt = (int32_t)((uint32_t)cntup16 >> 16);
	(void)bufplc; (void)junk;
	for (; cnt >= 0; cnt--)
	{
		ch = mh_buf[((bx >> SH(32 - mh_logx)) << SH(mh_logy)) + (by >> SH(32 - mh_logy))];
		if (ch != 255) *d = mh_pal[ch];
		bx += mh_bxinc;
		by += mh_byinc;
		d++;
	}
	return 0;
}
int32_t mhline(intptr_t bufplc, uint32_t bx, int32_t cntup16, int32_t junk, uint32_t by, intptr_t p)
{
	mh_buf = (uint8_t *)bufplc;
	mh_pal = (uint8_t *)asm3;
	mh_bxinc = (int32_t)asm1;
	mh_byinc = (int32_t)asm2;
	return mhlineskipmodify(bufplc, bx, cntup16, junk, by, p);
}

static uint8_t *th_buf, *th_pal;
static int32_t th_bxinc, th_byinc;

int32_t tsethlineshift(int32_t logx, int32_t logy) { th_logx = logx; th_logy = logy; return 0; }

	// translucent masked, like mhline
int32_t thlineskipmodify(intptr_t bufplc, uint32_t bx, int32_t cntup16, int32_t junk, uint32_t by, intptr_t p)
{
	uint8_t *d = (uint8_t *)p, ch;
	int32_t cnt = (int32_t)((uint32_t)cntup16 >> 16);
	(void)bufplc; (void)junk;
	for (; cnt >= 0; cnt--)
	{
		ch = th_buf[((bx >> SH(32 - th_logx)) << SH(th_logy)) + (by >> SH(32 - th_logy))];
		if (ch != 255) *d = TRANS(*d, th_pal[ch]);
		bx += th_bxinc;
		by += th_byinc;
		d++;
	}
	return 0;
}
int32_t thline(intptr_t bufplc, uint32_t bx, int32_t cntup16, int32_t junk, uint32_t by, intptr_t p)
{
	th_buf = (uint8_t *)bufplc;
	th_pal = (uint8_t *)asm3;
	th_bxinc = (int32_t)asm1;
	th_byinc = (int32_t)asm2;
	return thlineskipmodify(bufplc, bx, cntup16, junk, by, p);
}


	//Rotatesprite vertical line functions
	// setup: (palookup, (xv>>16)*ysiz, xv<<16, ysiz, yv, 0)
	// line:  (0, by<<16, cnt, bx<<16, source pointer, p); draws cnt-1 pixels from p
	// downwards. The fractional parts of x and y are carried as in A.ASM: a carry
	// of x moves the source one column (ysiz), a carry of y one texel.
typedef struct { uint8_t *pal; int32_t step, xfracinc, ysiz, yfracinc; } svline_t;
static svline_t sv, msv, tsv;

static void setupsv(svline_t *s, intptr_t paloffs, int32_t xstep, int32_t xfracinc, int32_t ysiz, int32_t yv)
{
	s->pal = (uint8_t *)paloffs;
	s->step = xstep + (yv >> 16);
	s->xfracinc = xfracinc;
	s->ysiz = ysiz;
	s->yfracinc = (int32_t)((uint32_t)yv << 16);
}

#define SVLINE_BODY(s, PLOT) \
	uint8_t *src = (uint8_t *)bufplc, *d = (uint8_t *)p, ch; \
	uint32_t xf = (uint32_t)bxfrac, yf = (uint32_t)byfrac, n; \
	(void)junk; \
	for (cnt--; cnt > 0; cnt--) \
	{ \
		ch = *src; \
		PLOT; \
		d += bpl; \
		n = xf + (uint32_t)(s).xfracinc; src += (s).step + ((n < xf) ? (s).ysiz : 0); xf = n; \
		n = yf + (uint32_t)(s).yfracinc; src += (n < yf); yf = n; \
	}

void setupspritevline(intptr_t paloffs, int32_t xstep, int32_t xfracinc, int32_t ysiz, int32_t yv, int32_t junk)
	{ (void)junk; setupsv(&sv, paloffs, xstep, xfracinc, ysiz, yv); }
void spritevline(int32_t junk, uint32_t byfrac, int32_t cnt, uint32_t bxfrac, intptr_t bufplc, intptr_t p)
	{ SVLINE_BODY(sv, *d = sv.pal[ch]) }

void msetupspritevline(intptr_t paloffs, int32_t xstep, int32_t xfracinc, int32_t ysiz, int32_t yv, int32_t junk)
	{ (void)junk; setupsv(&msv, paloffs, xstep, xfracinc, ysiz, yv); }
void mspritevline(int32_t junk, uint32_t byfrac, int32_t cnt, uint32_t bxfrac, intptr_t bufplc, intptr_t p)
	{ SVLINE_BODY(msv, if (ch != 255) *d = msv.pal[ch]) }

void tsetupspritevline(intptr_t paloffs, int32_t xstep, int32_t xfracinc, int32_t ysiz, int32_t yv, int32_t junk)
	{ (void)junk; setupsv(&tsv, paloffs, xstep, xfracinc, ysiz, yv); }
void tspritevline(int32_t junk, uint32_t byfrac, int32_t cnt, uint32_t bxfrac, intptr_t bufplc, intptr_t p)
	{ SVLINE_BODY(tsv, if (ch != 255) *d = TRANS(*d, tsv.pal[ch])) }


	//Rotatesprite horizontal line functions (non power of 2 tiles, dastat&64)
	// setup: (xv<<16, yv<<16, (xv>>16)*ysiz+(yv>>16), palookup, ysiz, 0)
	// line:  (cnt, source pointer, 0, bx<<16, by<<16, p); cnt pixels from p-1 leftwards,
	// stepping the source backwards with borrows of the fractional parts.
typedef struct { uint32_t xinc, yinc; int32_t step, ysiz; uint8_t *pal; } rhline_t;
static rhline_t rh, rmh, qrh;

int32_t setuprhlineasm4(int32_t xinc, int32_t yinc, int32_t step, intptr_t pal, int32_t ysiz, int32_t junk)
{
	(void)junk;
	rh.xinc = (uint32_t)xinc; rh.yinc = (uint32_t)yinc; rh.step = step; rh.pal = (uint8_t *)pal; rh.ysiz = ysiz;
	return 0;
}
int32_t setuprmhlineasm4(int32_t xinc, int32_t yinc, int32_t step, intptr_t pal, int32_t ysiz, int32_t junk)
{
	(void)junk;
	rmh.xinc = (uint32_t)xinc; rmh.yinc = (uint32_t)yinc; rmh.step = step; rmh.pal = (uint8_t *)pal; rmh.ysiz = ysiz;
	return 0;
}
	// qrhlineasm4 has no x stepping
int32_t setupqrhlineasm4(int32_t junk1, int32_t yinc, int32_t step, intptr_t pal, int32_t junk2, int32_t junk3)
{
	(void)junk1; (void)junk2; (void)junk3;
	qrh.xinc = 0; qrh.yinc = (uint32_t)yinc; qrh.step = step; qrh.pal = (uint8_t *)pal; qrh.ysiz = 0;
	return 0;
}

#define RHLINE_BODY(s, PLOT) \
	uint8_t *src = (uint8_t *)bufplc, *d = (uint8_t *)p - 1, ch; \
	uint32_t xf = (uint32_t)bx, yf = (uint32_t)by; \
	int bx_borrow, by_borrow; \
	(void)junk; \
	for (; cnt > 0; cnt--) \
	{ \
		ch = *src; \
		bx_borrow = (xf < (s).xinc); xf -= (s).xinc; \
		by_borrow = (yf < (s).yinc); yf -= (s).yinc; \
		src -= (s).step + by_borrow; \
		if (bx_borrow) src -= (s).ysiz; \
		PLOT; \
		d--; \
	} \
	return 0;

int32_t rhlineasm4(int32_t cnt, intptr_t bufplc, int32_t junk, uint32_t bx, uint32_t by, intptr_t p)
	{ RHLINE_BODY(rh, *d = rh.pal[ch]) }
int32_t rmhlineasm4(int32_t cnt, intptr_t bufplc, int32_t junk, uint32_t bx, uint32_t by, intptr_t p)
	{ RHLINE_BODY(rmh, if (ch != 255) *d = rmh.pal[ch]) }
int32_t qrhlineasm4(int32_t cnt, intptr_t bufplc, int32_t junk, uint32_t bx, uint32_t by, intptr_t p)
	{ RHLINE_BODY(qrh, *d = qrh.pal[ch]) }


	//Voxel slab (KVX voxels; not used by Duke Nukem 3D's data)
static int32_t slab_bpl;
static uint8_t *slab_pal;
int32_t setupdrawslab(int32_t dabpl, intptr_t pal) { slab_bpl = dabpl; slab_pal = (uint8_t *)pal; return 0; }
	// dx pixels wide, cnt rows from p downwards, source texel (v>>16) of src
int32_t drawslab(int32_t dx, int32_t v, int32_t cnt, int32_t vinc, intptr_t src, intptr_t p)
{
	uint8_t *s = (uint8_t *)src, *d = (uint8_t *)p, c;
	int32_t x;
	for (; cnt > 0; cnt--)
	{
		c = slab_pal[s[(uint32_t)v >> 16]];
		for (x = 0; x < dx; x++) d[x] = c;
		v += vinc;
		d += slab_bpl;
	}
	return 0;
}
