/*
 * SDL port: keyboard and mouse. SDL key events become the PC keyboard scan
 * codes that MACT's keyboard handler put into KB_KeyDown[] (set 1, with
 * MACT's own codes for the extended keys, see source/KEYBOARD.H), and the
 * ASCII characters that KB_Getch() returns. Characters follow the US layout,
 * like the DOS keyboard handler did. Mouse motion is summed for
 * MOUSE_GetDelta(), as the mouse driver counted mickeys.
 */
#include <SDL.h>
#include "sys_sdl.h"

static unsigned char sc2dos[SDL_NUM_SCANCODES];
static unsigned char keydown_by_sdl[SDL_NUM_SCANCODES];

int mouse_dx, mouse_dy, mouse_buttons;

static void init_table(void)
{
	static int done;
	int i;
	if (done) return;
	done = 1;
	for (i = 0; i < 26; i++)
	{
		static const unsigned char letters[26] = {
			0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,
			0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c };
		sc2dos[SDL_SCANCODE_A + i] = letters[i];
	}
	for (i = 0; i < 9; i++) sc2dos[SDL_SCANCODE_1 + i] = (unsigned char)(0x02 + i);
	sc2dos[SDL_SCANCODE_0] = 0x0b;
	sc2dos[SDL_SCANCODE_RETURN] = 0x1c;
	sc2dos[SDL_SCANCODE_ESCAPE] = 0x01;
	sc2dos[SDL_SCANCODE_BACKSPACE] = 0x0e;
	sc2dos[SDL_SCANCODE_TAB] = 0x0f;
	sc2dos[SDL_SCANCODE_SPACE] = 0x39;
	sc2dos[SDL_SCANCODE_MINUS] = 0x0c;
	sc2dos[SDL_SCANCODE_EQUALS] = 0x0d;
	sc2dos[SDL_SCANCODE_LEFTBRACKET] = 0x1a;
	sc2dos[SDL_SCANCODE_RIGHTBRACKET] = 0x1b;
	sc2dos[SDL_SCANCODE_BACKSLASH] = 0x2b;
	sc2dos[SDL_SCANCODE_NONUSBACKSLASH] = 0x2b;
	sc2dos[SDL_SCANCODE_SEMICOLON] = 0x27;
	sc2dos[SDL_SCANCODE_APOSTROPHE] = 0x28;
	sc2dos[SDL_SCANCODE_GRAVE] = 0x29;
	sc2dos[SDL_SCANCODE_COMMA] = 0x33;
	sc2dos[SDL_SCANCODE_PERIOD] = 0x34;
	sc2dos[SDL_SCANCODE_SLASH] = 0x35;
	sc2dos[SDL_SCANCODE_CAPSLOCK] = 0x3a;
	for (i = 0; i < 10; i++) sc2dos[SDL_SCANCODE_F1 + i] = (unsigned char)(0x3b + i);
	sc2dos[SDL_SCANCODE_F11] = 0x57;
	sc2dos[SDL_SCANCODE_F12] = 0x58;
	sc2dos[SDL_SCANCODE_PRINTSCREEN] = 0x69;
	sc2dos[SDL_SCANCODE_SCROLLLOCK] = 0x46;
	sc2dos[SDL_SCANCODE_PAUSE] = 0x59;
	sc2dos[SDL_SCANCODE_INSERT] = 0x5e;
	sc2dos[SDL_SCANCODE_HOME] = 0x61;
	sc2dos[SDL_SCANCODE_PAGEUP] = 0x63;
	sc2dos[SDL_SCANCODE_DELETE] = 0x5f;
	sc2dos[SDL_SCANCODE_END] = 0x62;
	sc2dos[SDL_SCANCODE_PAGEDOWN] = 0x64;
	sc2dos[SDL_SCANCODE_RIGHT] = 0x6c;
	sc2dos[SDL_SCANCODE_LEFT] = 0x6b;
	sc2dos[SDL_SCANCODE_DOWN] = 0x6a;
	sc2dos[SDL_SCANCODE_UP] = 0x5a;
	sc2dos[SDL_SCANCODE_NUMLOCKCLEAR] = 0x45;
	sc2dos[SDL_SCANCODE_KP_DIVIDE] = 0x67;
	sc2dos[SDL_SCANCODE_KP_MULTIPLY] = 0x37;
	sc2dos[SDL_SCANCODE_KP_MINUS] = 0x4a;
	sc2dos[SDL_SCANCODE_KP_PLUS] = 0x4e;
	sc2dos[SDL_SCANCODE_KP_ENTER] = 0x68;
	sc2dos[SDL_SCANCODE_KP_1] = 0x4f;
	sc2dos[SDL_SCANCODE_KP_2] = 0x50;
	sc2dos[SDL_SCANCODE_KP_3] = 0x51;
	sc2dos[SDL_SCANCODE_KP_4] = 0x4b;
	sc2dos[SDL_SCANCODE_KP_5] = 0x4c;
	sc2dos[SDL_SCANCODE_KP_6] = 0x4d;
	sc2dos[SDL_SCANCODE_KP_7] = 0x47;
	sc2dos[SDL_SCANCODE_KP_8] = 0x48;
	sc2dos[SDL_SCANCODE_KP_9] = 0x49;
	sc2dos[SDL_SCANCODE_KP_0] = 0x52;
	sc2dos[SDL_SCANCODE_KP_PERIOD] = 0x53;
	sc2dos[SDL_SCANCODE_LCTRL] = 0x1d;
	sc2dos[SDL_SCANCODE_LSHIFT] = 0x2a;
	sc2dos[SDL_SCANCODE_LALT] = 0x38;
	sc2dos[SDL_SCANCODE_RCTRL] = 0x66;
	sc2dos[SDL_SCANCODE_RSHIFT] = 0x36;
	sc2dos[SDL_SCANCODE_RALT] = 0x65;
#if defined(__APPLE__)
	/* Cmd works as Alt (strafe), as there is no right Alt on most Mac keyboards */
	sc2dos[SDL_SCANCODE_LGUI] = 0x38;
	sc2dos[SDL_SCANCODE_RGUI] = 0x65;
#endif
}

