/*
 * SDL port: the sound card. BLASTER.C programmed a Sound Blaster's DSP and DMA
 * controller; here the same interface (audiolib/SOURCE/BLASTER.H) is backed by
 * SDL audio (sdl/audio_sdl.c): BLASTER_BeginBufferedPlayback() plays the
 * multivoc ring buffer in a loop and calls the callback (MV_ServiceVoc) each
 * time one division of it has been played, as the card's IRQ did, and
 * DMA_GetCurrentPos() reports the play position like the DMA controller.
 * The card is a Sound Blaster 16 (16-bit stereo). The other cards of the
 * Apogee Sound System are not present: their Init functions fail.
 * Compiled with sdl/compat.h and the audiolib headers.
 */
#include "sndcards.h"
#include "blaster.h"
#include "pas16.h"
#include "sndscape.h"
#include "guswave.h"
#include "sndsrc.h"
#include "gusmidi.h"
#include "awe32.h"
#include "mpu401.h"
#include "dma.h"
#include "dpmi.h"

/* sdl/audio_sdl.c (native types) */
int  audio_open(int rate, int bits, int channels, char *buffer, int size, int divisions, void (*callback)(void));
void audio_close(void);
char *audio_position(void);
int  audio_rate(void);

BLASTER_CONFIG BLASTER_Config = { 0x220, SB16, 5, 1, 5, 0x330, 0x620 };
int BLASTER_DMAChannel = 1;    /* >= 0: MV_ServiceVoc asks DMA_GetCurrentPos() */
static int blaster_mixmode = STEREO_16BIT;
static unsigned blaster_rate = 22050;
static int voicevolume = 255, midivolume = 255;

char *BLASTER_ErrorString(int ErrorNumber)
{
	switch (ErrorNumber)
	{
		case BLASTER_Ok: return "Sound Blaster ok.";
		case BLASTER_NoSoundPlaying: return "No sound playing on Sound Blaster.";
		default: return "Sound Blaster (SDL audio) error.";
	}
}

int BLASTER_GetEnv(BLASTER_CONFIG *Config) { *Config = BLASTER_Config; return BLASTER_Ok; }
int BLASTER_SetCardSettings(BLASTER_CONFIG Config) { BLASTER_Config = Config; return BLASTER_Ok; }
int BLASTER_GetCardSettings(BLASTER_CONFIG *Config) { *Config = BLASTER_Config; return BLASTER_Ok; }
int BLASTER_GetCardInfo(int *MaxSampleBits, int *MaxChannels) { *MaxSampleBits = 16; *MaxChannels = 2; return BLASTER_Ok; }
int BLASTER_Init(void) { return BLASTER_Ok; }
void BLASTER_Shutdown(void) { BLASTER_StopPlayback(); }
void BLASTER_SetCallBack(void (*func)(void)) { (void)func; }
int BLASTER_SetMixMode(int mode) { blaster_mixmode = mode & BLASTER_MaxMixMode; return blaster_mixmode; }
void BLASTER_SetPlaybackRate(unsigned rate) { blaster_rate = rate; }
unsigned BLASTER_GetPlaybackRate(void) { return audio_rate() ? (unsigned)audio_rate() : blaster_rate; }

int BLASTER_BeginBufferedPlayback(char *BufferStart, int BufferSize, int NumDivisions, unsigned SampleRate,
                                  int MixMode, void (*CallBackFunc)(void))
{
	blaster_rate = SampleRate;
	BLASTER_SetMixMode(MixMode);
	if (audio_open((int)SampleRate, (blaster_mixmode & SIXTEEN_BIT) ? 16 : 8, (blaster_mixmode & STEREO) ? 2 : 1,
	               BufferStart, BufferSize, NumDivisions, CallBackFunc) != 0)
		return BLASTER_Error;
	return BLASTER_Ok;
}

int BLASTER_BeginBufferedRecord(char *BufferStart, int BufferSize, int NumDivisions, unsigned SampleRate,
                                int MixMode, void (*CallBackFunc)(void))
{
	(void)BufferStart; (void)BufferSize; (void)NumDivisions; (void)SampleRate; (void)MixMode; (void)CallBackFunc;
	return BLASTER_Error;
}

