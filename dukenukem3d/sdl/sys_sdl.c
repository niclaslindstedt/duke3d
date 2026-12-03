/*
 * SDL port: program entry, the timer "interrupt" (Apogee's TASK_MAN), the
 * interrupt lock and the event loop.
 *
 * On DOS the game ran its 120 Hz timer (GAME.C:timerhandler, totalclock) and
 * the MIDI player from the PIT interrupt through TASK_MAN, and the Sound
 * Blaster IRQ mixed sound effects. Here a timer thread calls the scheduled
 * tasks at their rates and the SDL audio callback plays the role of the IRQ
 * (sdl/blaster_sdl.c). Both hold sys_lock() while they run, and the audio
 * library's DisableInterrupts()/RestoreInterrupts() take the same lock, so the
 * code that ran with interrupts disabled still excludes the handlers.
 */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <limits.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#include "sys_sdl.h"
#include "vid.h"

int _argc;
char **_argv;

/* GAME.C's "void main(int argc,char **argv)", renamed by Makefile.sdl */
extern void dukemain(int argc, char **argv);
extern void gameexit(char *t);
extern void setup_writedefaults(void);
extern unsigned char dos_textscreen[4000];

/* ---- the interrupt lock -------------------------------------------------- */

static SDL_mutex *intlock;

void sys_lock(void) { if (intlock) SDL_LockMutex(intlock); }
void sys_unlock(void) { if (intlock) SDL_UnlockMutex(intlock); }
int SDL_TryLockMutex_port(void) { return intlock ? SDL_TryLockMutex(intlock) : 0; }

/* The CPU's interrupt flag, per thread: set (interrupts disabled) while a
   thread holds the lock. The handler threads run with it set, like an ISR. */
static __thread int intdisabled;

#define IF_FLAG 0x200
/* audiolib/SOURCE/INTERRUP.H: "pushfd; cli" / "popfd" */
unsigned long DisableInterrupts(void)
{
	unsigned long flags = intdisabled ? 0 : IF_FLAG;
	if (!intdisabled) { sys_lock(); intdisabled = 1; }
	return flags;
}
void RestoreInterrupts(unsigned long flags)
{
	if ((flags & IF_FLAG) && intdisabled) { intdisabled = 0; sys_unlock(); }
	else if (!(flags & IF_FLAG) && !intdisabled) { sys_lock(); intdisabled = 1; }
}
/* _enable() / _disable(): sti / cli (sdl/compat.h) */
void sys_enable(void) { if (intdisabled) { intdisabled = 0; sys_unlock(); } }
void sys_disable(void) { if (!intdisabled) { sys_lock(); intdisabled = 1; } }
/* the handler threads */
void sys_enterinterrupt(void) { sys_lock(); intdisabled = 1; }
void sys_leaveinterrupt(void) { intdisabled = 0; sys_unlock(); }
void sys_markinterrupt(void) { intdisabled = 1; }

/* ---- TASK_MAN ------------------------------------------------------------ */

/* layout of `task` in TASK_MAN.H with the 32-bit long of the original code */
typedef struct task
{
	struct task *next;
	struct task *prev;
	void (*TaskService)(struct task *);
	void *data;
	int32_t rate;
	volatile int32_t count;
	int priority;
	int active;
} task;

#define MAXTASKS 16
typedef struct { task *t; uint64_t next; uint64_t period; int used; } tslot_t;
static tslot_t tslots[MAXTASKS];
static SDL_Thread *timerthread;
static volatile int timerrun;
static uint64_t perffreq;
volatile int TS_InInterrupt = 0;
volatile int sys_timerpaused = 0;   /* agent "pause": the PIT stops */

static uint64_t now_ticks(void) { return SDL_GetPerformanceCounter(); }

static void sleep_until(uint64_t when)
{
	uint64_t t = now_ticks();
	if (when > t)
	{
		uint64_t ns = (when - t) * 1000000000ULL / perffreq;
		struct timespec ts;
		if (ns > 2000000) ns = 2000000;   /* wake at least every 2 ms (new tasks, rate changes) */
		ts.tv_sec = 0; ts.tv_nsec = (long)ns;
		nanosleep(&ts, NULL);
	}
}

