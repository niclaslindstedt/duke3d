# Duke Nukem 3D — vanilla reference

## Purpose

This directory is a **reference copy of the original Duke Nukem 3D (1996; 3D Realms' GPL release of
the 1.5 source, 2003)**, with Ken Silverman's Build engine and Jim Dose's Apogee Sound System. Use it
to check how the original game does things, and how it looks, sounds and behaves: the Build renderer,
actors and the CON script VM, player movement and weapons, sector effects, menus, the sound and FM
music drivers, file formats. Its value depends on it staying vanilla:

- **Do not "improve" the engine or the game code.** No gameplay or bug fixes, no renderer upgrades,
  no new features, no modernised defaults. Answer "how does Duke3D do X" from the code as 3D Realms
  and Ken Silverman wrote it.
- The only acceptable changes are those needed to compile and run on modern macOS and Linux:
  platform layer, 64-bit correctness, compiler fixes. Keep them minimal and comment them
  (`// SDL port: ...`). Add any new deviation to the list below.
- When you cite behavior, cite file and function (e.g. `dukenukem3d/source/PLAYER.C:shoot`,
  `dukenukem3d/SRC/ENGINE.C:drawrooms`).

## Layout

```
duke3d/
  Makefile           make / make data / make run / make clean  (wraps dukenukem3d/Makefile.sdl)
  run.sh             starts ./duke3d (builds first if missing); extra args are passed through
  tools/agentshot.py automation: start a level, place the player, screenshot, fps/state JSON
  tools/getdata.sh, tools/bin2iso.py   `make data`: game data from an install, CD image or zip
  .github/workflows/build.yml  CI: compile on Linux (gcc, clang, x86_64 + aarch64) and macOS, and run the
                     shareware game (downloaded at run time) with tools/agentshot.py
  duke3d             built executable (engine, game, sound in one binary)
  duke3d-shareware   the shareware build (`make shareware`: VOLUMEONE), with data-shareware/
  data/              game data: local only, git-ignored, NEVER commit or publish
    duke3d.grp       the game's group file (art, maps, sounds, music, CONs)
    duke.rts         Remote Ridicule sounds; demo*.dmo (not playable by this version, see Game data)
    game.con, defs.con, user.con   copied from dukenukem3d/testdata/ (the 1.5 CON scripts, GPL)
    DUKE3D.CFG       written on first start with SETUP.EXE's defaults; your settings
    agent/           scratch scripts, the agent's own setup file, captures of tools/agentshot.py
  data-shareware/    the same for the shareware (`make data-shareware`): local only, git-ignored
  dukenukem3d/       3D Realms' GPL release (https://github.com/videogamepreservation/dukenukem3d,
                     commit ef60915) + SDL2 port; see "Deviations" for what changed
    source/          the game (GAME.C main loop, ACTORS.C, PLAYER.C, SECTOR.C, GAMEDEF.C CON compiler
                     and VM, MENUES.C, PREMAP.C, SOUNDS.C, CONFIG.C, RTS.C, ANIMLIB.C) and the MACT headers
    SRC/             Ken Silverman's Build engine source (2000 release): ENGINE.C, CACHE1D.C, MMULTI.C are
                     built; A.ASM is the original assembly of the inner loops (reference); BUILD.C, GAME.C,
                     MULTI.C, KDMENG.C, BSTUB.C are the Build editor and Ken's test game (reference, not built)
    SRC/BUILDC/      Ken's own C version of A.ASM (BUILDC.ZIP, 2003): reference, not built
    audiolib/        Apogee Sound System source; FX_MAN, MULTIVOC, PITCH, LL_MAN, MUSIC, MIDI, AL_MIDI,
                     GMTIMBRE are built, the DOS card drivers (BLASTER, GUS, PAS16, ...) are reference
    UTIL/            Build utilities (KGROUP, EDITART, ...): reference, not built
    extras/          other files of the release (older versions of some game files): reference
    testdata/        the 1.5 GAME.CON, DEFS.CON, USER.CON
    BUILDLIC.TXT     Ken Silverman's Build license (applies to SRC/ and the files derived from it)
    Makefile.sdl     build file for this port (detects Darwin/Linux); objects in build-darwin/ or build-linux/
    sdl/             new code: SDL2 platform layer, MACT replacement, agent commands (see Deviations)
```

