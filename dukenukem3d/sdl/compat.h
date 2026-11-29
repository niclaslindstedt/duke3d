/*
 * SDL port: compatibility header for building the original Duke Nukem 3D,
 * Build engine and Apogee Sound System sources with a modern C compiler on
 * 64-bit macOS and Linux.
 *
 * Makefile.sdl force-includes this file (-include sdl/compat.h) before every
 * original source file. It
 *   - includes every C library header those files use, so later #includes of
 *     them are no-ops,
 *   - declares stand-ins for the DOS / Watcom C runtime (sdl/dos.c),
 *   - and finally makes `long` a 32-bit type, as it was with Watcom C on DOS.
 *     The original code depends on 32-bit long everywhere: map and art file
 *     structures, fixed-point overflow, random number generators, network and
 *     savegame layouts. Variables that hold pointers were changed to intptr_t
 *     where needed (marked "SDL port" in the sources).
 *
 * New code in sdl/ is NOT compiled with this header (except the files that
 * include the original game headers, which include it explicitly).
 */
#ifndef SDLPORT_COMPAT_H
#define SDLPORT_COMPAT_H

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include <math.h>
#include <limits.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/types.h>
#include <sys/stat.h>

/* ---- Watcom / DOS keywords ---------------------------------------------- */
#define __interrupt
#define _interrupt
#define interrupt
#define __far
#define _far
#define far
#define __near
#define _near
#define near
#define __loadds
#define __saveregs
#define __cdecl
#define _cdecl
#define __pascal

/* ---- file access ---------------------------------------------------------- */
#define O_BINARY 0
#define O_TEXT   0
#define S_IREAD  S_IRUSR
#define S_IWRITE S_IWUSR
#ifndef _MAX_PATH
#define _MAX_PATH 260
#endif

/* open()/fopen() that, like DOS, ignore the case of the file name */
int   dos_open(const char *path, int flags, ...);
FILE *dos_fopen(const char *path, const char *mode);
int   dos_access(const char *path, int mode);
#define open(...)  dos_open(__VA_ARGS__)
#define fopen(p,m) dos_fopen(p,m)
#define access(p,m) dos_access(p,m)

int filelength(int handle);

#define _A_NORMAL 0x00
#define _A_RDONLY 0x01
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04
#define _A_VOLID  0x08
#define _A_SUBDIR 0x10
#define _A_ARCH   0x20
struct find_t
{
	char reserved[21];
	char attrib;
	unsigned short wr_time, wr_date;
	unsigned int size;
	char name[13];
	/* SDL port: state of the directory scan */
	void *dir;
	char pattern[64];
	unsigned attrmask;
};
unsigned _dos_findfirst(const char *pattern, unsigned attrib, struct find_t *f);
unsigned _dos_findnext(struct find_t *f);
unsigned _dos_findclose(struct find_t *f);

/* ---- strings ------------------------------------------------------------- */
#define stricmp  strcasecmp
#define strcmpi  strcasecmp
#define strnicmp strncasecmp
int   memicmp(const void *a, const void *b, size_t n);
char *strupr(char *s);
char *strlwr(char *s);
char *ltoa(int value, char *buf, int radix);
char *itoa(int value, char *buf, int radix);
char *ultoa(unsigned int value, char *buf, int radix);

/* printf family that understands "%ld" with a 32-bit long (see top of file) */
int dos_printf(const char *fmt, ...);
int dos_fprintf(FILE *f, const char *fmt, ...);
int dos_sprintf(char *buf, const char *fmt, ...);
int dos_vsprintf(char *buf, const char *fmt, va_list ap);
int dos_vfprintf(FILE *f, const char *fmt, va_list ap);
#define printf   dos_printf
#define fprintf  dos_fprintf
#define sprintf  dos_sprintf
#define vsprintf dos_vsprintf
#define vfprintf dos_vfprintf

/* ENGINE.C's allocator; SRC/CACHE1D.C calls it without a declaration, which
   would truncate the returned pointer */
void *kmalloc(size_t size);
void kfree(void *buffer);

/* Watcom's <stdlib.h> has min() and max() macros */
#ifndef max
#define max(a,b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef min
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif

/* ---- console ----------------------------------------------------------- */
int getch(void);
int kbhit(void);

/* ---- memory, interrupts, ports --------------------------------------------- */
#define FP_OFF(p) ((intptr_t)(p))
#define FP_SEG(p) 0
#define MK_FP(s,o) ((void *)(intptr_t)(o))
void sys_enable(void);
void sys_disable(void);
#define _disable() sys_disable()
#define _enable()  sys_enable()
#ifdef SDLPORT_OPL_PORTS
/* AL_MIDI.C talks to the OPL2/OPL3 FM chip through its I/O ports: sdl/opl.c */
void opl_outp(int port, int value);
int  opl_inp(int port);
#define outp(p,v)  opl_outp(p,v)
#define inp(p)     opl_inp(p)
#else
#define outp(p,v)  ((void)(p),(void)(v))
#define inp(p)     ((void)(p),0)
#endif
#define outpw(p,v) ((void)(p),(void)(v))
#define inpw(p)    ((void)(p),0)

struct DWORDREGS { unsigned int eax, ebx, ecx, edx, esi, edi, cflag; };
struct WORDREGS  { unsigned short ax, _1, bx, _2, cx, _3, dx, _4, si, _5, di, _6, cflag; };
struct BYTEREGS  { unsigned char al, ah, _1, _2, bl, bh, _3, _4, cl, ch, _5, _6, dl, dh, _7, _8; };
union REGS { struct DWORDREGS x; struct WORDREGS w; struct BYTEREGS h; };
struct SREGS { unsigned short es, cs, ss, ds, fs, gs; };
#define _REGS REGS
#define _SREGS SREGS
int int386(int intno, union REGS *in, union REGS *out);
int int386x(int intno, union REGS *in, union REGS *out, struct SREGS *s);
void segread(struct SREGS *s);

/* DOS text mode screen (0xb8000) as a plain buffer; shown on stdout at exit */
extern unsigned char dos_textscreen[4000];

/* Duke's FUNCT.H is included once before struct player_struct is defined;
   Watcom took the prototypes' struct as the later one, C99 compilers make it
   a different (prototype scope) type unless the tag is declared first. */
struct player_struct;

/* names that the C library now uses as well */
#define sync sdlport_sync   /* Duke's input sync[MAXPLAYERS]; unistd.h has sync() */
#define cdecl

/* ---- 32-bit long, as with Watcom C/C++ on DOS ---------------------------- */
#define long int

#endif
