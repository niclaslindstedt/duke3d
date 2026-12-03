#!/bin/sh
# getdata.sh GAMEDIR DATADIR -- copy the game data of your own Duke Nukem 3D into DATADIR (`make data`).
# GAMEDIR can be an installed game (a directory with DUKE3D.GRP), a CD image (.iso, or .bin/.cue
# with 2352-byte sectors), a .zip with such an image, or a directory containing one of them.
# Copies DUKE3D.GRP, DUKE.RTS and the demos, with lowercase names.
set -e
src=$1
out=$2
tools=$(cd "$(dirname "$0")" && pwd)
files="DUKE3D.GRP DUKE.RTS DEMO1.DMO DEMO2.DMO DEMO3.DMO"
tmp="$out/.cdimage"
mkdir -p "$out"

if command -v bsdtar >/dev/null 2>&1; then bsdtar=bsdtar
elif tar --version 2>/dev/null | grep -q bsdtar; then bsdtar=tar
else bsdtar=; fi

cleanup() { rm -f "$tmp.iso" "$tmp.bin"; }
trap cleanup EXIT

findfirst() { find "$1" -maxdepth "$2" -iname "$3" -type f 2>/dev/null | sort | head -1; }

# a .bin/.cue CD image: the data track as an ISO
bin_to_iso() {
	bin=$1
	case "$bin" in *.[cC][uU][eE])
		dir=$(dirname "$bin")
		name=$(sed -n 's/^ *FILE "\(.*\)" BINARY.*/\1/p' "$bin" | head -1)
		bin="$dir/$name" ;;
	esac
	echo "converting the data track of $bin"
	python3 "$tools/bin2iso.py" "$bin" "$tmp.iso"
	image="$tmp.iso"
}

image=
if [ -f "$src" ]; then
	case "$src" in
		*.[iI][sS][oO]) image="$src" ;;
		*.[bB][iI][nN]|*.[cC][uU][eE]) bin_to_iso "$src" ;;
		*.[zZ][iI][pP]) zip="$src" ;;
		*) echo "$src: not an .iso, .bin, .cue or .zip"; exit 1 ;;
	esac
elif [ -z "$(findfirst "$src" 3 duke3d.grp)" ]; then
	# CD images in the directory; with several, prefer the Atomic Edition (1.4/1.5, the
	# version of the source), else the first .iso, .cue, .bin, .zip
	cands=$(find "$src" -maxdepth 1 -type f \( -iname '*.iso' -o -iname '*.cue' -o -iname '*.zip' \) 2>/dev/null | sort)
	[ -n "$cands" ] || cands=$(find "$src" -maxdepth 1 -type f -iname '*.bin' 2>/dev/null | sort)
	pick=$(echo "$cands" | grep -i atomic | head -1)
	[ -n "$pick" ] || pick=$(echo "$cands" | head -1)
	case "$pick" in
		"") ;;
		*.[iI][sS][oO]) image="$pick" ;;
		*.[zZ][iI][pP]) zip="$pick" ;;
		*) bin_to_iso "$pick" ;;
	esac
fi

if [ -n "$zip" ]; then
	# the first .iso or data track .bin in the archive
	m=$(unzip -Z1 "$zip" | grep -i '\.iso$' | head -1)
	if [ -n "$m" ]; then
		echo "unpacking $zip:$m"; unzip -p "$zip" "$m" > "$tmp.iso"; image="$tmp.iso"
	else
		m=$(unzip -Z1 "$zip" | grep -i 'track 0*1)\?\.bin$' | head -1)
		[ -n "$m" ] || m=$(unzip -Z1 "$zip" | grep -i '\.bin$' | head -1)
		[ -n "$m" ] || { echo "$zip: no .iso or .bin inside"; exit 1; }
		echo "unpacking $zip:$m"; unzip -p "$zip" "$m" > "$tmp.bin"; bin_to_iso "$tmp.bin"
	fi
fi

if [ -n "$image" ]; then
	[ -n "$bsdtar" ] || { echo "reading a CD image needs bsdtar (Debian/Ubuntu: libarchive-tools)"; exit 1; }
	list=$($bsdtar -tf "$image")
	for f in $files; do
		# the game's install directory (DN3DINST, ATOMINST), not the shareware of other games
		m=$(echo "$list" | grep -i "\(^\|/\)$f\$" | grep -iv '^share/\|^goodies/\|^preview/' | head -1)
		[ -n "$m" ] || continue
		n=$(echo $f | tr 'A-Z' 'a-z')
		echo "extract $m -> $out/$n"
		$bsdtar -xOf "$image" "$m" > "$out/$n"
	done
else
	for f in $files; do
		p=$(findfirst "$src" 3 "$f")
		[ -n "$p" ] || continue
		n=$(echo $f | tr 'A-Z' 'a-z')
		echo "copy $p -> $out/$n"
		cp "$p" "$out/$n"; chmod 644 "$out/$n"
	done
fi
[ -s "$out/duke3d.grp" ] || { echo "no DUKE3D.GRP found in $src (set GAMEDIR=...)"; exit 1; }
size=$(wc -c < "$out/duke3d.grp" | tr -d ' ')
case $size in
	44356548) echo "DUKE3D.GRP: Atomic Edition (1.4/1.5)" ;;
	26524524) echo "DUKE3D.GRP: registered 1.3D" ;;
	11035779) echo "DUKE3D.GRP: shareware 1.3D (the build is for the registered game)" ;;
	*) echo "DUKE3D.GRP: $size bytes (unknown version)" ;;
esac