static int timer_main(void *arg)
{
	(void)arg;
	while (timerrun)
	{
		uint64_t t = now_ticks(), earliest = UINT64_MAX;
		int i;
		sys_enterinterrupt();
		for (i = 0; i < MAXTASKS; i++)
		{
			tslot_t *s = &tslots[i];
			if (!s->used || !s->t->active) continue;
			if (sys_timerpaused) { s->next = t + s->period; if (s->next < earliest) earliest = s->next; continue; }
			/* run every period that has passed; skip ahead after a long stall */
			if (t >= s->next)
			{
				int n = 0;
				while (t >= s->next && n < 8 && s->used)
				{
					TS_InInterrupt = 1;
					s->t->count++;
					s->t->TaskService(s->t);
					TS_InInterrupt = 0;
					s->next += s->period;
					n++;
				}
				if (s->used && t >= s->next) s->next = t + s->period;
			}
			if (s->used && s->next < earliest) earliest = s->next;
		}
		sys_leaveinterrupt();
		if (earliest == UINT64_MAX) earliest = t + perffreq / 500;
		sleep_until(earliest);
	}
	return 0;
}

static void timer_start(void)
{
	if (timerthread) return;
	perffreq = SDL_GetPerformanceFrequency();
	timerrun = 1;
	timerthread = SDL_CreateThread(timer_main, "dosint", NULL);
}

task *TS_ScheduleTask(void (*Function)(task *), int rate, int priority, void *data)
{
	int i;
	task *t;
	if (rate <= 0) rate = 1;
	sys_lock();
	for (i = 0; i < MAXTASKS; i++) if (!tslots[i].used) break;
	if (i == MAXTASKS) { sys_unlock(); return NULL; }
	t = (task *)calloc(1, sizeof(task));
	t->TaskService = Function;
	t->data = data;
	t->rate = rate;
	t->priority = priority;
	t->active = 0;
	if (!perffreq) perffreq = SDL_GetPerformanceFrequency();
	tslots[i].t = t;
	tslots[i].period = perffreq / (uint64_t)rate;
	tslots[i].next = now_ticks() + tslots[i].period;
	tslots[i].used = 1;
	sys_unlock();
	timer_start();
	return t;
}

int TS_Terminate(task *t)
{
	int i;
	sys_lock();
	for (i = 0; i < MAXTASKS; i++)
		if (tslots[i].used && tslots[i].t == t)
		{
			tslots[i].used = 0;
			free(t);
			break;
		}
	sys_unlock();
	return 0;
}

void TS_Dispatch(void)
{
	int i;
	sys_lock();
	for (i = 0; i < MAXTASKS; i++)
		if (tslots[i].used && !tslots[i].t->active)
		{
			tslots[i].t->active = 1;
			tslots[i].next = now_ticks() + tslots[i].period;
		}
	sys_unlock();
}

void TS_SetTaskRate(task *t, int rate)
{
	int i;
	if (rate <= 0) rate = 1;
	sys_lock();
	for (i = 0; i < MAXTASKS; i++)
		if (tslots[i].used && tslots[i].t == t)
		{
			t->rate = rate;
			tslots[i].period = perffreq / (uint64_t)rate;
		}
	sys_unlock();
}

void TS_Shutdown(void)
{
	int i;
	sys_lock();
	for (i = 0; i < MAXTASKS; i++)
		if (tslots[i].used) { tslots[i].used = 0; free(tslots[i].t); }
	sys_unlock();
}

int TS_LockMemory(void) { return 0; }
void TS_UnlockMemory(void) { }

/* ---- events -------------------------------------------------------------- */

static uint32_t lastpump;

uint32_t sys_ticks(void) { return SDL_GetTicks(); }

