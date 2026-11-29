/*
 * SDL port: replacement for MACT386.LIB, the Apogee library that Duke Nukem 3D
 * was linked with and whose source was not released (only its headers are in
 * source/: CONTROL.H, KEYBOARD.H, MOUSE.H, UTIL_LIB.H, FILE_LIB.H, ...).
 * The functions follow those headers and the way the game uses them.
 *
 *   KB_*       keyboard state (KB_KeyDown[], set by sdl/input_sdl.c instead of
 *              the INT 9 handler) and the character queue for KB_Getch()
 *   MOUSE_*    mouse counters from SDL (INT 33h on DOS)
 *   CONTROL_*  game functions mapped to keys and mouse buttons, analog mouse axes
 *   util/file  Error(), CheckParm(), Safe*(), FindDistance2D/3D(), ...
 *
 * Compiled like the game code (sdl/compat.h, `long` is 32-bit).
 */
#include "duke3d.h"
#include "sys_sdl.h"

/* ---- keyboard ------------------------------------------------------------ */

volatile byte KB_KeyDown[MAXKEYBOARDSCAN];
volatile kb_scancode KB_LastScan;

#define KEYQUEUESIZE 64
static volatile char keyqueue[KEYQUEUESIZE];
static volatile int keyhead, keytail;
static boolean keypadactive = true;

void kb_event(int scancode, int down) { KB_KeyEvent(scancode, down != 0); }

void KB_KeyEvent(int scancode, boolean keypressed)
{
	if (scancode <= 0 || scancode >= MAXKEYBOARDSCAN) return;
	KB_KeyDown[scancode] = keypressed ? 1 : 0;
	if (keypressed) KB_LastScan = scancode;
}

void kb_addascii(int ch) { KB_Addch((char)ch); }

void KB_Addch(char ch)
{
	int n = (keytail + 1) % KEYQUEUESIZE;
	if (n == keyhead) return;
	keyqueue[keytail] = ch;
	keytail = n;
}

boolean KB_KeyWaiting(void)
{
	sys_pumpevents();
	return keyhead != keytail;
}

char KB_Getch(void)
{
	char c;
	sys_pumpevents();
	if (keyhead == keytail) return 0;
	c = keyqueue[keyhead];
	keyhead = (keyhead + 1) % KEYQUEUESIZE;
	return c;
}
char KB_GetCh(void) { return KB_Getch(); }   /* the game uses both spellings */

void KB_FlushKeyboardQueue(void) { keyhead = keytail = 0; }
void KB_FlushKeyBoardQueue(void) { KB_FlushKeyboardQueue(); }

void KB_ClearKeysDown(void)
{
	memset((void *)KB_KeyDown, 0, sizeof(KB_KeyDown));
	KB_LastScan = 0;
}

