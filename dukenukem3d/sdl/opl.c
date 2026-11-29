/*
 * SDL port: the FM synthesizer. AL_MIDI.C (the Apogee Sound System's AdLib /
 * Sound Blaster FM driver) programs a Yamaha OPL2/OPL3 through I/O ports;
 * its outp()/inp() come here (sdl/compat.h, SDLPORT_OPL_PORTS) and drive the
 * Nuked OPL3 emulator (sdl/nuked/). The SB16 has its OPL3 at the AdLib
 * ports 0x388-0x38B and at the card's base 0x220-0x223, as here.
 *
 * Register writes come from the MIDI player on the timer thread. They are
 * time-stamped and applied at the matching sample of the audio output, so the
 * music keeps the timing of the MIDI task (with one audio buffer of latency).
 * The output is added to the sound effects as the card's mixer did, at the
 * card's FM volume (BLASTER_SetMidiVolume).
 */
#include <SDL.h>
#include <math.h>
#include <string.h>
#include "nuked/opl3.h"
#include "sys_sdl.h"

static opl3_chip chip;
static int chiprate;
static int index_reg[2];
static int status;

#define QSIZE 8192
typedef struct { uint64_t t; uint16_t reg; uint8_t val; } oplwrite_t;
static oplwrite_t queue[QSIZE];
static volatile int qhead, qtail;
static SDL_SpinLock qlock;
static uint64_t lastmix;

extern int BLASTER_GetMidiVolume(void);

void opl_outp(int port, int value)
{
	int bank = (port >> 1) & 1;
	value &= 0xff;
	if (!(port & 1)) { index_reg[bank] = value; return; }
	if (!bank && index_reg[0] == 4)
	{
		/* timer control: enough for AL_DetectFM() */
		if (value & 0x80) status = 0;
		else if (value & 0x01) status = 0xc0;
	}
	SDL_AtomicLock(&qlock);
	{
		int n = (qtail + 1) % QSIZE;
		if (n != qhead)
		{
			queue[qtail].t = SDL_GetPerformanceCounter();
			queue[qtail].reg = (uint16_t)((bank << 8) | index_reg[bank]);
			queue[qtail].val = (uint8_t)value;
			qtail = n;
		}
	}
	SDL_AtomicUnlock(&qlock);
}

int opl_inp(int port)
{
	if (!(port & 3)) return status;   /* status register */
	return 0xff;
}

void opl_mix(void *buf, int frames, int bits, int channels, int rate)
{
	static int16_t tmp[4096 * 2];
	uint64_t now = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency(), start;
	int done = 0, i;
	float gain;

	if (rate != chiprate) { OPL3_Reset(&chip, (uint32_t)rate); chiprate = rate; lastmix = now; }
	if (frames > 4096) frames = 4096;
	/* this buffer stands for the time since the last one */
	start = lastmix;
	if (now - start > freq / 4) start = now - (uint64_t)frames * freq / (uint64_t)rate;
	lastmix = now;

	for (;;)
	{
		oplwrite_t w;
		int64_t off;
		int have = 0;
		SDL_AtomicLock(&qlock);
		if (qhead != qtail) { w = queue[qhead]; have = 1; }
		SDL_AtomicUnlock(&qlock);
		if (!have) break;
		off = (w.t > start) ? (int64_t)((w.t - start) * (uint64_t)rate / freq) : 0;
		if (off >= frames) break;   /* written during the time of the next buffer */
		if (off > done) { OPL3_GenerateStream(&chip, tmp + done * 2, (uint32_t)(off - done)); done = (int)off; }
		OPL3_WriteReg(&chip, w.reg, w.val);
		SDL_AtomicLock(&qlock);
		qhead = (qhead + 1) % QSIZE;
		SDL_AtomicUnlock(&qlock);
	}
	if (done < frames) OPL3_GenerateStream(&chip, tmp + done * 2, (uint32_t)(frames - done));

	/* SB16 mixer FM volume: 32 steps of 2 dB */
	{
		int v = BLASTER_GetMidiVolume() >> 3;
		gain = (v <= 0) ? 0.0f : powf(10.0f, (float)(v - 31) * 2.0f / 20.0f);
	}
	if (gain <= 0.0f) return;

	for (i = 0; i < frames; i++)
	{
		int l = (int)(tmp[i * 2] * gain), r = (int)(tmp[i * 2 + 1] * gain);
		if (bits == 16)
		{
			int16_t *o = (int16_t *)buf + i * channels;
			if (channels == 2)
			{
				int a = o[0] + l, b = o[1] + r;
				o[0] = (int16_t)(a < -32768 ? -32768 : a > 32767 ? 32767 : a);
				o[1] = (int16_t)(b < -32768 ? -32768 : b > 32767 ? 32767 : b);
			}
			else
			{
				int a = o[0] + (l + r) / 2;
				o[0] = (int16_t)(a < -32768 ? -32768 : a > 32767 ? 32767 : a);
			}
		}
		else
		{
			uint8_t *o = (uint8_t *)buf + i * channels;
			int c;
			for (c = 0; c < channels; c++)
			{
				int a = o[c] + ((channels == 2 ? (c ? r : l) : (l + r) / 2) >> 8);
				o[c] = (uint8_t)(a < 0 ? 0 : a > 255 ? 255 : a);
			}
		}
	}
}
