#!/usr/bin/env python3
"""bin2iso.py IN.bin OUT.iso -- the data track of a raw CD image (.bin/.cue, 2352-byte sectors,
e.g. a Redump dump of the Duke Nukem 3D Atomic Edition CD) as a plain ISO 9660 image (2048-byte
sectors) that bsdtar can read. Mode 1 sectors: data at offset 16; mode 2 form 1: offset 24.
Used by `make data`."""
import sys


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1], sys.argv[2]
    with open(src, "rb") as f, open(dst, "wb") as o:
        first = f.read(2352)
        if len(first) < 2352 or first[:12] != b"\x00" + b"\xff" * 10 + b"\x00":
            sys.exit(f"{src}: not a raw 2352-byte sector CD image")
        off = 16 if first[15] == 1 else 24
        f.seek(0)
        while True:
            s = f.read(2352)
            if len(s) < 2352:
                break
            o.write(s[off:off + 2048])


if __name__ == "__main__":
    main()
