// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
// This file has been modified from Ken Silverman's original release

/*
 * SDL port: C versions of the "#pragma aux" inline assembly at the top of
 * SRC/ENGINE.C. Included by ENGINE.C (inside its own translation unit, as
 * these use its static tables), so `long` is the 32-bit int of sdl/compat.h.
 * Each one does what the x86 code did, including the table lookups that
 * Ken's movement code depends on (see SRC/BUILDC/README.TXT, note 4).
 */

	// sqrt through sqrtable/shlookup
static inline long nsqrtasm(long a)
{
	unsigned long x = (unsigned long)a, cx;
	if (x & 0xff000000) cx = shlookup[(x >> 24) + 4096];
	else cx = shlookup[x >> 12];
	x >>= (cx & 255) & 31;
	return (long)(((unsigned long)sqrtable[x]) >> ((cx >> 8) & 31));
}

	// bit by bit integer sqrt
static inline long msqrtasm(long c)
{
	unsigned long a = 0x40000000, b = 0x20000000, cc = (unsigned long)c;
	do
	{
		if ((long)cc >= (long)a) { cc -= a; a += (b << 2); }
		a -= b;
		a >>= 1;
		b >>= 2;
	} while (b);
	if (cc >= a) a++;
	return (long)(a >> 1);
}

	// 1/x through reciptable, using the float exponent and mantissa of x
static inline long krecipasm(long x)
{
	union { float f; unsigned long u; } c;
	long sign = (x < 0) ? -1 : 0;
	unsigned long r;
	c.f = (float)x;
	fpuasm = (long)c.u;
	r = (unsigned long)reciptable[(c.u & 0x007ff000) >> 12];
	return (long)(((long)r) >> (((c.u - 0x3f800000) >> 23) & 31)) ^ sign;
}

static inline void setgotpic(long tilenume)
{
	if (walock[tilenume] < 200) walock[tilenume] = 199;
	gotpic[tilenume >> 3] |= pow2char[tilenume & 7];
}

static inline long getclipmask(long a, long b, long c, long d)
{
	unsigned long m = (unsigned long)(a >> 31);
	m = (m << 1) | ((unsigned long)b >> 31);
	m = (m << 1) | ((unsigned long)c >> 31);
	m = (m << 1) | ((unsigned long)d >> 31);
	return (long)((m | 0xf0) ^ (m << 4));
}

	// checksum of kensmessage (ror/adc chain of the asm, carry included)
static long getkensmessagecrc(intptr_t b)
{
	unsigned long *p = (unsigned long *)b, eax = 0, edx, carry = 0, n;
	uint64_t s;
	long cnt;
	for (cnt = 32; cnt > 0; cnt--)
	{
		edx = p[cnt - 1];
		n = (unsigned long)cnt & 31;
		if (n) { edx = (edx >> n) | (edx << (32 - n)); carry = edx >> 31; }
		s = (uint64_t)eax + edx + carry;
		eax = (unsigned long)s;
		carry = (unsigned long)(s >> 32);
		eax = (eax >> 24) | ((eax >> 8) & 0xff00) | ((eax << 8) & 0xff0000) | (eax << 24);
	}
	return (long)eax;
}