void BLASTER_StopPlayback(void) { audio_close(); }
int BLASTER_GetCurrentPos(void) { return 0; }
int BLASTER_CardHasMixer(void) { return 1; }
int BLASTER_GetVoiceVolume(void) { return voicevolume; }
int BLASTER_SetVoiceVolume(int volume) { voicevolume = volume; return BLASTER_Ok; }
int BLASTER_GetMidiVolume(void) { return midivolume; }
int BLASTER_SetMidiVolume(int volume) { midivolume = volume; return BLASTER_Ok; }
void BLASTER_SaveVoiceVolume(void) { }
void BLASTER_RestoreVoiceVolume(void) { }
void BLASTER_SaveMidiVolume(void) { }
void BLASTER_RestoreMidiVolume(void) { }
void BLASTER_SetupWaveBlaster(void) { }
void BLASTER_ShutdownWaveBlaster(void) { }

char *DMA_GetCurrentPos(int channel) { (void)channel; return audio_position(); }

/* DPMI: memory is never paged out, DOS memory is plain memory */
int DPMI_GetDOSMemory(void **ptr, int *descriptor, unsigned length)
	{ *ptr = calloc(1, length); *descriptor = 0; return *ptr ? DPMI_Ok : DPMI_Error; }
int DPMI_FreeDOSMemory(int descriptor) { (void)descriptor; return DPMI_Ok; }
int DPMI_LockMemory(void *address, unsigned length) { (void)address; (void)length; return DPMI_Ok; }
int DPMI_LockMemoryRegion(void *start, void *end) { (void)start; (void)end; return DPMI_Ok; }
int DPMI_UnlockMemory(void *address, unsigned length) { (void)address; (void)length; return DPMI_Ok; }
int DPMI_UnlockMemoryRegion(void *start, void *end) { (void)start; (void)end; return DPMI_Ok; }

/* ---- cards that are not present -------------------------------------------- */

char *PAS_ErrorString(int e) { (void)e; return "Pro AudioSpectrum not present."; }
int PAS_Init(void) { return PAS_Error; }
void PAS_Shutdown(void) { }
unsigned PAS_GetPlaybackRate(void) { return 0; }
int PAS_SetMixMode(int mode) { return mode; }
void PAS_StopPlayback(void) { }
int PAS_GetCurrentPos(void) { return 0; }
int PAS_BeginBufferedPlayback(char *b, int s, int n, unsigned r, int m, void (*f)(void))
	{ (void)b; (void)s; (void)n; (void)r; (void)m; (void)f; return PAS_Error; }
int PAS_BeginBufferedRecord(char *b, int s, int n, unsigned r, int m, void (*f)(void))
	{ (void)b; (void)s; (void)n; (void)r; (void)m; (void)f; return PAS_Error; }
int PAS_SetPCMVolume(int v) { (void)v; return PAS_Error; }
int PAS_GetPCMVolume(void) { return 0; }
void PAS_SetFMVolume(int v) { (void)v; }
int PAS_GetFMVolume(void) { return 0; }
int PAS_GetCardInfo(int *b, int *c) { *b = 0; *c = 0; return PAS_Error; }
int PAS_SaveMusicVolume(void) { return PAS_Error; }
void PAS_RestoreMusicVolume(void) { }
unsigned PAS_DMAChannel = (unsigned)-1;

char *SOUNDSCAPE_ErrorString(int e) { (void)e; return "Ensoniq SoundScape not present."; }
int SOUNDSCAPE_Init(void) { return SOUNDSCAPE_Error; }
void SOUNDSCAPE_Shutdown(void) { }
unsigned SOUNDSCAPE_GetPlaybackRate(void) { return 0; }
int SOUNDSCAPE_SetMixMode(int mode) { return mode; }
void SOUNDSCAPE_StopPlayback(void) { }
int SOUNDSCAPE_GetCurrentPos(void) { return 0; }
int SOUNDSCAPE_BeginBufferedPlayback(char *b, int s, int n, unsigned r, int m, void (*f)(void))
	{ (void)b; (void)s; (void)n; (void)r; (void)m; (void)f; return SOUNDSCAPE_Error; }