## Game data (never committed)

The repository contains **source code only** (and the GPL CON scripts of the source release).
GRP, RTS, demos, maps, art, sounds, the built binary and everything the game writes
(DUKE3D.CFG, savegames GAME*.SAV, screenshots) are git-ignored (`.gitignore` ignores the whole
top-level `data/` and the data file extensions). Never add them, not even with `git add -f`.
Check `git status` before committing. To set up a checkout from your own copy:

```
make data                          # GAMEDIR defaults to ~/Games/duke3d
make data GAMEDIR=/path/to/duke3d  # an installed game, a CD image (.iso, or .bin/.cue), a .zip of one,
                                   # or a directory with one of these
```

`tools/getdata.sh` copies `DUKE3D.GRP`, `DUKE.RTS` and the demos (lowercased) from the game's install
directory of the CD (`ATOMINST/`, `DN3DINST/`), and the Makefile adds the 1.5 CON files from
`dukenukem3d/testdata/`. A raw `.bin` image (2352-byte sectors, as in Redump sets) is converted
with `tools/bin2iso.py`; reading a CD image needs `bsdtar` (macOS: built in as `tar`;
Debian/Ubuntu: `libarchive-tools`) and `unzip` for a `.zip`. In a directory with several images,
the one with "atomic" in its name is used. It prints which GRP it found (by size).

On this machine `~/Games/duke3d` holds:
- `Duke Nukem 3D (USA) (Atomic Edition).zip`: the Atomic Edition CD (Redump .bin/.cue, from
  archive.org), DUKE3D.GRP of 44,356,548 bytes in `ATOMINST/`: episodes 1-4. This is what
  `make data` uses, and the version of the source.
- `Duke_Nukem_3D_Complete_Version_3D_Realms_1996.iso`: the registered 1.3D CD (DUKE3D.GRP of
  26,524,524 bytes in `DN3DINST/`), episodes 1-3. `make data GAMEDIR=~/Games/duke3d/Duke_Nukem_3D_Complete_Version_3D_Realms_1996.iso`.