static const struct { const char *name; kb_scancode code; } keynames[] =
{
	{ "Escape", 0x01 }, { "1", 0x02 }, { "2", 0x03 }, { "3", 0x04 }, { "4", 0x05 }, { "5", 0x06 },
	{ "6", 0x07 }, { "7", 0x08 }, { "8", 0x09 }, { "9", 0x0a }, { "0", 0x0b }, { "-", 0x0c },
	{ "=", 0x0d }, { "BakSpc", 0x0e }, { "Tab", 0x0f }, { "Q", 0x10 }, { "W", 0x11 }, { "E", 0x12 },
	{ "R", 0x13 }, { "T", 0x14 }, { "Y", 0x15 }, { "U", 0x16 }, { "I", 0x17 }, { "O", 0x18 },
	{ "P", 0x19 }, { "[", 0x1a }, { "]", 0x1b }, { "Enter", 0x1c }, { "LCtrl", 0x1d }, { "A", 0x1e },
	{ "S", 0x1f }, { "D", 0x20 }, { "F", 0x21 }, { "G", 0x22 }, { "H", 0x23 }, { "J", 0x24 },
	{ "K", 0x25 }, { "L", 0x26 }, { ";", 0x27 }, { "'", 0x28 }, { "`", 0x29 }, { "LShift", 0x2a },
	{ "\\", 0x2b }, { "Z", 0x2c }, { "X", 0x2d }, { "C", 0x2e }, { "V", 0x2f }, { "B", 0x30 },
	{ "N", 0x31 }, { "M", 0x32 }, { ",", 0x33 }, { ".", 0x34 }, { "/", 0x35 }, { "RShift", 0x36 },
	{ "Kpad*", 0x37 }, { "LAlt", 0x38 }, { "Space", 0x39 }, { "CapLck", 0x3a }, { "F1", 0x3b },
	{ "F2", 0x3c }, { "F3", 0x3d }, { "F4", 0x3e }, { "F5", 0x3f }, { "F6", 0x40 }, { "F7", 0x41 },
	{ "F8", 0x42 }, { "F9", 0x43 }, { "F10", 0x44 }, { "NumLck", 0x45 }, { "ScrLck", 0x46 },
	{ "Kpad7", 0x47 }, { "Kpad8", 0x48 }, { "Kpad9", 0x49 }, { "Kpad-", 0x4a }, { "Kpad4", 0x4b },
	{ "Kpad5", 0x4c }, { "Kpad6", 0x4d }, { "Kpad+", 0x4e }, { "Kpad1", 0x4f }, { "Kpad2", 0x50 },
	{ "Kpad3", 0x51 }, { "Kpad0", 0x52 }, { "Kpad.", 0x53 }, { "F11", 0x57 }, { "F12", 0x58 },
	{ "Pause", 0x59 }, { "Up", 0x5a }, { "Insert", 0x5e }, { "Delete", 0x5f }, { "Home", 0x61 },
	{ "End", 0x62 }, { "PgUp", 0x63 }, { "PgDn", 0x64 }, { "RAlt", 0x65 }, { "RCtrl", 0x66 },
	{ "Kpad/", 0x67 }, { "KpdEnt", 0x68 }, { "PrtScn", 0x69 }, { "Down", 0x6a }, { "Left", 0x6b },
	{ "Right", 0x6c },
};
#define NUMKEYNAMES ((int)(sizeof(keynames) / sizeof(keynames[0])))

char *KB_ScanCodeToString(kb_scancode scancode)
{
	int i;
	for (i = 0; i < NUMKEYNAMES; i++)
		if (keynames[i].code == scancode) return (char *)keynames[i].name;
	return "";
}

kb_scancode KB_StringToScanCode(char *string)
{
	int i;
	for (i = 0; i < NUMKEYNAMES; i++)
		if (!stricmp(keynames[i].name, string)) return keynames[i].code;
	return sc_None;
}

void KB_TurnKeypadOn(void) { keypadactive = true; }
void KB_TurnKeypadOff(void) { keypadactive = false; }
boolean KB_KeypadActive(void) { return keypadactive; }

void KB_Startup(void) { KB_ClearKeysDown(); KB_FlushKeyboardQueue(); }
void KB_Shutdown(void) { }

/* ---- mouse ------------------------------------------------------------------ */

extern int mouse_dx, mouse_dy, mouse_buttons;   /* sdl/input_sdl.c (native int) */

boolean MOUSE_Init(void) { return !sys_checkparm("nomouse"); }
void MOUSE_Shutdown(void) { }
void MOUSE_ShowCursor(void) { }
void MOUSE_HideCursor(void) { }
int32 MOUSE_GetButtons(void) { sys_pumpevents(); return mouse_buttons; }
void MOUSE_GetPosition(int32 *x, int32 *y) { *x = 0; *y = 0; }
void MOUSE_GetDelta(int32 *x, int32 *y)
{
	sys_pumpevents();
	*x = mouse_dx; *y = mouse_dy;
	mouse_dx = mouse_dy = 0;
}

/* ---- control ------------------------------------------------------------- */

boolean CONTROL_RudderEnabled;
boolean CONTROL_MousePresent;
boolean CONTROL_JoysPresent[MaxJoys];
boolean CONTROL_MouseEnabled;
boolean CONTROL_JoystickEnabled;
byte    CONTROL_JoystickPort;
uint32  CONTROL_ButtonState1;
uint32  CONTROL_ButtonHeldState1;
uint32  CONTROL_ButtonState2;
uint32  CONTROL_ButtonHeldState2;

