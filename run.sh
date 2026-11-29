#!/bin/sh
# Launch Duke Nukem 3D (3D Realms GPL source, SDL2 port for macOS and Linux). Extra args go to the
# game, e.g.  ./run.sh -window 1280x960   or   ./run.sh /v1 /l1 /s2
cd "$(dirname "$0")" || exit 1
[ -x ./duke3d ] || make || exit 1
exec ./duke3d "$@"
