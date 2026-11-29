/*
 * SDL port: replacement for MACT's SCRIPLIB (source/SCRIPLIB.H), the reader
 * and writer of DUKE3D.CFG: [Section] lines followed by Entry = value lines,
 * values being numbers or "quoted strings" (key definitions have two), and
 * ';' comments. Entries keep their order, so a saved file looks like the one
 * that was read. Compiled like the game code (sdl/compat.h).
 */
#include "duke3d.h"
#include "sys_sdl.h"

typedef struct { char *name, *value; } sentry;   /* value NULL: comment / blank line in name */
typedef struct { char *name; sentry *e; int n, cap; } ssection;
typedef struct { ssection *s; int n, cap; int used; } sscript;

#define MAXSCRIPTS 8
static sscript scripts[MAXSCRIPTS];

static char *dupstr(const char *s) { char *d = (char *)malloc(strlen(s) + 1); strcpy(d, s); return d; }

static char *trim(char *s)
{
	char *e;
	while (*s == ' ' || *s == '\t') s++;
	e = s + strlen(s);
	while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
	return s;
}

static sscript *get(int32 h) { return (h >= 0 && h < MAXSCRIPTS && scripts[h].used) ? &scripts[h] : NULL; }

static ssection *findsection(sscript *sc, const char *name, int create)
{
	int i;
	for (i = 0; i < sc->n; i++) if (!stricmp(sc->s[i].name, name)) return &sc->s[i];
	if (!create) return NULL;
	if (sc->n == sc->cap) { sc->cap = sc->cap ? sc->cap * 2 : 8; sc->s = (ssection *)realloc(sc->s, sc->cap * sizeof(ssection)); }
	memset(&sc->s[sc->n], 0, sizeof(ssection));
	sc->s[sc->n].name = dupstr(name);
	return &sc->s[sc->n++];
}

static sentry *addentry(ssection *se, const char *name, const char *value)
{
	if (se->n == se->cap) { se->cap = se->cap ? se->cap * 2 : 16; se->e = (sentry *)realloc(se->e, se->cap * sizeof(sentry)); }
	se->e[se->n].name = dupstr(name);
	se->e[se->n].value = value ? dupstr(value) : NULL;
	return &se->e[se->n++];
}

static sentry *findentry(ssection *se, const char *name)
{
	int i;
	if (!se) return NULL;
	for (i = 0; i < se->n; i++) if (se->e[i].value && !stricmp(se->e[i].name, name)) return &se->e[i];
	return NULL;
}

static void setentry(int32 h, char *sectionname, char *entryname, const char *value)
{
	sscript *sc = get(h);
	ssection *se;
	sentry *e;
	if (!sc) return;
	se = findsection(sc, sectionname, 1);
	e = findentry(se, entryname);
	if (e) { free(e->value); e->value = dupstr(value); }
	else addentry(se, entryname, value);
}

int32 SCRIPT_Init(char *name)
{
	int32 i;
	(void)name;
	for (i = 0; i < MAXSCRIPTS; i++)
		if (!scripts[i].used) { memset(&scripts[i], 0, sizeof(sscript)); scripts[i].used = 1; return i; }
	Error("SCRIPT_Init: too many scripts");
	return -1;
}

void SCRIPT_Free(int32 scripthandle)
{
	sscript *sc = get(scripthandle);
	int i, j;
	if (!sc) return;
	for (i = 0; i < sc->n; i++)
	{
		for (j = 0; j < sc->s[i].n; j++) { free(sc->s[i].e[j].name); free(sc->s[i].e[j].value); }
		free(sc->s[i].e); free(sc->s[i].name);
	}
	free(sc->s);
	memset(sc, 0, sizeof(*sc));
}

int32 SCRIPT_Parse(char *data, int32 length, char *name)
{
	int32 h = SCRIPT_Init(name);
	sscript *sc = get(h);
	ssection *cur = NULL;
	char *buf = (char *)malloc(length + 1), *line, *next;
	memcpy(buf, data, length);
	buf[length] = 0;
	for (line = buf; line && *line; line = next)
	{
		char *p, *eq;
		next = strchr(line, '\n');
		if (next) *next++ = 0;
		p = trim(line);
		if (*p == '[')
		{
			char *e = strchr(p, ']');
			if (e) *e = 0;
			cur = findsection(sc, p + 1, 1);
			continue;
		}
		if (!cur) cur = findsection(sc, "", 1);
		if (*p == 0 || *p == ';' || (eq = strchr(p, '=')) == NULL)
		{
			addentry(cur, p, NULL);   /* comment or blank: kept for SCRIPT_Save */
			continue;
		}
		*eq = 0;
		addentry(cur, trim(p), trim(eq + 1));
	}
	free(buf);
	return h;
}

