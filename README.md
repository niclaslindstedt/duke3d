# Duke Nukem 3D for macOS and Linux (3D Realms GPL source) — vanilla reference

Native macOS (Apple Silicon / x86_64) and Linux (x86_64 / aarch64) build of the original Duke Nukem
3D source released by 3D Realms under the GPL in 2003 (version 1.5, with Ken Silverman's Build
engine and the Apogee Sound System; https://github.com/videogamepreservation/dukenukem3d, commit
`ef60915`). It is meant as a **vanilla reference**: you can check how the original game works, looks,
sounds and performs. The game and engine code in `dukenukem3d/` is unchanged except for 64-bit and
compiler fixes. The SDL2 platform layer (video, input, Sound Blaster 16 and OPL3 FM emulation), a
reimplementation of the binary-only MACT library, C versions of the assembly, and the automation
tooling live in `dukenukem3d/sdl/` and `tools/`.

The first commit is the pristine import of the release, so `git diff <first commit>` shows every
change.

## Requirements

macOS (Homebrew):

    brew install sdl2 pkg-config

Debian / Ubuntu:

    sudo apt install build-essential libsdl2-dev pkg-config libarchive-tools

## Game data (not included)

This repository contains source code only. Duke Nukem 3D's data is copyrighted: copy it from your
own copy of the game (an install, or the CD image):

    make data                              # from ~/Games/duke3d
    make data GAMEDIR=/path/to/duke3d      # DUKE3D.GRP, DUKE.RTS (+ demos) -> data/

GAMEDIR can be an installed game, a CD image (.iso or .bin/.cue) or a .zip of one. The Atomic
Edition (1.4/1.5, episodes 1-4) matches the source; the registered 1.3D CD works for episodes 1-3.
`make data` also puts the CON scripts of the 1.5 source release next to the GRP.

The shareware v1.3D (3D Realms' `3dduke13.zip`, episode 1) has its own build of the source:

    make shareware data-shareware          # ./duke3d-shareware, data from ~/Games/duke3d-shareware (SWDIR=...)
    make run-shareware

## Build and run

    make             # build ./duke3d
    make run         # build if needed, then play (ARGS="/v1 /l1 /s2" warps to E1L1)
    ./run.sh         # same as make run

The first start writes `data/DUKE3D.CFG` with SETUP.EXE's defaults (320x200, keyboard and mouse,
Sound Blaster 16). Other screen modes (SETUP.EXE's job on DOS): edit the file or use
`-cfg=ScreenMode=1 -cfg=ScreenWidth=640 -cfg=ScreenHeight=480`. Cmd/Alt+Enter toggles fullscreen, Cmd+Q quits on macOS.

## Automation

    tools/agentshot.py --map E1L1 --weapon shotgun --pause --out /tmp/shot

This starts E1L1, gives and selects the shotgun, freezes the game clock, writes `/tmp/shot.png` and
`/tmp/shot.json` (fps, player state). See `AGENTS.md`.

## License

GPL v2: see `LICENSE` (`dukenukem3d/GNU.TXT`). The Build engine source in `dukenukem3d/SRC/` and the
files derived from it are under Ken Silverman's Build license: `dukenukem3d/BUILDLIC.TXT`
(non-commercial, free distribution only). The Nuked OPL3 emulator in `dukenukem3d/sdl/nuked/` is
LGPL 2.1 or later.
