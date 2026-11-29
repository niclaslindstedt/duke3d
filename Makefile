# Duke Nukem 3D (3D Realms GPL release of the 1.5 source) -- SDL2 build for macOS and Linux, kept as a vanilla reference.
#   make              build ./duke3d
#   make data         copy the game data from your own Duke Nukem 3D into data/
#                     (GAMEDIR: an install directory, a CD image, or a directory with one)
#   make run          build (if needed) and start the game
#   make clean        remove build output
# Pass game arguments with ARGS, e.g.  make run ARGS="-window 1280x960 /v1 /l1"
# Game data is copyrighted and is never part of this repository.

SRC      := dukenukem3d
MAKE_D    = $(MAKE) -s -C $(SRC) -f Makefile.sdl INSTALLDIR=$(CURDIR)
GAMEDIR  ?= $(HOME)/Games/duke3d
ARGS     ?=
# files of the registered game, stored with lowercase names
DATAFILES := DUKE3D.GRP DUKE.RTS DEMO1.DMO DEMO2.DMO

all:
	$(MAKE_D) install

data:
	@mkdir -p data
	@set -e; src="$(GAMEDIR)"; iso=""; \
	if [ -f "$$src" ]; then iso="$$src"; \
	elif [ -z "$$(find "$$src" -maxdepth 3 -iname duke3d.grp -type f 2>/dev/null | head -1)" ]; then \
		iso=$$(find "$$src" -maxdepth 1 -iname '*.iso' -type f 2>/dev/null | head -1); fi; \
	if [ -n "$$iso" ]; then \
		if command -v bsdtar >/dev/null 2>&1; then x=bsdtar; \
		elif tar --version 2>/dev/null | grep -q bsdtar; then x=tar; \
		else echo "reading $$iso needs bsdtar (Debian/Ubuntu: libarchive-tools)"; exit 1; fi; \
		for f in $(DATAFILES); do \
			m=$$($$x -tf "$$iso" | grep -i "\(^\|/\)$$f\$$" | head -1); \
			[ -n "$$m" ] || continue; \
			n=$$(echo $$f | tr 'A-Z' 'a-z'); \
			echo "extract $$iso:$$m -> data/$$n"; \
			$$x -xOf "$$iso" "$$m" > "data/$$n"; \
		done; \
	else \
		for f in $(DATAFILES); do \
			p=$$(find "$$src" -maxdepth 3 -iname "$$f" -type f 2>/dev/null | head -1); \
			[ -n "$$p" ] || continue; \
			n=$$(echo $$f | tr 'A-Z' 'a-z'); \
			echo "copy $$p -> data/$$n"; cp "$$p" "data/$$n"; chmod 644 "data/$$n"; \
		done; \
	fi; \
	[ -s data/duke3d.grp ] || { echo "no DUKE3D.GRP found in $(GAMEDIR) (set GAMEDIR=...)"; exit 1; }
	@# the CON scripts of the 1.5 source release (GPL, part of this repository): the 1.5 code
	@# cannot compile the 1.3D scripts inside a 1.3D DUKE3D.GRP
	@for f in GAME DEFS USER; do n=$$(echo $$f | tr 'A-Z' 'a-z').con; \
		echo "copy $(SRC)/testdata/$$f.CON -> data/$$n"; cp $(SRC)/testdata/$$f.CON data/$$n; done

run: all
	@[ -f data/duke3d.grp ] || { echo "data/duke3d.grp missing: run 'make data' (GAMEDIR=/path/to/duke3d)"; exit 1; }
	./duke3d $(ARGS)

clean:
	$(MAKE_D) clean
	rm -f duke3d

.PHONY: all data run clean