int32 SCRIPT_Load(char *filename)
{
	FILE *f = fopen(filename, "rb");
	long len;
	char *data;
	int32 h;
	if (!f) return SCRIPT_Init(filename);
	fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
	data = (char *)malloc(len + 1);
	if (fread(data, 1, len, f) != (size_t)len) len = 0;
	fclose(f);
	h = SCRIPT_Parse(data, len, filename);
	free(data);
	{   /* SDL port: -cfg=Entry=value on the command line overrides an entry of
	       DUKE3D.CFG, as if the file said so (SCRIPT_Save keeps the value) */
		int i, k;
		const char *o;
		for (i = 0; (o = sys_parmvalue_n("cfg", i)) != NULL; i++)
		{
			char name[128];
			const char *eq = strchr(o, '=');
			sscript *sc = get(h);
			if (!eq || eq - o >= (int)sizeof(name)) continue;
			memcpy(name, o, eq - o); name[eq - o] = 0;
			for (k = 0; k < sc->n; k++)
			{
				sentry *e = findentry(&sc->s[k], name);
				if (e) { free(e->value); e->value = dupstr(eq + 1); break; }
			}
		}
	}
	return h;
}

void SCRIPT_Save(int32 scripthandle, char *filename)
{
	sscript *sc = get(scripthandle);
	FILE *f;
	int i, j;
	if (!sc || (f = fopen(filename, "wb")) == NULL) return;
	for (i = 0; i < sc->n; i++)
	{
		if (sc->s[i].name[0]) fprintf(f, "[%s]\r\n", sc->s[i].name);
		for (j = 0; j < sc->s[i].n; j++)
		{
			sentry *e = &sc->s[i].e[j];
			if (e->value) fprintf(f, "%s = %s\r\n", e->name, e->value);
			else fprintf(f, "%s\r\n", e->name);
		}
	}
	fclose(f);
}

int32 SCRIPT_NumberSections(int32 scripthandle)
{
	sscript *sc = get(scripthandle);
	return sc ? sc->n : 0;
}

char *SCRIPT_Section(int32 scripthandle, int32 which)
{
	sscript *sc = get(scripthandle);
	return (sc && which >= 0 && which < sc->n) ? sc->s[which].name : "";
}

int32 SCRIPT_NumberEntries(int32 scripthandle, char *sectionname)
{
	sscript *sc = get(scripthandle);
	ssection *se = sc ? findsection(sc, sectionname, 0) : NULL;
	int i, n = 0;
	if (!se) return 0;
	for (i = 0; i < se->n; i++) if (se->e[i].value) n++;
	return n;
}

char *SCRIPT_Entry(int32 scripthandle, char *sectionname, int32 which)
{
	sscript *sc = get(scripthandle);
	ssection *se = sc ? findsection(sc, sectionname, 0) : NULL;
	int i, n = 0;
	if (!se) return "";
	for (i = 0; i < se->n; i++)
		if (se->e[i].value) { if (n == which) return se->e[i].name; n++; }
	return "";
}

char *SCRIPT_GetRaw(int32 scripthandle, char *sectionname, char *entryname)
{
	sscript *sc = get(scripthandle);
	sentry *e = sc ? findentry(findsection(sc, sectionname, 0), entryname) : NULL;
	return e ? e->value : NULL;
}

	/* copies the n-th "quoted string" (or the bare value) of raw */
static const char *quoted(const char *raw, char *dest, int n)
{
	const char *p = raw;
	int i;
	for (i = 0; i <= n; i++)
	{
		const char *q;
		while (*p && *p != '"') p++;
		if (!*p) { if (i == 0 && n == 0) { strcpy(dest, raw); return p; } return NULL; }
		q = strchr(p + 1, '"');
		if (!q) q = p + strlen(p);
		if (i == n) { memcpy(dest, p + 1, q - p - 1); dest[q - p - 1] = 0; }
		p = *q ? q + 1 : q;
	}
	return p;
}