void sys_pumpevents(void)
{
	SDL_Event e;
	lastpump = SDL_GetTicks();
	while (SDL_PollEvent(&e))
	{
		switch (e.type)
		{
			case SDL_QUIT:
			{   /* closing the window: as quitting from the menu (GAME.C:gameexit) */
				static int quitting;
				if (!quitting) { quitting = 1; gameexit(" "); }
				break;
			}
			case SDL_KEYDOWN:
			case SDL_KEYUP:
			{
				SDL_Keymod m = SDL_GetModState();
				int down = (e.type == SDL_KEYDOWN);
				if (down && (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) &&
					(m & (KMOD_ALT | KMOD_GUI)))
				{
					vid_togglefullscreen();
					break;
				}
#if defined(__APPLE__)
				if (down && e.key.keysym.sym == SDLK_q && (m & KMOD_GUI)) { gameexit(" "); break; }
#endif
				input_keyevent(e.key.keysym.scancode, down, e.key.repeat, e.key.keysym.sym,
				               (m & KMOD_SHIFT) != 0);
				break;
			}
			case SDL_MOUSEMOTION:
				input_mousemotion(e.motion.xrel, e.motion.yrel);
				break;
			case SDL_MOUSEBUTTONDOWN:
			case SDL_MOUSEBUTTONUP:
				input_mousebutton(e.button.button, e.type == SDL_MOUSEBUTTONDOWN);
				break;
			case SDL_MOUSEWHEEL:
				input_mousewheel(e.wheel.y);
				break;
			case SDL_WINDOWEVENT:
				if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) { input_releaseall(); vid_grabmouse(0); }
				if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) vid_grabmouse(1);
				break;
		}
	}
	vid_refresh();
	vid_idle();
}

/* called from code that might loop for a while without drawing */
void sys_pumpsometimes(void)
{
	if (SDL_GetTicks() - lastpump >= 8) sys_pumpevents();
}

extern int KB_KeyWaiting(void);
extern char KB_Getch(void);

int sys_kbhit(void) { sys_pumpevents(); return KB_KeyWaiting(); }

int sys_getch(void)
{
	while (!KB_KeyWaiting()) { sys_pumpevents(); SDL_Delay(5); }
	return (unsigned char)KB_Getch();
}

/* ---- command line ------------------------------------------------------- */

/* a copy of the command line: MMULTI.C:initmultiplayers() strtok()s _argv */
static int argc0;
static char **argv0;

int sys_checkparm(const char *name)
{
	int i;
	size_t n = strlen(name);
	for (i = 1; i < argc0; i++)
		if ((argv0[i][0] == '-' || argv0[i][0] == '/') && !strncasecmp(argv0[i] + 1, name, n) &&
		    (argv0[i][1 + n] == 0 || argv0[i][1 + n] == '='))
			return i;
	return 0;
}

/* "-name value" or "-name=value" (use the second form for values that start
   with '/': GAME.C:checkcommandline() takes those for its own /options) */
const char *sys_parmvalue(const char *name)
{
	int i = sys_checkparm(name);
	const char *eq;
	if (!i) return NULL;
	eq = strchr(argv0[i], '=');
	if (eq) return eq + 1;
	return (i + 1 < argc0) ? argv0[i + 1] : NULL;
}

/* the n-th "-name=value" / "-name value" (for options that can repeat) */
const char *sys_parmvalue_n(const char *name, int nth)
{
	int i;
	size_t n = strlen(name);
	for (i = 1; i < argc0; i++)
		if ((argv0[i][0] == '-' || argv0[i][0] == '/') && !strncasecmp(argv0[i] + 1, name, n) &&
		    (argv0[i][1 + n] == 0 || argv0[i][1 + n] == '='))
		{
			if (nth-- > 0) continue;
			if (argv0[i][1 + n] == '=') return argv0[i] + 2 + n;
			return (i + 1 < argc0) ? argv0[i + 1] : NULL;
		}
	return NULL;
}

/* ---- startup / exit -------------------------------------------------------- */