#define CMAXMOUSEBUTTONS 8
#define CMAXAXES 8
static kb_scancode keymap1[MAXGAMEBUTTONS], keymap2[MAXGAMEBUTTONS];
static int32 mousemap[CMAXMOUSEBUTTONS], mouseclickmap[CMAXMOUSEBUTTONS];
static int32 mouseanalog[CMAXAXES], mousescale[CMAXAXES];
static int32 mousedigital[CMAXAXES][2];
static boolean flagtoggle[MAXGAMEBUTTONS], flagtoggled[MAXGAMEBUTTONS], cleared[MAXGAMEBUTTONS];
static boolean lastraw[MAXGAMEBUTTONS];
static int32 mousesensitivity = 32768;
static int32 lastbuttons;
static uint32_t lastpress[CMAXMOUSEBUTTONS];
static boolean doubleclick[CMAXMOUSEBUTTONS];

void CONTROL_MapKey(int32 which, kb_scancode key1, kb_scancode key2)
{
	if (which < 0 || which >= MAXGAMEBUTTONS) return;
	keymap1[which] = key1; keymap2[which] = key2;
}

void CONTROL_MapButton(int32 whichfunction, int32 whichbutton, boolean doubleclicked)
{
	if (whichbutton < 0 || whichbutton >= CMAXMOUSEBUTTONS) return;
	if (doubleclicked) mouseclickmap[whichbutton] = whichfunction;
	else mousemap[whichbutton] = whichfunction;
}

void CONTROL_DefineFlag(int32 which, boolean toggle)
{
	if (which < 0 || which >= MAXGAMEBUTTONS) return;
	flagtoggle[which] = toggle;
}

boolean CONTROL_FlagActive(int32 which)
{
	if (which < 0 || which >= MAXGAMEBUTTONS) return false;
	return flagtoggle[which];
}

void CONTROL_ClearAssignments(void)
{
	int i;
	memset(keymap1, 0, sizeof(keymap1));
	memset(keymap2, 0, sizeof(keymap2));
	for (i = 0; i < CMAXMOUSEBUTTONS; i++) mousemap[i] = mouseclickmap[i] = -1;
	for (i = 0; i < CMAXAXES; i++)
	{
		mouseanalog[i] = -1; mousescale[i] = 65536;
		mousedigital[i][0] = mousedigital[i][1] = -1;
	}
}

static void setbutton(int32 b, boolean on)
{
	if (b < 32) { if (on) CONTROL_ButtonState1 |= (1u << b); else CONTROL_ButtonState1 &= ~(1u << b); }
	else { if (on) CONTROL_ButtonState2 |= (1u << (b - 32)); else CONTROL_ButtonState2 &= ~(1u << (b - 32)); }
}

void CONTROL_ClearButton(int32 whichbutton)
{
	if (whichbutton < 0 || whichbutton >= MAXGAMEBUTTONS) return;
	setbutton(whichbutton, false);
	cleared[whichbutton] = true;
}

void CONTROL_MapAnalogAxis(int32 whichaxis, int32 whichanalog)
{
	if (whichaxis >= 0 && whichaxis < CMAXAXES) mouseanalog[whichaxis] = whichanalog;
}

void CONTROL_MapDigitalAxis(int32 whichaxis, int32 whichfunction, int32 direction)
{
	if (whichaxis >= 0 && whichaxis < CMAXAXES && (direction == 0 || direction == 1))
		mousedigital[whichaxis][direction] = whichfunction;
}

void CONTROL_SetAnalogAxisScale(int32 whichaxis, int32 axisscale)
{
	if (whichaxis >= 0 && whichaxis < CMAXAXES) mousescale[whichaxis] = axisscale;
}

int32 CONTROL_GetMouseSensitivity(void) { return mousesensitivity; }
void CONTROL_SetMouseSensitivity(int32 newsensitivity) { mousesensitivity = newsensitivity; }

