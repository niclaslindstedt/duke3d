/* SDL port: platform layer shared by the new files in sdl/ (no compat.h). */
#ifndef SDLPORT_SYS_H
#define SDLPORT_SYS_H

#include <stdint.h>

/* events: keyboard, mouse, window; called whenever the game waits or draws */
void sys_pumpevents(void);
uint32_t sys_ticks(void);                   /* milliseconds */
int  sys_getch(void);
int  sys_kbhit(void);

/* "interrupts": the timer thread and the audio callback run the DOS interrupt
   handlers (tasks, Sound Blaster IRQ) with this lock held; DisableInterrupts()
   takes it too, as cli did. */
void sys_lock(void);
void sys_unlock(void);
int  SDL_TryLockMutex_port(void);            /* 0 if the lock was taken */
void sys_enterinterrupt(void);               /* run a handler: lock, interrupts disabled */
void sys_leaveinterrupt(void);
void sys_markinterrupt(void);                /* after SDL_TryLockMutex_port() succeeded */

/* command line */
extern int _argc;
extern char **_argv;
int  sys_checkparm(const char *name);      /* index of -name or /name, 0 if absent */
const char *sys_parmvalue(const char *name);  /* -name=value / -name value, or NULL */
const char *sys_parmvalue_n(const char *name, int nth);

/* input_sdl.c */
void input_keyevent(int sdlscancode, int down, int repeat, int sym, int shift);
void input_mousemotion(int dx, int dy);
void input_mousebutton(int button, int down);
void input_mousewheel(int dy);
void input_releaseall(void);

/* mact.c: the keyboard state seen by the game */
void kb_event(int scancode, int down);
void kb_addascii(int ch);

#endif
