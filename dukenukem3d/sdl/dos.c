/*
 * SDL port: stand-ins for the DOS / Watcom C runtime functions that the
 * original sources use (declared in sdl/compat.h). Not compiled with
 * compat.h, so `long` is the native type here.
 */
#define _GNU_SOURCE   /* FNM_CASEFOLD */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <fnmatch.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "sys_sdl.h"

/* ---- file names: DOS ignores case --------------------------------------- */

/* If `path` does not exist, look for a directory entry that differs only in
   case (each component). Writes the result to out. Returns 1 if found. */
static int find_nocase(const char *path, char *out, size_t outsize)
{
	char dir[1024], rest[1024];
	const char *p;
	struct stat st;

	if (stat(path, &st) == 0) { snprintf(out, outsize, "%s", path); return 1; }

	/* walk the components */
	if (path[0] == '/') { snprintf(dir, sizeof(dir), "/"); p = path + 1; }
	else { snprintf(dir, sizeof(dir), "."); p = path; }
	while (*p)
	{
		const char *slash = strchr(p, '/');
		size_t n = slash ? (size_t)(slash - p) : strlen(p);
		char comp[256], next[1024];
		DIR *d;
		struct dirent *e;
		int found = 0;

		if (n >= sizeof(comp)) return 0;
		memcpy(comp, p, n); comp[n] = 0;
		snprintf(next, sizeof(next), "%s/%s", dir, comp);
		if (stat(next, &st) != 0)
		{
			if ((d = opendir(dir)) == NULL) return 0;
			while ((e = readdir(d)) != NULL)
				if (strcasecmp(e->d_name, comp) == 0)
				{
					snprintf(next, sizeof(next), "%s/%s", dir, e->d_name);
					found = 1;
					break;
				}
			closedir(d);
			if (!found) return 0;
		}
		snprintf(rest, sizeof(rest), "%s", next);
		snprintf(dir, sizeof(dir), "%s", rest);
		p += n;
		while (*p == '/') p++;
	}
	if (strncmp(dir, "./", 2) == 0) snprintf(out, outsize, "%s", dir + 2);
	else snprintf(out, outsize, "%s", dir);
	return 1;
}

/* DOS paths use backslashes */
static void unixpath(const char *in, char *out, size_t outsize)
{
	size_t i;
	for (i = 0; in[i] && i + 1 < outsize; i++) out[i] = (in[i] == '\\') ? '/' : in[i];
	out[i] = 0;
}

int dos_open(const char *path, int flags, ...)
{
	char p[1024], f[1024];
	int mode = 0;
	if (flags & O_CREAT)
	{
		va_list ap;
		va_start(ap, flags);
		mode = va_arg(ap, int);
		va_end(ap);
	}
	unixpath(path, p, sizeof(p));
	if (find_nocase(p, f, sizeof(f))) return open(f, flags, mode ? mode : 0644);
	return open(p, flags, mode ? mode : 0644);
}

FILE *dos_fopen(const char *path, const char *mode)
{
	char p[1024], f[1024];
	unixpath(path, p, sizeof(p));
	if (find_nocase(p, f, sizeof(f))) return fopen(f, mode);
	return fopen(p, mode);
}

int dos_access(const char *path, int mode)
{
	char p[1024], f[1024];
	unixpath(path, p, sizeof(p));
	if (find_nocase(p, f, sizeof(f))) return access(f, mode);
	return access(p, mode);
}

int filelength(int handle)
{
	struct stat st;
	if (fstat(handle, &st) != 0) return -1;
	return (int)st.st_size;
}

/* ---- _dos_findfirst / _dos_findnext ------------------------------------- */

struct find_t
{
	char reserved[21];
	char attrib;
	unsigned short wr_time, wr_date;
	unsigned int size;
	char name[13];
	void *dir;
	char pattern[64];
	unsigned attrmask;
};

unsigned _dos_findnext(struct find_t *f)
{
	struct dirent *e;
	struct stat st;
	DIR *d = (DIR *)f->dir;
	if (!d) return 1;
	while ((e = readdir(d)) != NULL)
	{
		int isdir;
		if (strlen(e->d_name) > 12) continue;  /* 8.3 names only */
		if (fnmatch(f->pattern, e->d_name, FNM_CASEFOLD) != 0) continue;
		if (stat(e->d_name, &st) != 0) continue;
		isdir = S_ISDIR(st.st_mode);
		if (isdir && !(f->attrmask & 0x10)) continue;
		if (!isdir && (f->attrmask & 0x10) && f->attrmask != 0x10) { }
		snprintf(f->name, sizeof(f->name), "%s", e->d_name);
		{   /* DOS shows upper case names */
			char *c;
			for (c = f->name; *c; c++) *c = (char)toupper((unsigned char)*c);
		}
		f->attrib = isdir ? 0x10 : 0x20;
		f->size = (unsigned int)st.st_size;
		{
			struct tm *t = localtime(&st.st_mtime);
			f->wr_time = (unsigned short)((t->tm_hour << 11) | (t->tm_min << 5) | (t->tm_sec >> 1));
			f->wr_date = (unsigned short)(((t->tm_year - 80) << 9) | ((t->tm_mon + 1) << 5) | t->tm_mday);
		}
		return 0;
	}
	closedir(d);
	f->dir = NULL;
	return 1;
}