int SOUNDSCAPE_GetCardInfo(int *b, int *c) { *b = 0; *c = 0; return SOUNDSCAPE_Error; }
int SOUNDSCAPE_GetMIDIPort(void) { return SOUNDSCAPE_Error; }
int SOUNDSCAPE_DMAChannel = -1;

char *GUSWAVE_ErrorString(int e) { (void)e; return "Gravis UltraSound not present."; }
int GUSWAVE_Init(int numvoices) { (void)numvoices; return GUSWAVE_Error; }
void GUSWAVE_Shutdown(void) { }
int GUSWAVE_KillAllVoices(void) { return GUSWAVE_Ok; }
void GUSWAVE_SetVolume(int volume) { (void)volume; }
int GUSWAVE_GetVolume(void) { return 0; }
int GUSWAVE_StartDemandFeedPlayback(void (*function)(char **ptr, unsigned long *length), int channels, int bits,
	int rate, int pitchoffset, int angle, int volume, int priority, unsigned long callbackval)
{
	(void)function; (void)channels; (void)bits; (void)rate; (void)pitchoffset; (void)angle;
	(void)volume; (void)priority; (void)callbackval;
	return GUSWAVE_Error;
}
char *GUS_ErrorString(int e) { (void)e; return "Gravis UltraSound not present."; }
int GUSMIDI_Init(void) { return GUS_Error; }
void GUSMIDI_Shutdown(void) { }
void GUSMIDI_ProgramChange(int c, int p) { (void)c; (void)p; }
void GUSMIDI_NoteOn(int c, int n, int v) { (void)c; (void)n; (void)v; }
void GUSMIDI_NoteOff(int c, int n, int v) { (void)c; (void)n; (void)v; }
void GUSMIDI_ControlChange(int c, int n, int v) { (void)c; (void)n; (void)v; }
void GUSMIDI_PitchBend(int c, int l, int m) { (void)c; (void)l; (void)m; }
void GUSMIDI_SetVolume(int v) { (void)v; }
int GUSMIDI_GetVolume(void) { return 0; }

char *SS_ErrorString(int e) { (void)e; return "Disney Sound Source not present."; }
int SS_Init(int soundcard) { (void)soundcard; return SS_Error; }
void SS_Shutdown(void) { }
void SS_StopPlayback(void) { }
int SS_SetMixMode(int mode) { return mode; }
int SS_BeginBufferedPlayback(char *b, int s, int n, void (*f)(void)) { (void)b; (void)s; (void)n; (void)f; return SS_Error; }

char *AWE32_ErrorString(int e) { (void)e; return "AWE32 not present."; }
int AWE32_Init(void) { return AWE32_Error; }
void AWE32_Shutdown(void) { }
void AWE32_NoteOff(int c, int k, int v) { (void)c; (void)k; (void)v; }
void AWE32_NoteOn(int c, int k, int v) { (void)c; (void)k; (void)v; }
void AWE32_PolyAftertouch(int c, int k, int p) { (void)c; (void)k; (void)p; }
void AWE32_ChannelAftertouch(int c, int p) { (void)c; (void)p; }
void AWE32_ControlChange(int c, int n, int v) { (void)c; (void)n; (void)v; }
void AWE32_ProgramChange(int c, int p) { (void)c; (void)p; }
void AWE32_PitchBend(int c, int l, int m) { (void)c; (void)l; (void)m; }

int MPU_Init(int addr) { (void)addr; return MPU_Error; }
int MPU_Reset(void) { return MPU_Error; }
void MPU_NoteOff(int c, int k, int v) { (void)c; (void)k; (void)v; }
void MPU_NoteOn(int c, int k, int v) { (void)c; (void)k; (void)v; }
void MPU_PolyAftertouch(int c, int k, int p) { (void)c; (void)k; (void)p; }
void MPU_ControlChange(int c, int n, int v) { (void)c; (void)n; (void)v; }
void MPU_ProgramChange(int c, int p) { (void)c; (void)p; }
void MPU_ChannelAftertouch(int c, int p) { (void)c; (void)p; }
void MPU_PitchBend(int c, int l, int m) { (void)c; (void)l; (void)m; }
