/*
 * SDL port: stand-in for SETUP.EXE. The game refuses to start without
 * DUKE3D.CFG (CONFIG.C:CONFIG_ReadSetup: "Please run SETUP.EXE"), which the
 * DOS setup program wrote. If there is none, setup_writedefaults() writes one
 * with SETUP's defaults: the key, mouse and joystick assignments from
 * source/_FUNCTIO.H (compiled with __SETUP__, as SETUP.EXE was), keyboard and
 * mouse control, 320x200 VGA, and a Sound Blaster 16 for effects and music
 * (volumes: CONFIG.C:CONFIG_SetDefaults). With -setupfile <name> that file
 * is written instead.
 * Compiled like the game code (sdl/compat.h).
 */
#include "duke3d.h"
#include "sys_sdl.h"

#define __SETUP__
#define gamefunctions setup_gamefunctions   /* CONFIG.C has the real table */
#include "_functio.h"
#undef gamefunctions

static const char *macros[10] =
{
	"An inspiration for birth control.",
	"You're gonna die for that!",
	"It hurts to be you.",
	"Lucky Son of a Bitch.",
	"Hmmm....Payback time.",
	"You bottom dwelling scum sucker.",
	"Damn, you're ugly.",
	"Ha ha ha...Wasted!",
	"You suck!",
	"AARRRGHHHHH!!!",
};

void setup_writedefaults(void)
{
	FILE *f;
	int i;
	const char *name = sys_parmvalue("setupfile");   /* CONFIG.C: -setupfile <name> */
	if (!name) name = SETUPFILENAME;
	if (access(name, F_OK) == 0) return;
	f = fopen(name, "wb");
	if (!f) return;
	printf("Writing default %s (SETUP.EXE defaults).\n", name);
#define L(...) do { fprintf(f, __VA_ARGS__); fputs("\r\n", f); } while (0)
	L("[Setup]");
	L("SetupVersion = \"1.5\"");
	L("");
	L("[Screen Setup]");
	L("ScreenMode = 2");
	L("ScreenWidth = 320");
	L("ScreenHeight = 200");
	L("Shadows = 1");
	L("Password = \"\"");
	L("Detail = 1");
	L("Tilt = 1");
	L("Messages = 1");
	L("Out = 0");
	L("ScreenSize = 8");
	L("ScreenGamma = 0");
	L("");
	L("[Sound Setup]");
	L("FXDevice = 0");
	L("MusicDevice = 0");
	L("NumVoices = 8");
	L("NumChannels = 2");
	L("NumBits = 16");
	L("MixRate = 22050");
	L("MidiPort = 0x330");
	L("BlasterAddress = 0x220");
	L("BlasterType = 6");
	L("BlasterInterrupt = 5");
	L("BlasterDma8 = 1");
	L("BlasterDma16 = 5");
	L("BlasterEmu = 0x620");
	L("SoundToggle = 1");
	L("VoiceToggle = 1");
	L("AmbienceToggle = 1");
	L("MusicToggle = 1");
	L("ReverseStereo = 0");
	L("");
	L("[KeyDefinitions]");
	for (i = 0; i < NUMKEYENTRIES; i++)
		L("%s = \"%s\" \"%s\"", keydefaults[i * 3], keydefaults[i * 3 + 1], keydefaults[i * 3 + 2]);
	L("");
	L("[Controls]");
	L("ControllerType = 1");
	L("JoystickPort = 0");
	L("MouseSensitivity = 32768");
	L("ExternalFilename = \"EXTERNAL.EXE\"");
	L("EnableRudder = 0");
	L("MouseAiming = 0");
	for (i = 0; i < MAXMOUSEBUTTONS; i++)
	{
		L("MouseButton%d = \"%s\"", i, mousedefaults[i]);
		L("MouseButtonClicked%d = \"%s\"", i, mouseclickeddefaults[i]);
	}
	for (i = 0; i < MAXMOUSEAXES; i++)
	{
		L("MouseAnalogAxes%d = \"%s\"", i, mouseanalogdefaults[i]);
		L("MouseDigitalAxes%d_0 = \"%s\"", i, mousedigitaldefaults[i * 2]);
		L("MouseDigitalAxes%d_1 = \"%s\"", i, mousedigitaldefaults[i * 2 + 1]);
		L("MouseAnalogScale%d = 65536", i);
	}
	for (i = 0; i < MAXJOYBUTTONS; i++)
	{
		L("JoystickButton%d = \"%s\"", i, joystickdefaults[i]);
		L("JoystickButtonClicked%d = \"%s\"", i, joystickclickeddefaults[i]);
	}
	for (i = 0; i < MAXJOYAXES; i++)
	{
		L("JoystickAnalogAxes%d = \"%s\"", i, joystickanalogdefaults[i]);
		L("JoystickDigitalAxes%d_0 = \"%s\"", i, joystickdigitaldefaults[i * 2]);
		L("JoystickDigitalAxes%d_1 = \"%s\"", i, joystickdigitaldefaults[i * 2 + 1]);
		L("JoystickAnalogScale%d = 65536", i);
	}
	for (i = 0; i < MAXGAMEPADAXES; i++)
	{
		L("GamePadDigitalAxes%d_0 = \"%s\"", i, gamepaddigitaldefaults[i * 2]);
		L("GamePadDigitalAxes%d_1 = \"%s\"", i, gamepaddigitaldefaults[i * 2 + 1]);
	}
	L("");
	L("[Comm Setup]");
	L("ComPort = 2");
	L("IrqNumber = ~");
	L("UartAddress = ~");
	L("PortSpeed = 9600");
	L("ToneDial = 1");
	L("SocketNumber = ~");
	L("NumberPlayers = 2");
	L("ModemName = \"\"");
	L("InitString = \"ATZ\"");
	L("HangupString = \"ATH0=0\"");
	L("DialoutString = \"\"");
	L("PlayerName = \"DUKE\"");
	L("RTSName = \"DUKE.RTS\"");
	L("RTSPath = \".\\\"");
	L("UserPath = \".\\\"");
	L("PhoneNumber = \"\"");
	L("ConnectType = 0");
	for (i = 0; i < 10; i++) L("CommbatMacro#%d = \"%s\"", i, macros[i]);
	L("");
	L("[Misc]");
	L("Executions = 0");
	L("RunMode = 0");
	L("Crosshairs = 1");
#undef L
	fclose(f);
}