/* DOS text mode screen (DUKE3D.BIN at exit, the startup banner) on a terminal */
static void print_textscreen(void)
{
	static const int ansi[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };
	int x, y, any = 0, lasty = -1;
	for (x = 0; x < 4000; x += 2) if (dos_textscreen[x] > ' ') { any = 1; break; }
	if (!any || !isatty(1) || getenv("DUKE3D_NOTEXTSCREEN")) return;
	for (y = 0; y < 25; y++)
		for (x = 0; x < 80; x++)
			if (dos_textscreen[(y * 80 + x) * 2] > ' ') lasty = y;
	fputs("\n", stdout);
	for (y = 0; y <= lasty; y++)
	{
		for (x = 0; x < 80; x++)
		{
			unsigned char c = dos_textscreen[(y * 80 + x) * 2], a = dos_textscreen[(y * 80 + x) * 2 + 1];
			const char *s;
			static const char *cp437[128] = {
				"Ç","ü","é","â","ä","à","å","ç","ê","ë","è","ï","î","ì","Ä","Å","É","æ","Æ","ô","ö","ò","û","ù","ÿ","Ö","Ü","¢","£","¥","₧","ƒ",
				"á","í","ó","ú","ñ","Ñ","ª","º","¿","⌐","¬","½","¼","¡","«","»","░","▒","▓","│","┤","╡","╢","╖","╕","╣","║","╗","╝","╜","╛","┐",
				"└","┴","┬","├","─","┼","╞","╟","╚","╔","╩","╦","╠","═","╬","╧","╨","╤","╥","╙","╘","╒","╓","╫","╪","┘","┌","█","▄","▌","▐","▀",
				"α","ß","Γ","π","Σ","σ","µ","τ","Φ","Θ","Ω","δ","∞","φ","ε","∩","≡","±","≥","≤","⌠","⌡","÷","≈","°","∙","·","√","ⁿ","²","■"," " };
			char one[2] = { 0, 0 };
			if (c >= 128) s = cp437[c - 128];
			else { one[0] = (char)((c < 32) ? ' ' : c); s = one; }
			printf("\033[%d;%d%sm%s", 30 + ansi[a & 7], 40 + ansi[(a >> 4) & 7], (a & 8) ? ";1" : "", s);
		}
		printf("\033[0m\n");
	}
	fflush(stdout);
}

static void sys_atexit(void)
{
	timerrun = 0;
	if (timerthread) { SDL_WaitThread(timerthread, NULL); timerthread = NULL; }
	vid_shutdown();
	print_textscreen();
	SDL_Quit();
}

/* the game data directory: -game <dir>, $DUKE3D_DATA, <executable dir>/data
   (data-shareware for the shareware build), or the current directory */
#ifndef SDLPORT_DATADIR
#define SDLPORT_DATADIR "data"
#endif
static void enter_datadir(const char *argv0)
{
	char exe[PATH_MAX], dir[PATH_MAX + 8];
	const char *d = sys_parmvalue("game");
	if (!d) d = getenv("DUKE3D_DATA");
	if (d) { if (chdir(d) != 0) { fprintf(stderr, "cannot enter %s\n", d); exit(1); } return; }
	exe[0] = 0;
#if defined(__APPLE__)
	{
		uint32_t size = sizeof(exe);
		char tmp[PATH_MAX];
		if (_NSGetExecutablePath(tmp, &size) == 0 && realpath(tmp, exe) == NULL) exe[0] = 0;
	}
#else
	{
		ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
		if (n > 0) exe[n] = 0; else exe[0] = 0;
	}
#endif
	if (!exe[0] && argv0 && realpath(argv0, exe) == NULL) exe[0] = 0;
	if (exe[0])
	{
		char *slash = strrchr(exe, '/');
		if (slash) *slash = 0;
		snprintf(dir, sizeof(dir), "%s/%s", exe, SDLPORT_DATADIR);
		if (access(dir, F_OK) == 0 && chdir(dir) == 0) return;
	}
}

int main(int argc, char **argv)
{
	int i;
	_argc = argc;
	_argv = argv;
	argc0 = argc;
	argv0 = (char **)calloc((size_t)argc + 1, sizeof(char *));
	for (i = 0; i < argc; i++) argv0[i] = strdup(argv[i]);
	setvbuf(stdout, NULL, _IOLBF, 0);
	enter_datadir(argv[0]);
	/* no window: SDL's dummy video driver, so no display is needed (headless Linux, CI) */
	if (vid_hidden() && !getenv("SDL_VIDEODRIVER")) setenv("SDL_VIDEODRIVER", "dummy", 1);

	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0)
	{
		fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
		return 1;
	}
	intlock = SDL_CreateMutex();
	atexit(sys_atexit);

	setup_writedefaults();
	dukemain(argc, argv);
	return 0;
}
