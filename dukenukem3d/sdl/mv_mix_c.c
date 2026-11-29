/*
 * SDL port: C versions of the Apogee Sound System mixers in
 * audiolib/SOURCE/MV_MIX.ASM, MV_MIX16.ASM and MVREVERB.ASM, and of
 * ClearBuffer_DW (_MULTIVC.H). They follow the assembly: 8.8 volume tables
 * (MV_LeftVolume/MV_RightVolume), MV_HarshClipTable for 8-bit output,
 * clamping for 16-bit output, 16.16 fixed point sample positions.
 *
 * The mono mixers work on two samples per loop and, like the assembly,
 * return MV_MixPosition two samples further on than the last one mixed
 * (their loop prefetches the next pair); MV_Mix() in MULTIVOC.C uses that
 * value. Compiled with sdl/compat.h and the audiolib headers.
 */
#include "multivoc.h"
#include "_multivc.h"

extern char  *MV_HarshClipTable;
extern char  *MV_MixDestination;
extern short *MV_LeftVolume;
extern short *MV_RightVolume;
extern int    MV_SampleSize;
extern int    MV_RightChannelOffset;
extern unsigned long MV_MixPosition;

	// low byte of a volume table entry, signed ("movsx eax, byte ptr [2*eax+table]")
#define VOL8(t, s)   ((int)(signed char)((unsigned short)(t)[s] & 0xff))
	// high byte of a volume table entry, signed ("movsx ebx, byte ptr [2*edx+table+1]")
#define VOLHI(t, s)  ((int)(signed char)((unsigned short)(t)[s] >> 8))
#define CLIP16(v)    ((v) < -32768 ? -32768 : ((v) > 32767 ? 32767 : (v)))

	// 8-bit source sample, or the 8-bit value used for a 16-bit source
#define SRC8(src, pos)    (((unsigned char *)(src))[(pos) >> 16])
#define SRC16HI(src, pos) ((((signed char *)(src))[((pos) >> 16) * 2 + 1]) + 0x80)

static void mix8mono(unsigned long position, unsigned long rate, char *start, unsigned long length, int sixteen)
{
	unsigned char *d = (unsigned char *)MV_MixDestination;
	unsigned char *clip = (unsigned char *)MV_HarshClipTable + 128;
	unsigned long n = (length >> 1) * 2, i;
	if (!n) return;
	for (i = 0; i < n; i++)
	{
		int s = sixteen ? SRC16HI(start, position) : SRC8(start, position);
		position += rate;
		*d = clip[*d + VOL8(MV_LeftVolume, s)];
		d += MV_SampleSize;
	}
	MV_MixDestination = (char *)d;
	MV_MixPosition = position + 2 * rate;
}

static void mix8stereo(unsigned long position, unsigned long rate, char *start, unsigned long length, int sixteen)
{
	unsigned char *d = (unsigned char *)MV_MixDestination;
	unsigned char *clip = (unsigned char *)MV_HarshClipTable + 128;
	unsigned long i;
	if (!length) return;
	for (i = 0; i < length; i++)
	{
		int s = sixteen ? SRC16HI(start, position) : SRC8(start, position);
		position += rate;
		d[0] = clip[d[0] + VOL8(MV_LeftVolume, s)];
		d[MV_RightChannelOffset] = clip[d[MV_RightChannelOffset] + VOL8(MV_RightVolume, s)];
		d += MV_SampleSize;
	}
	MV_MixDestination = (char *)d;
	MV_MixPosition = position;
}

	// 16-bit output of an 8-bit source: vol[s]; of a 16-bit source: vol[hi] + volhi[lo] + 0x80
static int vol16(short *vol, char *start, unsigned long position, int sixteen)
{
	if (!sixteen) return vol[SRC8(start, position)];
	{
		unsigned v = ((unsigned short *)start)[position >> 16] ^ 0x8000;
		return vol[v >> 8] + VOLHI(vol, v & 0xff) + 0x80;
	}
}

static void mix16mono(unsigned long position, unsigned long rate, char *start, unsigned long length, int sixteen)
{
	short *d;
	unsigned long n = (length >> 1) * 2, i;
	char *dp = MV_MixDestination;
	if (!n) return;
	for (i = 0; i < n; i++)
	{
		int v;
		d = (short *)dp;
		v = vol16(MV_LeftVolume, start, position, sixteen) + *d;
		position += rate;
		*d = (short)CLIP16(v);
		dp += MV_SampleSize;
	}
	MV_MixDestination = dp;
	MV_MixPosition = position + 2 * rate;
}

static void mix16stereo(unsigned long position, unsigned long rate, char *start, unsigned long length, int sixteen)
{
	char *dp = MV_MixDestination;
	unsigned long i;
	if (!length) return;
	for (i = 0; i < length; i++)
	{
		short *l = (short *)dp, *r = (short *)(dp + MV_RightChannelOffset);
		int vl = vol16(MV_LeftVolume, start, position, sixteen) + *l;
		int vr = vol16(MV_RightVolume, start, position, sixteen) + *r;
		position += rate;
		*l = (short)CLIP16(vl);
		*r = (short)CLIP16(vr);
		dp += MV_SampleSize;
	}
	MV_MixDestination = dp;
	MV_MixPosition = position;
}

void MV_Mix8BitMono(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix8mono(position, rate, start, length, 0); }
void MV_Mix8BitStereo(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix8stereo(position, rate, start, length, 0); }
void MV_Mix16BitMono(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix16mono(position, rate, start, length, 0); }
void MV_Mix16BitStereo(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix16stereo(position, rate, start, length, 0); }
void MV_Mix8BitMono16(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix8mono(position, rate, start, length, 1); }
void MV_Mix8BitStereo16(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix8stereo(position, rate, start, length, 1); }
void MV_Mix16BitMono16(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix16mono(position, rate, start, length, 1); }
void MV_Mix16BitStereo16(unsigned long position, unsigned long rate, char *start, unsigned long length)
	{ mix16stereo(position, rate, start, length, 1); }

	// MVREVERB.ASM
void MV_16BitReverb(char *src, char *dest, VOLUME16 *volume, int count)
{
	unsigned short *s = (unsigned short *)src;
	short *d = (short *)dest;
	for (; count > 0; count--)
	{
		unsigned v = *s++;
		int lo = VOLHI(volume, v & 0xff);
		int hi = volume[(v >> 8) ^ 0x80];
		*d++ = (short)(lo + hi + 0x80);
	}
}

void MV_8BitReverb(signed char *src, signed char *dest, VOLUME16 *volume, int count)
{
	unsigned char *s = (unsigned char *)src, *d = (unsigned char *)dest;
	for (; count > 0; count--)
		*d++ = (unsigned char)(((unsigned short)volume[*s++] & 0xff) + 0x80);
}

void MV_16BitReverbFast(char *src, char *dest, int count, int shift)
{
	short *s = (short *)src, *d = (short *)dest;
	for (; count > 0; count--) *d++ = (short)(*s++ >> (shift & 15));
}

void MV_8BitReverbFast(signed char *src, signed char *dest, int count, int shift)
{
	unsigned char *s = (unsigned char *)src, *d = (unsigned char *)dest;
	unsigned add = 0x80 - (0x80 >> shift);
	for (; count > 0; count--)
	{
		unsigned v = *s++;
		*d++ = (unsigned char)((v >> shift) + add + ((v ^ 0x80) >> 7));
	}
}

	// _MULTIVC.H: rep stosd
void ClearBuffer_DW(void *ptr, unsigned data, int length)
{
	unsigned *p = (unsigned *)ptr;
	for (; length > 0; length--) *p++ = data;
}