void CONTROL_GetInput(ControlInfo *info)
{
	int32 dx = 0, dy = 0, axis[2], i, buttons;
	boolean raw[MAXGAMEBUTTONS];
	uint32_t now = sys_ticks();

	memset(info, 0, sizeof(*info));
	CONTROL_ButtonHeldState1 = CONTROL_ButtonState1;
	CONTROL_ButtonHeldState2 = CONTROL_ButtonState2;

	if (CONTROL_MouseEnabled) MOUSE_GetDelta(&dx, &dy);
	else sys_pumpevents();
	buttons = CONTROL_MouseEnabled ? mouse_buttons : 0;

	/* analog mouse axes */
	axis[0] = mulscale9(dx, mousesensitivity);
	axis[1] = mulscale9(dy, mousesensitivity);
	for (i = 0; i < 2; i++)
	{
		int32 v = mulscale16(axis[i], mousescale[i]);
		switch (mouseanalog[i])
		{
			case analog_turning:          info->dyaw   += v; break;
			case analog_strafing:         info->dx     += v; break;
			case analog_lookingupanddown: info->dpitch += v; break;
			case analog_elevation:        info->dy     += v; break;
			case analog_rolling:          info->droll  += v; break;
			case analog_moving:           info->dz     += v; break;
		}
	}

	/* double clicks */
	for (i = 0; i < MAXMOUSEBUTTONS; i++)
	{
		int32 bit = 1 << i;
		if ((buttons & bit) && !(lastbuttons & bit))
		{
			doubleclick[i] = (now - lastpress[i] < 300);
			lastpress[i] = now;
		}
		if (!(buttons & bit)) doubleclick[i] = false;
	}
	lastbuttons = buttons;

	memset(raw, 0, sizeof(raw));
	for (i = 0; i < MAXGAMEBUTTONS; i++)
		if ((keymap1[i] && KB_KeyDown[keymap1[i]]) || (keymap2[i] && KB_KeyDown[keymap2[i]]))
			raw[i] = true;
	for (i = 0; i < MAXMOUSEBUTTONS; i++)
	{
		if (!(buttons & (1 << i))) continue;
		if (mousemap[i] >= 0 && mousemap[i] < MAXGAMEBUTTONS) raw[mousemap[i]] = true;
		if (doubleclick[i] && mouseclickmap[i] >= 0 && mouseclickmap[i] < MAXGAMEBUTTONS) raw[mouseclickmap[i]] = true;
	}
	for (i = 0; i < 2; i++)
	{
		if (axis[i] < 0 && mousedigital[i][0] >= 0) raw[mousedigital[i][0]] = true;
		if (axis[i] > 0 && mousedigital[i][1] >= 0) raw[mousedigital[i][1]] = true;
	}

	for (i = 0; i < MAXGAMEBUTTONS; i++)
	{
		boolean on = raw[i];
		if (cleared[i]) { if (!on) cleared[i] = false; on = false; }
		if (flagtoggle[i])
		{
			if (on && !lastraw[i]) flagtoggled[i] = !flagtoggled[i];
			lastraw[i] = raw[i];
			on = flagtoggled[i];
		}
		setbutton(i, on);
	}
}

void CONTROL_GetUserInput(UserInput *info)
{
	ControlInfo ci;
	CONTROL_GetInput(&ci);
	info->button0 = KB_KeyDown[sc_Enter] || KB_KeyDown[sc_Space] || (mouse_buttons & 1);
	info->button1 = KB_KeyDown[sc_Escape] || (mouse_buttons & 2);
	info->dir = dir_None;
	if (KB_KeyDown[sc_UpArrow]) info->dir = dir_North;
	else if (KB_KeyDown[sc_DownArrow]) info->dir = dir_South;
	else if (KB_KeyDown[sc_LeftArrow]) info->dir = dir_West;
	else if (KB_KeyDown[sc_RightArrow]) info->dir = dir_East;
}

void CONTROL_ClearUserInput(UserInput *info) { memset(info, 0, sizeof(*info)); info->dir = dir_None; }

void CONTROL_WaitRelease(void)
{
	UserInput u;
	do { CONTROL_GetUserInput(&u); } while (u.button0 || u.button1 || u.dir != dir_None);
}