void SCRIPT_GetString(int32 scripthandle, char *sectionname, char *entryname, char *dest)
{
	char *raw = SCRIPT_GetRaw(scripthandle, sectionname, entryname);
	if (raw) quoted(raw, dest, 0);
}

void SCRIPT_GetDoubleString(int32 scripthandle, char *sectionname, char *entryname, char *dest1, char *dest2)
{
	char *raw = SCRIPT_GetRaw(scripthandle, sectionname, entryname);
	if (!raw) return;
	quoted(raw, dest1, 0);
	quoted(raw, dest2, 1);
}

boolean SCRIPT_GetNumber(int32 scripthandle, char *sectionname, char *entryname, int32 *number)
{
	char *raw = SCRIPT_GetRaw(scripthandle, sectionname, entryname);
	if (!raw || !*raw) return false;
	*number = (int32)strtol(raw, NULL, 0);
	return true;
}

void SCRIPT_GetBoolean(int32 scripthandle, char *sectionname, char *entryname, boolean *b)
{
	int32 n;
	if (SCRIPT_GetNumber(scripthandle, sectionname, entryname, &n)) *b = (n != 0);
}

void SCRIPT_GetDouble(int32 scripthandle, char *sectionname, char *entryname, double *number)
{
	char *raw = SCRIPT_GetRaw(scripthandle, sectionname, entryname);
	if (raw && *raw) *number = atof(raw);
}

void SCRIPT_PutComment(int32 scripthandle, char *sectionname, char *comment)
{
	sscript *sc = get(scripthandle);
	char buf[256];
	if (!sc) return;
	snprintf(buf, sizeof(buf), "; %s", comment);
	addentry(findsection(sc, sectionname, 1), buf, NULL);
}

void SCRIPT_PutEOL(int32 scripthandle, char *sectionname)
{
	sscript *sc = get(scripthandle);
	if (sc) addentry(findsection(sc, sectionname, 1), "", NULL);
}

void SCRIPT_PutMultiComment(int32 scripthandle, char *sectionname, char *comment, ...)
{
	SCRIPT_PutComment(scripthandle, sectionname, comment);
}

void SCRIPT_PutSection(int32 scripthandle, char *sectionname)
{
	sscript *sc = get(scripthandle);
	if (sc) findsection(sc, sectionname, 1);
}

void SCRIPT_PutRaw(int32 scripthandle, char *sectionname, char *entryname, char *raw)
	{ setentry(scripthandle, sectionname, entryname, raw); }

void SCRIPT_PutString(int32 scripthandle, char *sectionname, char *entryname, char *string)
{
	char buf[512];
	snprintf(buf, sizeof(buf), "\"%s\"", string);
	setentry(scripthandle, sectionname, entryname, buf);
}

void SCRIPT_PutDoubleString(int32 scripthandle, char *sectionname, char *entryname, char *string1, char *string2)
{
	char buf[512];
	snprintf(buf, sizeof(buf), "\"%s\" \"%s\"", string1, string2);
	setentry(scripthandle, sectionname, entryname, buf);
}

void SCRIPT_PutNumber(int32 scripthandle, char *sectionname, char *entryname, int32 number, boolean hexadecimal, boolean defaultvalue)
{
	char buf[64];
	(void)defaultvalue;
	if (hexadecimal) snprintf(buf, sizeof(buf), "0x%X", (unsigned)number);
	else snprintf(buf, sizeof(buf), "%d", (int)number);
	setentry(scripthandle, sectionname, entryname, buf);
}

void SCRIPT_PutBoolean(int32 scripthandle, char *sectionname, char *entryname, boolean b)
	{ SCRIPT_PutNumber(scripthandle, sectionname, entryname, b ? 1 : 0, false, false); }

void SCRIPT_PutDouble(int32 scripthandle, char *sectionname, char *entryname, double number, boolean defaultvalue)
{
	char buf[64];
	(void)defaultvalue;
	snprintf(buf, sizeof(buf), "%g", number);
	setentry(scripthandle, sectionname, entryname, buf);
}