/* ASCII as the BIOS gave it for a US keyboard */
static int ascii_for(int scancode, int shift)
{
	static const char *row = "1234567890-=", *srow = "!@#$%^&*()_+";
	if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
		return (shift ? 'A' : 'a') + (scancode - SDL_SCANCODE_A);
	if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_0)
		return (shift ? srow : row)[scancode - SDL_SCANCODE_1];
	switch (scancode)
	{
		case SDL_SCANCODE_MINUS: return shift ? '_' : '-';
		case SDL_SCANCODE_EQUALS: return shift ? '+' : '=';
		case SDL_SCANCODE_LEFTBRACKET: return shift ? '{' : '[';
		case SDL_SCANCODE_RIGHTBRACKET: return shift ? '}' : ']';
		case SDL_SCANCODE_BACKSLASH: return shift ? '|' : '\\';
		case SDL_SCANCODE_SEMICOLON: return shift ? ':' : ';';
		case SDL_SCANCODE_APOSTROPHE: return shift ? '"' : '\'';
		case SDL_SCANCODE_GRAVE: return shift ? '~' : '`';
		case SDL_SCANCODE_COMMA: return shift ? '<' : ',';
		case SDL_SCANCODE_PERIOD: return shift ? '>' : '.';
		case SDL_SCANCODE_SLASH: return shift ? '?' : '/';
		case SDL_SCANCODE_SPACE: return ' ';
		case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return 13;
		case SDL_SCANCODE_ESCAPE: return 27;
		case SDL_SCANCODE_BACKSPACE: return 8;
		case SDL_SCANCODE_TAB: return 9;
		case SDL_SCANCODE_KP_MINUS: return '-';
		case SDL_SCANCODE_KP_PLUS: return '+';
		case SDL_SCANCODE_KP_MULTIPLY: return '*';
		case SDL_SCANCODE_KP_DIVIDE: return '/';
	}
	return 0;
}

void input_keyevent(int scancode, int down, int repeat, int sym, int shift)
{
	int dos;
	(void)sym;
	init_table();
	if (scancode <= 0 || scancode >= SDL_NUM_SCANCODES) return;
	dos = sc2dos[scancode];
	if (down)
	{
		int a = ascii_for(scancode, shift);
		if (a) kb_addascii(a);           /* typematic repeat repeats characters */
		if (dos && !repeat) { keydown_by_sdl[scancode] = 1; kb_event(dos, 1); }
	}
	else if (dos)
	{
		keydown_by_sdl[scancode] = 0;
		kb_event(dos, 0);
	}
}

void input_releaseall(void)
{
	int i;
	for (i = 0; i < SDL_NUM_SCANCODES; i++)
		if (keydown_by_sdl[i]) { keydown_by_sdl[i] = 0; kb_event(sc2dos[i], 0); }
	mouse_buttons = 0;
}

void input_mousemotion(int dx, int dy) { mouse_dx += dx; mouse_dy += dy; }

void input_mousebutton(int button, int down)
{
	int bit = 0;
	if (button == SDL_BUTTON_LEFT) bit = 1;
	else if (button == SDL_BUTTON_RIGHT) bit = 2;
	else if (button == SDL_BUTTON_MIDDLE) bit = 4;
	if (down) mouse_buttons |= bit; else mouse_buttons &= ~bit;
}

void input_mousewheel(int dy) { (void)dy; }