void CONTROL_Ack(void)
{
	UserInput u;
	CONTROL_WaitRelease();
	do { CONTROL_GetUserInput(&u); } while (!u.button0 && !u.button1);
}

void CONTROL_CenterJoystick(void (*a)(void), void (*b)(void), void (*c)(void), void (*d)(void), void (*e)(void))
	{ (void)a; (void)b; (void)c; (void)d; (void)e; }

void CONTROL_Startup(controltype which, int32 (*TimeFunction)(void), int32 ticspersecond)
{
	(void)TimeFunction; (void)ticspersecond;
	CONTROL_MousePresent = MOUSE_Init();
	CONTROL_MouseEnabled = CONTROL_MousePresent &&
		(which == controltype_keyboardandmouse);
	CONTROL_JoystickEnabled = false;   /* no joystick support in this port */
	CONTROL_JoysPresent[0] = CONTROL_JoysPresent[1] = false;
}

void CONTROL_Shutdown(void) { }
void CONTROL_PrintAxes(void) { }

/* ---- UTIL_LIB.H ------------------------------------------------------------ */

static void (*shutdownfunc)(void);

void RegisterShutdownFunction(void (*shutdown)(void)) { shutdownfunc = shutdown; }

void Error(char *error, ...)
{
	va_list ap;
	static int inerror;
	if (!inerror)
	{
		inerror = 1;
		if (shutdownfunc) shutdownfunc();
	}
	va_start(ap, error);
	vfprintf(stderr, error, ap);
	va_end(ap);
	fprintf(stderr, "\n");
	exit(1);
}

char CheckParm(char *check) { return (char)sys_checkparm(check); }

void *SafeMalloc(int32 size)
{
	void *p = malloc(size > 0 ? size : 1);
	if (!p) Error("SafeMalloc failure for %d bytes", size);
	return p;
}
int32 SafeMallocSize(void *ptr) { (void)ptr; return 0; }
void SafeFree(void *ptr) { free(ptr); }
void SafeRealloc(void **ptr, int32 newsize)
{
	void *p = realloc(*ptr, newsize > 0 ? newsize : 1);
	if (!p) Error("SafeRealloc failure for %d bytes", newsize);
	*ptr = p;
}

int32 ParseHex(char *hex) { return (int32)strtoul(hex, NULL, 16); }
int32 ParseNum(char *str)
{
	if (str[0] == '$') return ParseHex(str + 1);
	if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) return ParseHex(str + 2);
	return (int32)atoi(str);
}
int16 MotoShort(int16 l) { return (int16)((((uint16)l) >> 8) | (((uint16)l) << 8)); }
int16 IntelShort(int16 l) { return l; }
int32 MotoLong(int32 l)
{
	uint32 u = (uint32)l;
	return (int32)((u >> 24) | ((u >> 8) & 0xff00) | ((u << 8) & 0xff0000) | (u << 24));
}
int32 IntelLong(int32 l) { return l; }

int32 Z_AvailHeap(void) { return 32 * 1024 * 1024; }   /* the DOS memory check needs ~3 MB */

	/* Apogee's distance approximations (as in Rise of the Triad's rt_util.c) */
int32 FindDistance2D(int32 dx, int32 dy)
{
	int32 t;
	dx = klabs(dx); dy = klabs(dy);
	if (dx < dy) { t = dx; dx = dy; dy = t; }
	t = dy + (dy >> 1);
	return (dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6));
}

int32 FindDistance3D(int32 dx, int32 dy, int32 dz)
{
	int32 t;
	dx = klabs(dx); dy = klabs(dy); dz = klabs(dz);
	if (dx < dy) { t = dx; dx = dy; dy = t; }
	if (dx < dz) { t = dx; dx = dz; dz = t; }
	t = dy + dz;
	return (dx - (dx >> 4) + (t >> 2) + (t >> 3));
}

/* ---- FILE_LIB.H ------------------------------------------------------------ */