The shareware (`make shareware data-shareware`, `make run-shareware`): 3D Realms' v1.3D
shareware, `3dduke13.zip` (April 1996; its `DN3DSW13.SHR` is a self-extracting zip with the game),
DUKE3D.GRP of 11,035,779 bytes, episode 1. It is freely distributable, but like all game data it
is never committed: on this machine it is `~/Games/duke3d-shareware/3dduke13.zip` (the default
SWDIR; from https://archive.org/details/3dduke13SW), and CI downloads it at run time. The source
builds the shareware game with `VOLUMEONE` (`DUKE3D.H`; `Makefile.sdl VARIANT=shareware`, objects
in `build-<os>-shareware/`): only episode 1, "UNREGISTERED SHAREWARE" and help/ordering screens,
`BYTEVERSION` 27, `-map` refused. It is the 1.5 source compiled as shareware with the 1.5 CON
scripts, not the 1996 shareware executable.

Versions:
- The CON scripts are always the 1.5 ones of the source release (the game reads files in its
  directory before the GRP, `CACHE1D.C:kopen4load`), as the 1.5 patch installed them. The Atomic
  CD has the 1.4 scripts (a few differences, e.g. the blimp's respawn action); the 1.5 code cannot
  compile the 1.3D scripts inside a 1.3D GRP (`gamestartup` takes more parameters since 1.4).
- With 1.3D data the Atomic additions (episode 4, the new enemies' art and sounds, the "Atomic"
  title logo) are missing: the game shows / plays nothing where it uses them.
- Demos: the released source has `BYTEVERSION` 116 (27 for the shareware build), the Atomic CD's
  DEMO1-3.DMO are version 117 and the 1.3D demos (registered and shareware) have no version byte
  yet (0 there); `GAME.C:opendemoread` rejects all of them, so the
  title loop shows the menu without playing demos (vanilla behavior of this source).

## Build and run

macOS: Homebrew `sdl2` and `pkg-config`. Linux (Debian/Ubuntu; x86_64 and aarch64, gcc or clang):

```
sudo apt install build-essential libsdl2-dev pkg-config libarchive-tools
```

```
make                                   # build ./duke3d
make CC=gcc                            # pick the compiler (Linux: gcc or clang)
make run                               # build if needed, then play (fails if data/duke3d.grp is missing)
make run ARGS="/v1 /l1 /s2"            # straight into E1L1 at skill 2 (the game's own options, /? lists them)
make shareware data-shareware          # the shareware game: ./duke3d-shareware, data-shareware/
make run-shareware
./run.sh -window 1280x960
```

- The first start writes `data/DUKE3D.CFG` with SETUP.EXE's defaults (`sdl/setup.c`, from the
  defaults in `source/_FUNCTIO.H`): keyboard + mouse, 320x200 VGA (`ScreenMode = 2`), Sound
  Blaster 16 for sound and FM music. Edit it like the SETUP program would, or override entries on
  the command line: `-cfg=ScreenMode=1 -cfg=ScreenWidth=640 -cfg=ScreenHeight=480` (VESA modes:
  320x200, 320x240, 320x400, 360x200, 640x350, 640x400, 640x480, 800x600, 1024x768, 1152x864,
  1280x1024, 1600x1200; the game has no video mode menu, SETUP.EXE chose them). Overrides are kept
  when the game writes DUKE3D.CFG at exit.
- Port options (start with `-`, which `GAME.C:checkcommandline` ignores; give values that start
  with `/` as `-name=value`): `-window WxH`, `-fullscreen`, `-novsync`, `-nomouse`, `-hidden`
  (no window), `-game <dir>` (data directory; default `<executable dir>/data`, or `$DUKE3D_DATA`),
  `-cfg=Entry=value`, `-setupfile <file>` (MACT's own option; written with defaults if missing),
  `-agentexec=<file>`, `-agent="<cmds>"`. With `-hidden`, SDL's dummy video driver is used (no
  display needed).
- Every mode is shown at 4:3, as on the monitors of the time (320x200 is stretched like mode 13h on
  a CRT), scaled with nearest neighbour. Cmd/Alt+Enter toggles fullscreen, Cmd+Q quits (macOS),
  closing the window quits like the menu does. The mouse is captured while the window has focus.
- Keys are the PC scan codes MACT used, US layout (`sdl/input_sdl.c`); Cmd works as Alt (strafe)
  on Macs. Joysticks are not supported.
- Frame rate: the game draws as fast as it can (as on DOS); the window presents with vsync
  (`-novsync` to turn it off). Game logic runs at 120 / 4 = 30 updates per second (`TICRATE`,
  `TICSPERFRAME`) from the 120 Hz timer, which runs on its own thread like the PIT interrupt.
- Sound: a Sound Blaster 16 emulation: multivoc mixes into the ring buffer of the "DMA", SDL audio
  plays it and calls `MV_ServiceVoc` per division like the IRQ. Music: AL_MIDI programs the OPL3
  FM chip, emulated by Nuked OPL3 and mixed in at the card's FM volume. `DUKE3D_WAVOUT=file.wav`
  records the output. There is no General MIDI output (MPU-401/AWE32/GUS are not present).
- At exit, the DOS text screen (the ordering/credits screen `DUKE3D.BIN` and the message) is printed
  to the terminal in ANSI colors, if stdout is a terminal (`DUKE3D_NOTEXTSCREEN=1` to skip).

## Agent tooling

Use this to look at how the original game renders a place, or to measure it. `screencapture`
does not work from the agent sandbox, so always use these tools.

### tools/agentshot.py (start here)

```
tools/agentshot.py --map E1L1 --out /tmp/duke/e1l1
tools/agentshot.py --map E1L1 --pos -31243 7160 -158228 --ang 422 --horiz 100 --weapon shotgun \
    --pause --bench 120 --out /tmp/duke/shot
tools/agentshot.py --map E2L1 --width 640 --height 480 --hud 0 --out /tmp/duke/e2l1
tools/agentshot.py --map E4L1 --out /tmp/duke/e4l1        # episode 4 needs the Atomic data
tools/agentshot.py --shareware --map E1L2 --out /tmp/duke/sw   # ./duke3d-shareware, data-shareware/
tools/agentshot.py --map E1L1 --weapon chaingun --cmd "key Up 240" --cmd "key LCtrl 120" --out /tmp/duke/play
tools/agentshot.py --title --out /tmp/duke/title          # title screen (12 s after start)
tools/agentshot.py --map E1L1 --wav /tmp/duke/e1l1.wav --settle 600 --out /tmp/duke/a   # with audio
```

The script runs the game without a window (`--show` to see it) and with the SDL dummy audio driver
(`--sound` for real output), with its own setup file `data/agent/duke3d-agent.cfg` (SETUP defaults,
your DUKE3D.CFG is not used or changed), the screen mode from `--width/--height` (default 320x200),
and warps with the game's own options (`/vE /lL /sS`, `--nomonsters` = `/m`, `--usermap` = `-map`).
When the level is being played it:

1. turns the game's text messages off (`ud.fta_on = 0`; `--messages` keeps them), enables god mode
   (`--no-god` to skip), gives and selects `--weapon`, sets `--hud` (`ud.screen_size`)
2. runs `setpos` (`--pos`, `--ang`, `--horiz`), then any `--cmd` agent commands
3. waits `--settle` game tics (default 60 = 0.5 s: the weapon raise)
4. runs `setpos` again and, with `--pause`, stops the game clock (the world freezes)
5. measures `--bench` frames (default 60), captures the screenshot, and quits

Outputs: `<out>.png` (native resolution, the frame's VGA palette at 8 bits per component),
`<out>.json`, `<out>.log` (game output and command line). The JSON is also printed. Exit code 0 means
success. A run takes 2-5 s (level loading and the settle time).

- `--shareware` runs `./duke3d-shareware` with `data-shareware/` (building it if needed).
- Units are Build's: x/y in map units (a wall of 1024 is 1024 wide), z in units of 1/16 map unit
  (`ceilingz`/`floorz` scale; **larger z is lower**). `--pos` is the player's **eye**
  (`ps[].posx/posy/posz`; the player sprite is at posz + `PHEIGHT` (38<<8)).
  `--ang` is 0..2047 (2048 = 360 degrees, 0 = +x/east, 512 = +y/south), `--horiz` 100 looks straight
  ahead, smaller looks up (the game keeps it in 0..299 with `horizoff`).
- Find coordinates from a run's JSON: `state.setpos` is a ready-to-paste `setpos` line. E1L1's
  player spawns at `setpos -31243 7160 -181472 422 140` and, standing, is at
  `setpos -31243 7160 -158228 422 100` a second later.
- Weapons: `knee pistol shotgun chaingun rpg pipebomb shrinker devastator tripbomb freezer
  handremote expander`, or 0-11 (`source/DUKE3D.H`: `KNEE_WEAPON` ...).
- `--cmd` takes agent commands (below): e.g. `--cmd "give all"`, `--cmd "noclip 1"`,
  `--cmd "key Up 120"` (hold a key for 120 tics), `--cmd "type dnkroz"` (type a cheat code).

JSON fields:
- `bench.fps`: real frame rate over the measured frames (the game is not capped: thousands of fps
  at 320x200 without a window); `frame_ms_avg/max`; `game_tics` (totalclock advance during the
  bench: 0 when paused); `wall_scans_avg/max` (`ENGINE.C` `numscans`, wall segments considered).
- `state`: volume/level/map/level_name/skill, `pos` (eye), `ang`, `horiz`, `horizoff`, `sector`,
  `setpos`, `vel`, `on_ground`, `sector_info` (floorz, ceilingz, picnums, tags), `health`, `armor`,
  `weapon`/`weapon_name`, `ammo[]`, `gotweapon[]`, `inventory`, kills/secrets (and maxima),
  `time_tics`, `god`, `noclip`, `paused`, `totalclock`, `gm` (MODE_* flags), `in_game`,
  `resolution`, `screen_mode` (2 VGA, 1 VESA), `screen_size`, `numsectors`, `numwalls`.

### Agent commands (dukenukem3d/sdl/agent.c; not in vanilla Duke Nukem 3D)

Duke has no console. Commands come from `-agentexec=<file>` (one or more per line, `;`-separated,
`#` comments) and `-agent="<cmds>"`, and run in order between frames, and also from the event
loop while the game waits for a key without drawing (e.g. the shareware's ordering screens):

| Command | Effect |
|---|---|
| `wait_ready` | Wait until a level is being played (MODE_GAME, no menu, typing or help screen) for 10 frames. |
| `wait <frames>` / `wait_tics <n>` / `wait_ms <n>` | Wait N rendered frames / N game tics (totalclock, 120 per second) / N ms. |
| `setpos x y z [ang [horiz]]` | Move the player (eye position; `cur` keeps a value): sets `ps[].pos*` and the interpolation copies, zeroes the velocity, finds the sector (`updatesector`), moves the player sprite (`setsprite`). |
| `setview ang [horiz]` | Turn the player. |
| `getpos` | Print the position as a `setpos` line. |
| `god [0\|1]`, `noclip [0\|1]` | What the cheats `dnkroz` and `dnclip` do (`GAME.C:cheats`), without the message. |
| `give weapons\|ammo\|items\|keys\|all\|<weapon>` | As `dnweapons`, `dnitems`, `dnkeys` (`all` = `dnstuff`); a weapon name gives that weapon with full ammo. |
| `weapon <name\|n>` | Select a weapon with `ACTORS.C:addweapon` (gives it if needed). |
| `set <var> <n>` | `screen_size`, `fta_on`, `crosshair`, `shadows`, `detail`, `tilt`, `brightness` (`ud.*`). |
| `key <name> [tics]` | Hold a key (`KB_KeyDown`, names as in DUKE3D.CFG: `Up`, `LCtrl`, `Space`, `Escape`, `Enter`, `A` ...) for N game tics (default 4; frames while paused). |
| `type <text>` | Put the characters into the keyboard queue (`KB_Getch`): cheat codes, menu text. |
| `pause [0\|1]` | Stop the 120 Hz timer: totalclock stands still, so the game logic and animations freeze while frames are still drawn (unlike the game's own pause, it shows no text). |
| `capture <file.png>` | Write the next finished frame. |
| `bench <frames> <file.json>` | Measure the next N frames, then write bench + state JSON. |
| `info [file.json]` | Write the state JSON (or print it) and print a `setpos` line. |
| `quit` | Exit immediately: DUKE3D.CFG is not written. |

You can also drive the game by hand: `cd data && ../duke3d -hidden /v1 /l1 /s2 -agent="wait_ready;
capture agent/x.png; quit"`. Always make sure no `duke3d` process is left running (`pkill -x duke3d`).

## Deviations from the GPL release

To see the exact edits, diff against the first commits (`git log` starts with the pristine import
of the release, then Ken Silverman's A.C). Every edited line in the original files carries an
`SDL port` comment.

Build setup (`dukenukem3d/Makefile.sdl`):
- The original files are compiled with `sdl/compat.h` force-included: C library headers, DOS/Watcom
  runtime stand-ins (`sdl/dos.c`: case-insensitive `open`/`fopen` like DOS, `_dos_findfirst`,
  `filelength`, `ltoa`, a `printf` family that treats `%ld` as the 32-bit long it was, port I/O and
  `int386` that do nothing / fail), and finally **`#define long int`**: the code needs a 32-bit
  `long` everywhere (map and art structures, fixed-point overflow, `krand`, network and savegame
  layouts). Variables and parameters that hold addresses were changed to `intptr_t` (listed below).
- Watcom's defaults: `-funsigned-char`, `-fwrapv`, `-fno-strict-aliasing`, `-fcommon`; `-std=gnu89`
  for implicit `int`. The original `#include "duke3d.h"` names are lowercase and the files uppercase:
  `build-<os>/inc/` holds lowercase symlinks for Linux.
- `sdl/mkprotos.py` generates `sdl/protos_engine.h` and `sdl/protos_game.h` (included at the end of
  `BUILD.H` and `DUKE3D.H`) from the function definitions: Watcom accepted calls without a
  prototype; a C99 compiler rejects definitions with `short`/`char` parameters after such a call,
  and pointer results would be truncated. Run it again if a function definition changes.

New code in `dukenukem3d/sdl/`:
- `sys_sdl.c`: `main` (calls GAME.C's `main`, renamed `dukemain`), the data directory, the timer
  thread that runs TASK_MAN's tasks (`TS_ScheduleTask` ... the 120 Hz `timerhandler`, the MIDI
  player), the "interrupt" lock with a per-thread interrupt flag (`DisableInterrupts`,
  `RestoreInterrupts`, `_disable`, `_enable`; the timer thread and the audio callback run as
  interrupt handlers), events, the DOS text screen at exit.
- `vid.c`, `ves2_sdl.h`: the video card. `VES2.H` (VESA through DPMI) is replaced: every mode is a
  linear VESA mode with one page, the engine draws into its own buffer and `setvisualpage()` shows
  it; mode 13h (ScreenMode 2) shows the buffer at `nextpage()`. The palette is the VGA DAC's
  (6 bits). `limitrate()` waits for a 70 Hz "retrace" and shows palette changes (fades), as the
  game's `palto()` relies on it. PNG writer for captures.
- `pragmas_c.h`, `engine_c.h`, `a_c.c`: C versions of the Watcom inline assembly (`PRAGMAS.H`,
  the pragmas in `ENGINE.C`, `sgn` in `DUKE3D.H`) and of `A.ASM`. They compute what the x86 code
  did with 32-bit registers (64-bit products, `shrd`, `idiv`, carries, shift counts mod 32,
  `nsqrtasm`/`krecipasm` through the engine's tables). The rasterizers follow A.ASM's calling
  conventions, pixel counts, directions and return values (Ken's `BUILDC/A.C` was written for a
  different ENGINE.C) with plain 32-bit fixed-point stepping: A.ASM's packed-register 4-column
  loops (`vlineasm4`, `mvlineasm4`) and the 4-pixel `hlineasm4` loop are done one column/pixel at a
  time, `slopevlin` interpolates 8 pixels between reciprocals like the assembly. The Pentium Pro/II
  code overlays (`mmxoverlay`) are not reproduced. Voxels (`drawslab`) are not used by Duke's data.
- `mact.c`, `scriplib.c`: MACT386.LIB (binary only in the release) reimplemented from its headers:
  keyboard (`KB_*`), mouse, `CONTROL_*` (keys and mouse buttons mapped to game functions, double
  clicks, analog mouse axes scaled by the sensitivity), `Error`, `CheckParm`, `Safe*`,
  `FindDistance2D/3D` (Apogee's approximations), `SCRIPT_*` (DUKE3D.CFG), and the names the
  case-insensitive DOS linker resolved (`Shutdown`, `PlayMusic`, `testcallback`, `Music_SetVolume`).
  The mouse scaling and other unknowns of MACT are guesses (see `CONTROL_GetInput`).
- `setup.c`: writes DUKE3D.CFG with SETUP.EXE's defaults if it is missing.
- `input_sdl.c`: SDL keys to MACT scan codes, ASCII for `KB_Getch`, mouse counters.
- `blaster_sdl.c`, `audio_sdl.c`, `mv_mix_c.c`: the Sound Blaster 16 (BLASTER.H interface, DMA position,
  IRQ per division), DPMI stubs, the other cards absent; C versions of `MV_MIX.ASM`, `MV_MIX16.ASM`,
  `MVREVERB.ASM` (the mono mixers return the position two samples ahead, as the assembly does).
- `opl.c` + `nuked/` (Nuked OPL3 1.8, LGPL 2.1+, unmodified): the OPL3 behind AL_MIDI's
  `outp`/`inp` (compiled with `SDLPORT_OPL_PORTS`), with time-stamped register writes.
- `agent.c`: the agent commands (above), called after each presented frame.
- `include/`: empty stand-ins for `<dos.h>`, `<conio.h>`, `<i86.h>`, `<io.h>`, ... and `<fcntl.H>`.

Edits in the original files (each marked `SDL port`):
- `PRAGMAS.H` (both copies), `VES2.H`, the pragma blocks at the top of `ENGINE.C`, `sgn` in
  `DUKE3D.H`: Watcom-only parts under `#ifdef __WATCOMC__`, the C versions in `#else`.
- 64-bit: addresses kept in `intptr_t` instead of `long`: `waloff[]` (BUILD.H), and in ENGINE.C
  `frameplace`, `frameoffset`, `asm1`-`asm4`, `palookupoffse[]`, `bufplce[]`, `globalbufplc`,
  `slopalookup[]`, `voxoff[][]`, `bakframeplace[]` and the locals of the drawing functions that hold
  them; the cache (`CACHE1D.C`: `cac[].hand`, `allocache`, `suckcache`, `initcache`);
  `allocatepermanenttile` returns `intptr_t`; `(long)&x` address casts became `(intptr_t)&x`; the
  cache start is aligned with `~(intptr_t)15` (was `& 0xfffffff0`); `savetemp`'s address parameter
  (MENUES.C, FUNCT.H); a local in `ACTORS.C:moveeffectors`.
- 64-bit, CON script: the compiled script keeps addresses of `script[]` entries in 32-bit longs
  (jump targets, labels, actor action/move/ai, `hittype[].temp_data`). They are stored as byte
  offsets from `script[0]` plus `SCRIPT_BIAS` (`SCRIPTENC`/`SCRIPTDEC` in DUKE3D.H replace the
  `(long)` / `(long *)` casts in GAMEDEF.C, GAME.C, MENUES.C), which keeps the original byte
  arithmetic such as `*(long *)(t+8)` valid. Savegames store `actorscrptr[]` and `animateptr[]` as
  32-bit offsets (were written as 4-byte raw pointers); `GAMEDEF.C:loadefs` clears
  `actorscrptr[]` by entries, not by 4-byte words. Savegames of this port are not compatible with
  DOS savegames (`ps[]` contains a pointer).
- Compiler fixes: `TYPES.H` `float128` is `double` (`long double` with the long macro);
  `DUKE3D.H` `TestCallBack(long)` like FUNCT.H; two `kread()` calls in GAME.C with a fourth argument
  (ignored by Watcom) lost it; `<sys\types.h>` became `<sys/types.h>`;
  `MULTIVOC.C:MV_PlayLoopedRaw` `length` is `unsigned long` like its declaration; `_MIDI.H`
  declares `_MIDI_ServiceRoutine` static like MIDI.C; a pointer subtraction cast in MULTIVOC.C.
- File names built in string literals (`char *fn = "game0.sav"; fn[4] = ...` in GAME.C,
  CONFIG.C, MENUES.C) are arrays: Watcom's literals were writable (savegames, demos).
  `GAME.C:minitext`/`minitextshade` uppercase each character into a local instead of writing it
  back into the string (`*t = toupper(*t)` on literals such as the shareware's "ORDER").
  `GAME.C:gameexit` points `t` at "" instead of writing a 0 into the caller's literal `" "`.
- `DUKE3D.H`: `VOLUMEALL` and `PLUTOPAK` are defined unless `VOLUMEONE` is (the shareware build
  defines it on the command line; 3D Realms edited these lines by hand).
- `GAME.C`: the text mode screen (`printstr`, `binscreen`) writes to a buffer instead of 0xb8000;
  `nextpage()` (ENGINE.C) shows the mode 13h buffer instead of copying it to 0xa0000.
- `MMULTI.C:callcommit` does nothing (the COMMIT network driver is a DOS program): no multiplayer.
- `MULTIVOC.C`: `MV_GetVoice` returns NULL when the handle is not playing. The released source
  returned `&VoiceList`, which made `MV_AllocVoice` loop forever on the first sound (the shipped
  AUDIO_WF.LIB must have been built from a slightly different source); the DMA page alignment of
  the mix buffer uses `uintptr_t`; offsets kept in `LoopStart`/`LoopEnd` are cast through `uintptr_t`.

## Where things are

| Area | Files |
|---|---|
| Main loop, startup, timer, input to packets, demos | `source/GAME.C` (`main`, `moveloop`, `domovethings`, `faketimerhandler`, `displayrooms`, `cheats`, `checkcommandline`) |
| Player movement, weapons, input | `source/PLAYER.C` (`processinput`, `getinput`, `shoot`, `displayweapon`), `ACTORS.C:addweapon` |
| Actors, projectiles, effects | `source/ACTORS.C` (`moveactors`, `moveweapons`, `moveeffectors` (sector effectors), `movestandables`) |
| CON compiler and VM | `source/GAMEDEF.C` (`loadefs`, `parsecommand`, `execute`, `parse`) |
| Sectors, switches, doors, damage | `source/SECTOR.C` (`operatesectors`, `checkhitswitch`, `checkhitsprite`, `animatesect`) |
| Level loading, caching | `source/PREMAP.C` (`enterlevel`, `prelevel`, `cacheit`, `newgame`) |
| Menus, savegames, ANM player | `source/MENUES.C` (`menus`, `saveplayer`, `loadplayer`, `playanm`), `ANIMLIB.C` |
| Sound effects and music glue | `source/SOUNDS.C` (`SoundStartup`, `xyzsound`, `playmusic`), `RTS.C` |
| Setup file | `source/CONFIG.C`, `_FUNCTIO.H`, `GAMEDEFS.H` |
| Renderer | `SRC/ENGINE.C` (`drawrooms`, `scansector`, `drawalls`, `wallscan`, `ceilscan`/`florscan`, `grouscan` (slopes), `drawmasks`, `drawsprite`, `rotatesprite`/`dorotatesprite`, `drawmapview`), `sdl/a_c.c` (inner loops) |
| Collision, movement, tags | `SRC/ENGINE.C` (`clipmove`, `pushmove`, `getzrange`, `hitscan`, `neartag`, `cansee`, `updatesector`) |
| Art, palette, tiles | `SRC/ENGINE.C` (`loadpics`, `loadtile`, `loadpalette`, `setbrightness`, `makepalookup`) |
| Group files, cache | `SRC/CACHE1D.C` (`initgroupfile`, `kopen4load`, `allocache`, LZW `kdfread`) |
| Map/sprite structures | `SRC/BUILD.H` (engine), `source/BUILD.H` (game copy), `source/NAMES.H` (tile numbers) |
| Sound mixing | `audiolib/SOURCE/MULTIVOC.C` (voices, VOC/WAV, pitch, 3D pan, reverb), `FX_MAN.C`, `sdl/mv_mix_c.c` |
| Music | `audiolib/SOURCE/MUSIC.C`, `MIDI.C` (MIDI file player), `AL_MIDI.C` (OPL2/OPL3 FM driver), `GMTIMBRE.C` |
| Platform | `sdl/` (see Deviations) |
