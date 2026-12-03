# Duke Nukem 3D (3D Realms GPL release of the 1.5 source) -- SDL2 build for macOS and Linux, kept as a vanilla reference.
#   make              build ./duke3d
#   make data         copy the game data from your own Duke Nukem 3D into data/
#                     (GAMEDIR: an install, a CD image .iso/.bin+.cue, a .zip of one, or a directory with one)
#   make run          build (if needed) and start the game
#   make clean        remove build output
# Pass game arguments with ARGS, e.g.  make run ARGS="-window 1280x960 /v1 /l1"
# Game data is copyrighted and is never part of this repository.

SRC      := dukenukem3d
MAKE_D    = $(MAKE) -s -C $(SRC) -f Makefile.sdl INSTALLDIR=$(CURDIR)
GAMEDIR  ?= $(HOME)/Games/duke3d
ARGS     ?=

all:
	$(MAKE_D) install

data:
	@mkdir -p data
	@sh tools/getdata.sh "$(GAMEDIR)" data
	@# the CON scripts of the 1.5 source release (GPL, part of this repository), as the 1.5 patch
	@# installed them: the Atomic CD has the 1.4 scripts, and the 1.5 code cannot compile the 1.3D
	@# scripts inside a 1.3D DUKE3D.GRP
	@for f in GAME DEFS USER; do n=$$(echo $$f | tr 'A-Z' 'a-z').con; \
		echo "copy $(SRC)/testdata/$$f.CON -> data/$$n"; cp $(SRC)/testdata/$$f.CON data/$$n; done

run: all
	@[ -f data/duke3d.grp ] || { echo "data/duke3d.grp missing: run 'make data' (GAMEDIR=/path/to/duke3d)"; exit 1; }
	./duke3d $(ARGS)

clean:
	$(MAKE_D) clean
	rm -f duke3d

.PHONY: all data run clean