int32 SafeOpenWrite(const char *filename, int32 filetype)
{
	int h = open(filename, O_RDWR | O_BINARY | O_CREAT | O_TRUNC, 0644);
	(void)filetype;
	if (h == -1) Error("Error opening %s: %s", filename, strerror(errno));
	return h;
}
int32 SafeOpenRead(const char *filename, int32 filetype)
{
	int h = open(filename, O_RDONLY | O_BINARY);
	(void)filetype;
	if (h == -1) Error("Error opening %s: %s", filename, strerror(errno));
	return h;
}
int32 SafeOpenAppend(const char *filename, int32 filetype)
{
	int h = open(filename, O_RDWR | O_BINARY | O_CREAT | O_APPEND, 0644);
	(void)filetype;
	if (h == -1) Error("Error opening %s: %s", filename, strerror(errno));
	return h;
}
void SafeClose(int32 handle) { if (close(handle) < 0) Error("Unable to close file"); }
boolean SafeFileExists(const char *filename) { return access(filename, F_OK) == 0; }
int32 SafeFileLength(int32 handle) { return filelength(handle); }
void SafeRead(int32 handle, void *buffer, int32 count)
{
	if (read(handle, buffer, count) != count) Error("File read failure reading %d bytes", count);
}
void SafeWrite(int32 handle, void *buffer, int32 count)
{
	if (write(handle, buffer, count) != count) Error("File write failure writing %d bytes", count);
}
int32 LoadFile(const char *filename, void **bufferptr)
{
	int32 h = SafeOpenRead(filename, filetype_binary), len = SafeFileLength(h);
	*bufferptr = SafeMalloc(len + 1);
	SafeRead(h, *bufferptr, len);
	SafeClose(h);
	return len;
}
void SaveFile(const char *filename, void *bufferptr, int32 count)
{
	int32 h = SafeOpenWrite(filename, filetype_binary);
	SafeWrite(h, bufferptr, count);
	SafeClose(h);
}
void GetPathFromEnvironment(char *fullname, const char *envname, const char *filename)
{
	const char *e = getenv(envname);
	if (e && *e) { strcpy(fullname, e); if (fullname[strlen(fullname) - 1] != '/') strcat(fullname, "/"); strcat(fullname, filename); }
	else strcpy(fullname, filename);
}
void DefaultExtension(char *path, const char *extension)
{
	char *src = path + strlen(path) - 1;
	while (src >= path && *src != '/' && *src != '\\') { if (*src == '.') return; src--; }
	strcat(path, extension);
}
void DefaultPath(char *path, const char *basepath)
{
	char temp[128];
	if (path[0] == '/' || path[0] == '\\') return;
	strcpy(temp, path); strcpy(path, basepath); strcat(path, temp);
}
void ExtractFileBase(char *path, char *dest)
{
	char *src = path + strlen(path) - 1;
	int n = 0;
	while (src != path && *(src - 1) != '/' && *(src - 1) != '\\') src--;
	while (*src && *src != '.' && n < 8) { *dest++ = (char)toupper((unsigned char)*src++); n++; }
	*dest = 0;
}
boolean GetExtension(char *filename, char *extension)
{
	char *dot = strrchr(filename, '.');
	if (!dot) { extension[0] = 0; return false; }
	strcpy(extension, dot + 1);
	return true;
}
void SetExtension(char *filename, const char *extension)
{
	char *dot = strrchr(filename, '.');
	if (dot) *dot = 0;
	strcat(filename, extension);
}

/* ---- names the DOS (case-insensitive) linker resolved ---------------------- */

/* GAME.C calls Shutdown(), PlayMusic(), testcallback() and MENUES.C
   Music_SetVolume(); WLINK matched them to ShutDown(), playmusic(),
   TestCallBack() and MUSIC_SetVolume(). */
void Shutdown(void) { ShutDown(); }
void PlayMusic(char *fn) { playmusic(fn); }
void testcallback(long num) { TestCallBack(num); }
void Music_SetVolume(int volume) { MUSIC_SetVolume(volume); }

/* audiolib/SOURCE/USER.C: command line parameters for the sound drivers */
int USER_CheckParameter(const char *parameter) { return sys_checkparm(parameter) != 0; }
char *USER_GetText(const char *parameter)
{
	const char *v = sys_parmvalue(parameter);
	return (char *)v;
}