unsigned _dos_findfirst(const char *pattern, unsigned attrib, struct find_t *f)
{
	memset(f, 0, sizeof(*f));
	unixpath(pattern, f->pattern, sizeof(f->pattern));
	f->attrmask = attrib;
	f->dir = opendir(".");
	return _dos_findnext(f);
}

unsigned _dos_findclose(struct find_t *f)
{
	if (f->dir) closedir((DIR *)f->dir);
	f->dir = NULL;
	return 0;
}

/* ---- strings ------------------------------------------------------------- */

int memicmp(const void *a, const void *b, size_t n)
{
	const unsigned char *p = a, *q = b;
	for (; n; n--, p++, q++)
	{
		int d = tolower(*p) - tolower(*q);
		if (d) return d;
	}
	return 0;
}

char *strupr(char *s) { char *c; for (c = s; *c; c++) *c = (char)toupper((unsigned char)*c); return s; }
char *strlwr(char *s) { char *c; for (c = s; *c; c++) *c = (char)tolower((unsigned char)*c); return s; }

char *ultoa(unsigned int value, char *buf, int radix)
{
	char tmp[40];
	int i = 0, j = 0;
	if (radix < 2 || radix > 36) radix = 10;
	do { int d = (int)(value % (unsigned)radix); tmp[i++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); value /= (unsigned)radix; } while (value);
	while (i) buf[j++] = tmp[--i];
	buf[j] = 0;
	return buf;
}

char *ltoa(int value, char *buf, int radix)
{
	if (radix == 10 && value < 0) { buf[0] = '-'; ultoa((unsigned int)(-(int64_t)value), buf + 1, radix); return buf; }
	return ultoa((unsigned int)value, buf, radix);
}

char *itoa(int value, char *buf, int radix) { return ltoa(value, buf, radix); }

/* ---- printf: "%ld" with a 32-bit long ------------------------------------- */

/* drop the 'l' length modifier (long is int in the original code) */
static const char *fixfmt(const char *fmt, char *buf, size_t size)
{
	size_t o = 0;
	const char *p = fmt;
	if (!strchr(fmt, 'l')) return fmt;
	while (*p && o + 1 < size)
	{
		if (*p == '%')
		{
			buf[o++] = *p++;
			if (*p == '%') { buf[o++] = *p++; continue; }
			while (*p && strchr("-+ #0123456789.*", *p) && o + 1 < size) buf[o++] = *p++;
			while (*p == 'l') p++;
			continue;
		}
		buf[o++] = *p++;
	}
	buf[o] = 0;
	return buf;
}

int dos_vfprintf(FILE *f, const char *fmt, va_list ap)
{
	char b[4096];
	return vfprintf(f, fixfmt(fmt, b, sizeof(b)), ap);
}

int dos_vsprintf(char *buf, const char *fmt, va_list ap)
{
	char b[4096];
	return vsprintf(buf, fixfmt(fmt, b, sizeof(b)), ap);
}

int dos_printf(const char *fmt, ...)
{
	va_list ap; int r;
	va_start(ap, fmt); r = dos_vfprintf(stdout, fmt, ap); va_end(ap);
	return r;
}

int dos_fprintf(FILE *f, const char *fmt, ...)
{
	va_list ap; int r;
	va_start(ap, fmt); r = dos_vfprintf(f, fmt, ap); va_end(ap);
	return r;
}

int dos_sprintf(char *buf, const char *fmt, ...)
{
	va_list ap; int r;
	va_start(ap, fmt); r = dos_vsprintf(buf, fmt, ap); va_end(ap);
	return r;
}

/* ---- console, BIOS/DOS interrupts ------------------------------------------- */

int getch(void) { return sys_getch(); }
int kbhit(void) { return sys_kbhit(); }

/* union REGS / struct SREGS as in compat.h; no BIOS or DOS services exist,
   so every call reports failure through the carry flag */
struct DWORDREGS { unsigned int eax, ebx, ecx, edx, esi, edi, cflag; };
union REGS { struct DWORDREGS x; };
int int386(int intno, union REGS *in, union REGS *out)
{
	(void)intno;
	if (out != in) *out = *in;
	out->x.cflag = 1;
	return 0;
}
int int386x(int intno, union REGS *in, union REGS *out, void *s)
{
	(void)s;
	return int386(intno, in, out);
}
void segread(void *s) { memset(s, 0, 12); }

unsigned char dos_textscreen[4000];

int32_t sdlport_microseconds(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int32_t)((int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000);
}
