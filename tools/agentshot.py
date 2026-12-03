#!/usr/bin/env python3.12
"""agentshot.py -- drive vanilla Duke Nukem 3D from scripts: start a level, place the player,
pick a weapon, take a screenshot and collect fps / renderer statistics.
Same interface idea as the Quake tools (../quake2/tools/agentshot.py, ../quake3/tools/agentshot.py).

Examples
  tools/agentshot.py --map E1L1 --out /tmp/duke/e1l1
  tools/agentshot.py --map E1L1 --pos -31243 7160 -158228 --ang 422 --horiz 100 --weapon shotgun \\
      --pause --bench 120 --out /tmp/duke/shot
  tools/agentshot.py --map E2L3 --width 640 --height 480 --hud 0 --out /tmp/duke/x
  tools/agentshot.py --map E1L1 --cmd "noclip 1" --cmd "wait_tics 60" --settle 240 --out /tmp/duke/y
  tools/agentshot.py --title --out /tmp/duke/title      # the title screen / main menu, no level
  tools/agentshot.py --shareware --map E1L1 --out /tmp/duke/sw   # the shareware game (episode 1)

Outputs <out>.png (native resolution), <out>.json (bench + state), <out>.log (game output).
Prints the JSON to stdout. Exit status 0 on success.
Units are Build's: x/y in map units, z in map units * 16 (larger z is lower), positions are the
player's eye (ps[].posx/posy/posz); --ang 0..2047 (0 = +x/east, 512 = +y/south), --horiz 100 = level.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE = os.path.join(ROOT, "duke3d")
DATA = os.path.join(ROOT, "data")
# --shareware: ./duke3d-shareware (VOLUMEONE) with data-shareware/

# source/DUKE3D.H: KNEE_WEAPON .. GROW_WEAPON
WEAPONS = ["knee", "pistol", "shotgun", "chaingun", "rpg", "pipebomb", "shrinker", "devastator",
           "tripbomb", "freezer", "handremote", "expander"]
WEAPON_ALIASES = {"ripper": "chaingun", "rocket": "rpg", "rocketlauncher": "rpg", "freezethrower": "freezer",
                  "shrinkray": "shrinker", "grow": "expander", "growray": "expander", "laser": "tripbomb",
                  "pipe": "pipebomb", "kick": "knee", "foot": "knee"}
MODES = [(320, 200), (320, 240), (320, 400), (360, 200), (640, 350), (640, 400), (640, 480), (800, 600),
         (1024, 768), (1152, 864), (1280, 1024), (1600, 1200)]   # sdl/vid.c


def parse_args():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--map", help="level ExLy, e.g. E1L1 (E4 needs the Atomic data, the shareware has E1)")
    p.add_argument("--shareware", action="store_true",
                   help="run ./duke3d-shareware with data-shareware/ (make shareware data-shareware)")
    p.add_argument("--usermap", help="a .map file in data/ (the game's -map option)")
    p.add_argument("--title", action="store_true", help="no level: capture the title screen / menu")
    p.add_argument("--skill", type=int, default=2, help="0-4 (/s); 2 = Let's Rock (default)")
    p.add_argument("--nomonsters", action="store_true", help="/m: monsters off")
    p.add_argument("--pos", nargs=3, type=int, metavar=("X", "Y", "Z"), help="player eye position (Build units)")
    p.add_argument("--ang", type=int, help="view angle 0-2047 (512 = 90 degrees)")
    p.add_argument("--horiz", type=int, help="view pitch: 100 = level, smaller looks up")
    p.add_argument("--weapon", help=" ".join(WEAPONS) + " (or 0-11)")
    p.add_argument("--no-god", action="store_true", help="don't enable god mode")
    p.add_argument("--pause", action="store_true", help="stop the game clock before measuring/capturing")
    p.add_argument("--hud", type=int, help="screen size (ud.screen_size): 0 full screen, 4 status bar, 8 default ...")
    p.add_argument("--messages", action="store_true", help="keep the game's text messages (default: off)")
    p.add_argument("--settle", type=int, default=60,
                   help="game tics (120/s) to wait after setup (default 60: weapon raise)")
    p.add_argument("--bench", type=int, default=60, help="frames to measure (default 60)")
    p.add_argument("--width", type=int, default=320)
    p.add_argument("--height", type=int, help="default: 200 for 320, else width * 3/4")
    p.add_argument("--cmd", action="append", default=[], help="extra agent command (repeatable), run after setup")
    p.add_argument("--show", action="store_true", help="show the window (default: no window)")
    p.add_argument("--sound", action="store_true", help="real audio output (default: SDL dummy driver)")
    p.add_argument("--wav", help="also write the audio output (effects + music) to this WAV file")
    p.add_argument("--timeout", type=float, default=60)
    p.add_argument("--out", required=True, help="output path without extension")
    a = p.parse_args()
    if not (a.map or a.usermap or a.title):
        p.error("--map, --usermap or --title is required")
    if a.map and not re.fullmatch(r"[eE][1-4][lL]([1-9]|1[01])", a.map):
        p.error("--map is ExLy, e.g. E1L1")
    if a.height is None:
        a.height = 200 if a.width == 320 else a.width * 3 // 4
    if (a.width, a.height) not in MODES:
        p.error("resolution must be one of " + ", ".join(f"{w}x{h}" for w, h in MODES))
    return a


def weapon_name(name):
    key = name.lower().replace(" ", "").replace("-", "")
    if key.isdigit() and int(key) < len(WEAPONS):
        return WEAPONS[int(key)]
    key = WEAPON_ALIASES.get(key, key)
    if key not in WEAPONS:
        sys.exit(f"unknown weapon {name!r}; choose from {', '.join(WEAPONS)}")
    return key


def run(args):
    global ENGINE, DATA
    if args.shareware:
        ENGINE = os.path.join(ROOT, "duke3d-shareware")
        DATA = os.path.join(ROOT, "data-shareware")
    AGENT_DIR = os.path.join(DATA, "agent")   # scratch files, also the agent's DUKE3D.CFG
    if not os.path.exists(ENGINE):
        subprocess.run(["make", "-s", "-C", ROOT] + (["shareware"] if args.shareware else []), check=True)
    if not os.path.exists(os.path.join(DATA, "duke3d.grp")):
        sys.exit(f"{os.path.relpath(DATA, ROOT)}/duke3d.grp missing: run 'make data" +
                 ("-shareware'" if args.shareware else "'"))
    os.makedirs(AGENT_DIR, exist_ok=True)
    out = os.path.abspath(args.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    png, js, log = out + ".png", out + ".json", out + ".log"
    for f in (png, js):
        if os.path.exists(f):
            os.remove(f)
    tag = f"{os.getpid()}"
    script = os.path.join(AGENT_DIR, f"s{tag}.txt")

    # the agent's own setup file (written with SETUP's defaults on first use); the screen mode
    # is set with -cfg; the agent quits without writing it back
    mode = ["-cfg=ScreenMode=2"] if (args.width, args.height) == (320, 200) else ["-cfg=ScreenMode=1"]
    mode += [f"-cfg=ScreenWidth={args.width}", f"-cfg=ScreenHeight={args.height}"]
    cmdline = [ENGINE, "-setupfile", "agent/duke3d-agent.cfg"] + mode + [f"-agentexec=agent/s{tag}.txt", "-novsync"]
    if not args.show:
        cmdline.append("-hidden")
    if args.map:
        cmdline += [f"/v{args.map[1]}", f"/l{args.map[3:]}", f"/s{args.skill}"]
    elif args.usermap:
        cmdline += ["-map", args.usermap, f"/s{args.skill}"]
    if args.nomonsters:
        cmdline.append("/m")

    lines = []
    if args.title:
        lines += ["wait_ms 12000"]
    else:
        lines += ["wait_ready"]
        if not args.messages:
            lines.append("set fta_on 0")
        if not args.no_god:
            lines.append("god 1")
        if args.weapon:
            lines.append(f"weapon {weapon_name(args.weapon)}")
        if args.hud is not None:
            lines.append(f"set screen_size {args.hud}")
        setpos = ""
        if args.pos:
            setpos = "setpos " + " ".join(str(v) for v in args.pos)
            if args.ang is not None or args.horiz is not None:
                setpos += f" {args.ang if args.ang is not None else 'cur'}"
            if args.horiz is not None:
                setpos += f" {args.horiz}"
            lines.append(setpos)
        elif args.ang is not None or args.horiz is not None:
            lines.append("setview " + (str(args.ang) if args.ang is not None else "cur") +
                         (f" {args.horiz}" if args.horiz is not None else ""))
        lines += args.cmd
        lines.append(f"wait_tics {args.settle}")
        if setpos:                       # again, in case the player moved or fell meanwhile
            lines.append(setpos)
        if args.pause:
            lines += ["wait 2", "pause 1", "wait 3"]
    lines += [f"bench {args.bench} {js}", f"capture {png}", "wait 2", "quit"]
    with open(script, "w") as f:
        f.write("\n".join(lines) + "\n")

    env = os.environ.copy()
    if not args.sound:
        env["SDL_AUDIODRIVER"] = "dummy"
    if args.wav:
        env["DUKE3D_WAVOUT"] = os.path.abspath(args.wav)
    env["DUKE3D_NOTEXTSCREEN"] = "1"

    start = time.time()
    output = []

    def reader(stream):
        for line in stream:
            output.append(line)

    with open(log, "w") as logf:
        proc = subprocess.Popen(cmdline, cwd=DATA, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                stdin=subprocess.DEVNULL, text=True, errors="replace")
        t = threading.Thread(target=reader, args=(proc.stdout,), daemon=True)
        t.start()
        try:
            while proc.poll() is None:
                if time.time() - start > args.timeout:
                    print(f"timeout after {args.timeout}s; see {log}", file=sys.stderr)
                    break
                time.sleep(0.05)
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait()
            t.join(timeout=2)
            logf.write(" ".join(cmdline) + "\n")
            logf.write("".join(output))
    os.remove(script)

    if not os.path.exists(js):
        tail = "".join(output[-8:]).strip()
        print(f"no stats written (exit {proc.returncode}); see {log}\n{tail}", file=sys.stderr)
        return 1
    with open(js) as f:
        result = json.load(f)
    result["screenshot"] = png if os.path.exists(png) else None
    result["log"] = log
    if args.wav:
        result["wav"] = os.path.abspath(args.wav)
    with open(js, "w") as f:
        json.dump(result, f, indent=2)
    print(json.dumps(result, indent=2))
    return 0 if result["screenshot"] else 1


if __name__ == "__main__":
    sys.exit(run(parse_args()))
