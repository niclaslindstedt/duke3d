/*
 * SDL port: SDL audio output for the Sound Blaster emulation (sdl/blaster_sdl.c).
 *
 * The ring buffer that multivoc mixes into is played as the card played its
 * DMA buffer. After each division the callback runs with the interrupt lock
 * held (it is MV_ServiceVoc, the IRQ handler on DOS), so it mixes the
 * division after the one now playing. FM music (sdl/opl.c) is added to the
 * output, as the OPL3 on the card was mixed in by the card's mixer.
 */
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "sys_sdl.h"

void opl_mix(void *buf, int frames, int bits, int channels, int rate);

static SDL_AudioDeviceID dev;
static unsigned char *ring;
static int ringsize, divsize, playpos, devrate, devbits, devchannels;
static void (*irq)(void);
static SDL_atomic_t stopping;

/* $DUKE3D_WAVOUT=file.wav: also write the output (effects + FM music) to a WAV file */
static FILE *wavout;
static uint32_t wavbytes;

static void wav_header(void)
{
	unsigned char h[44];
	uint32_t byterate = (uint32_t)devrate * devchannels * (devbits / 8);
	memcpy(h, "RIFF", 4);
	h[4] = (wavbytes + 36) & 255; h[5] = ((wavbytes + 36) >> 8) & 255; h[6] = ((wavbytes + 36) >> 16) & 255; h[7] = ((wavbytes + 36) >> 24) & 255;
	memcpy(h + 8, "WAVEfmt ", 8);
	h[16] = 16; h[17] = h[18] = h[19] = 0;
	h[20] = 1; h[21] = 0;
	h[22] = (unsigned char)devchannels; h[23] = 0;
	h[24] = devrate & 255; h[25] = (devrate >> 8) & 255; h[26] = (devrate >> 16) & 255; h[27] = 0;
	h[28] = byterate & 255; h[29] = (byterate >> 8) & 255; h[30] = (byterate >> 16) & 255; h[31] = (byterate >> 24) & 255;
	h[32] = (unsigned char)(devchannels * devbits / 8); h[33] = 0;
	h[34] = (unsigned char)devbits; h[35] = 0;
	memcpy(h + 36, "data", 4);
	h[40] = wavbytes & 255; h[41] = (wavbytes >> 8) & 255; h[42] = (wavbytes >> 16) & 255; h[43] = (wavbytes >> 24) & 255;
	fseek(wavout, 0, SEEK_SET);
	fwrite(h, 1, 44, wavout);
	fseek(wavout, 0, SEEK_END);
	fflush(wavout);
}

static void callback(void *userdata, Uint8 *out, int len)
{
	Uint8 *start = out;
	int total = len;
	(void)userdata;
	while (len > 0)
	{
		int left = divsize - (playpos % divsize);
		int n = left < len ? left : len;
		memcpy(out, ring + playpos, (size_t)n);
		out += n; len -= n;
		playpos += n;
		if (playpos >= ringsize) playpos = 0;
		if (playpos % divsize == 0 && irq)
		{
			/* the IRQ: wait for the "interrupts disabled" sections of the game thread */
			while (SDL_TryLockMutex_port() != 0)
			{
				if (SDL_AtomicGet(&stopping)) return;
				SDL_Delay(0);
			}
			sys_markinterrupt();   /* the lock is held: interrupts disabled */
			irq();
			sys_leaveinterrupt();
		}
	}
	opl_mix(start, total / ((devbits / 8) * devchannels), devbits, devchannels, devrate);
	if (wavout)
	{
		fwrite(start, 1, (size_t)total, wavout);
		wavbytes += (uint32_t)total;
		if ((wavbytes & 0xffff) < (uint32_t)total) wav_header();
	}
}

int audio_open(int rate, int bits, int channels, char *buffer, int size, int divisions, void (*cb)(void))
{
	SDL_AudioSpec want, have;
	if (dev) { SDL_CloseAudioDevice(dev); dev = 0; }
	if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
		{ fprintf(stderr, "SDL audio: %s\n", SDL_GetError()); return -1; }
	ring = (unsigned char *)buffer;
	ringsize = size;
	divsize = size / divisions;
	playpos = 0;
	irq = cb;
	devrate = rate; devbits = bits; devchannels = channels;
	SDL_AtomicSet(&stopping, 0);
	SDL_zero(want);
	want.freq = rate;
	want.format = (bits == 16) ? AUDIO_S16LSB : AUDIO_U8;
	want.channels = (Uint8)channels;
	want.samples = (Uint16)(divsize / ((bits / 8) * channels));
	want.callback = callback;
	if (getenv("DUKE3D_WAVOUT") && !wavout && (wavout = fopen(getenv("DUKE3D_WAVOUT"), "wb")) != NULL)
		{ wavbytes = 0; wav_header(); }
	dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
	if (!dev) { fprintf(stderr, "SDL audio: %s\n", SDL_GetError()); return -1; }
	SDL_PauseAudioDevice(dev, 0);
	return 0;
}

void audio_close(void)
{
	if (!dev) return;
	SDL_AtomicSet(&stopping, 1);
	SDL_CloseAudioDevice(dev);
	if (wavout) { wav_header(); fclose(wavout); wavout = NULL; }
	dev = 0;
	irq = NULL;
}

char *audio_position(void) { return (char *)ring + playpos; }
int audio_rate(void) { return dev ? devrate : 0; }
