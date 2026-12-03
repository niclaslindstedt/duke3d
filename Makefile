# Duke Nukem 3D (3D Realms GPL release of the 1.5 source) -- SDL2 build for macOS and Linux, kept as a vanilla reference.
#   make              build ./duke3d
#   make data         copy the game data from your own Duke Nukem 3D into data/
#                     (GAMEDIR: an install, a CD image .iso/.bin+.cue, a .zip of one, or a directory with one)
#   make run          build (if needed) and start the game
#   make shareware, make data-shareware, make run-shareware
#                     the same for the shareware v1.3D (episode 1): ./duke3d-shareware with data-shareware/
#                     (SWDIR: 3dduke13.zip, DN3DSW13.SHR, an install or a directory with one;
#                     default ~/Games/duke3d-shareware)
#   make clean        remove build output
# Pass game arguments with ARGS, e.g.  make run ARGS="-window 1280x960 /v1 /l1"
# Game data is copyrighted and is never part of this repository.

SRC      := dukenukem3d
MAKE_D    = $(MAKE) -s -C $(SRC) -f Makefile.sdl INSTALLDIR=$(CURDIR)
GAMEDIR  ?= $(HOME)/Games/duke3d
SWDIR    ?= $(HOME)/Games/duke3d-shareware
ARGS     ?=

# the CON scripts of the 1.5 source release (GPL, part of this repository), as the 1.5 patch
# installed them: the Atomic CD has the 1.4 scripts, and the 1.5 code cannot compile the 1.3D
# scripts inside a 1.3D (registered or shareware) DUKE3D.GRP
define copy_cons
	@for f in GAME DEFS USER; do n=$$(echo $$f | tr 'A-Z' 'a-z').con; \
		echo "copy $(SRC)/testdata/$$f.CON -> $(1)/$$n"; cp $(SRC)/testdata/$$f.CON $(1)/$$n; done
endef

all:
	$(MAKE_D) install

data:
	@sh tools/getdata.sh "$(GAMEDIR)" data
	$(call copy_cons,data)

run: all
	@[ -f data/duke3d.grp ] || { echo "data/duke3d.grp missing: run 'make data' (GAMEDIR=/path/to/duke3d)"; exit 1; }
	./duke3d $(ARGS)

# the shareware game: compiled with VOLUMEONE, as 3D Realms built the shareware DUKE3D.EXE
shareware:
	$(MAKE_D) VARIANT=shareware install

data-shareware:
	@sh tools/getdata.sh "$(SWDIR)" data-shareware
	$(call copy_cons,data-shareware)

run-shareware: shareware
	@[ -f data-shareware/duke3d.grp ] || { echo "data-shareware/duke3d.grp missing: run 'make data-shareware' (SWDIR=...)"; exit 1; }
	./duke3d-shareware $(ARGS)

clean:
	$(MAKE_D) clean
	$(MAKE_D) VARIANT=shareware clean
	rm -f duke3d duke3d-shareware

.PHONY: all data run shareware data-shareware run-shareware clean
