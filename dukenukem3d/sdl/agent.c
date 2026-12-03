/*
 * SDL port: agent commands (debug aids, not original; they do not change game
 * or renderer behavior). Duke Nukem 3D has no console, so the commands come
 * from a script: -agentexec=<file> (one or more commands per line, separated
 * by ';', '#' comments) and/or -agent="<cmds>". They run in order, between
 * frames (sdl/vid.c calls agent_frame() after each presented frame, and from
 * the event loop when the game waits without drawing for 50 ms):
 *
 *   wait_ready              wait until a level is being played (no menu)
 *   wait <frames>           wait for N rendered frames
 *   wait_tics <tics>        wait until the game clock (totalclock, 120 per second) advanced N
 *   wait_ms <ms>            wait N milliseconds of real time
 *   setpos x y z [ang [horiz]]   move the player (Build units, see AGENTS.md; "cur" keeps a value)
 *   setview ang [horiz]     turn the player
 *   getpos                  print the position as a setpos line
 *   god [0|1]  noclip [0|1] as the cheats dnkroz and dnclip, without messages
 *   give weapons|ammo|items|keys|all|<weapon>
 *   weapon <n|name>         select a weapon (gives it if needed), as addweapon()
 *   set <var> <value>       screen_size, fta_on, crosshair, shadows, detail, tilt, brightness
 *   key <name> [tics]       hold a key (KB_KeyDown) for N game tics (default 4; frames while paused)
 *   type <text>             put characters in the keyboard queue (cheats, menus)
 *   pause [0|1]             stop the 120 Hz game clock (totalclock): the world freezes
 *   capture <file.png>      write the next finished frame (native resolution)
 *   bench <frames> <file.json>  measure the next N frames, write bench + state JSON
 *   info [file.json]        write (or print) the state JSON
 *   quit                    exit at once (DUKE3D.CFG is not written)
 *
 * Compiled like the game code (sdl/compat.h).
 */
#include "duke3d.h"
#include "sys_sdl.h"
#include "vid.h"

int32_t sdlport_microseconds(void);
extern short numscans, numhits, numbunches;
extern volatile int sys_timerpaused;

#define MAXCMDS 512
static char *cmds[MAXCMDS];
static int ncmds, curcmd, loaded;
static int waitframes, waitready, readysince = -1;
static long waittics_until = -1;
static int32_t waitms_until;
static int waitms_active;
static int keyheld, keyframes;
static long keyuntil;
static char capturefile[256];
static int benchframes, benchleft;
static char benchfile[256];
static int32_t lastframe_us, benchstart_us, ftimes_max;
static double ftimes_sum, sum_bunches, sum_scans, sum_hits;
static int max_bunches, max_scans, max_hits;
static long benchclock0;

static void addcmd(const char *c)
{
	while (*c == ' ' || *c == '\t') c++;
	if (!*c || *c == '#' || ncmds >= MAXCMDS) return;
	cmds[ncmds] = (char *)malloc(strlen(c) + 1);
	strcpy(cmds[ncmds], c);
	{   /* trim */
		char *e = cmds[ncmds] + strlen(cmds[ncmds]);
		while (e > cmds[ncmds] && (e[-1] == ' ' || e[-1] == '\r' || e[-1] == '\n' || e[-1] == '\t')) *--e = 0;
	}
	ncmds++;
}

static void addline(char *line)
{
	char *p = line, *q;
	char *hash = strchr(line, '#');
	if (hash) *hash = 0;
	while ((q = strchr(p, ';')) != NULL) { *q = 0; addcmd(p); p = q + 1; }
	addcmd(p);
}

static void load(void)
{
	const char *f = sys_parmvalue("agentexec"), *c = sys_parmvalue("agent");
	loaded = 1;
	if (f)
	{
		FILE *fp = fopen(f, "rb");
		char line[1024];
		if (!fp) { printf("agent: cannot open %s\n", f); exit(1); }
		while (fgets(line, sizeof(line), fp)) addline(line);
		fclose(fp);
	}
	if (c)
	{
		char *tmp = (char *)malloc(strlen(c) + 1);
		strcpy(tmp, c);
		addline(tmp);
		free(tmp);
	}
}

static int ingame(void)
{
	struct player_struct *p = &ps[myconnectindex];
	return (p->gm & MODE_GAME) && !(p->gm & (MODE_MENU | MODE_TYPE | MODE_EOL | MODE_RESTART)) &&
	       ud.show_help == 0 && p->i >= 0;
}

static const char *weaponnames[MAX_WEAPONS] =
	{ "knee", "pistol", "shotgun", "chaingun", "rpg", "pipebomb", "shrinker", "devastator",
	  "tripbomb", "freezer", "handremote", "expander" };

static int agent_weaponnum(const char *s)
{
	int i;
	if (isdigit((unsigned char)s[0])) return atoi(s);
	for (i = 0; i < MAX_WEAPONS; i++) if (!stricmp(s, weaponnames[i])) return i;
	if (!stricmp(s, "chaingun") || !stricmp(s, "ripper")) return CHAINGUN_WEAPON;
	if (!stricmp(s, "freezethrower")) return FREEZE_WEAPON;
	if (!stricmp(s, "shrinker") || !stricmp(s, "shrink")) return SHRINKER_WEAPON;
	if (!stricmp(s, "grow")) return GROW_WEAPON;
	return -1;
}

static void setpos(long x, long y, long z, int haveang, long ang, int havehoriz, long horiz)
{
	struct player_struct *p = &ps[myconnectindex];
	short sect = p->cursectnum;
	p->posx = p->oposx = p->bobposx = x;
	p->posy = p->oposy = p->bobposy = y;
	p->posz = p->oposz = z;
	p->posxv = p->posyv = p->poszv = 0;
	if (haveang) p->ang = p->oang = (short)(ang & 2047);
	if (havehoriz) { p->horiz = p->ohoriz = horiz; p->horizoff = p->ohorizoff = 0; }
	updatesector(x, y, &sect);
	if (sect >= 0) p->cursectnum = sect;
	if (p->i >= 0)
	{
		setsprite(p->i, x, y, z + PHEIGHT);
		sprite[p->i].ang = p->ang;
		hittype[p->i].bposx = x; hittype[p->i].bposy = y; hittype[p->i].bposz = z + PHEIGHT;
	}
}

static void printpos(FILE *f)
{
	struct player_struct *p = &ps[myconnectindex];
	fprintf(f, "setpos %d %d %d %d %d\n", (int)p->posx, (int)p->posy, (int)p->posz, (int)p->ang, (int)p->horiz);
}

static void godmode(int on)
{
	struct player_struct *p = &ps[myconnectindex];
	ud.god = on;
	if (on)
	{
		int i;
		sprite[p->i].cstat = 257;
		for (i = 0; i < 6; i++) hittype[p->i].temp_data[i] = 0;
		sprite[p->i].hitag = 0;
		sprite[p->i].lotag = 0;
		sprite[p->i].pal = p->palookup;
	}
	else
	{
		hittype[p->i].extra = -1;
		p->last_extra = max_player_health;
	}
	sprite[p->i].extra = max_player_health;
	hittype[p->i].extra = 0;
}

static void give(const char *what)
{
	struct player_struct *p = &ps[myconnectindex];
	int w;
	if (!stricmp(what, "weapons") || !stricmp(what, "all"))
		for (w = PISTOL_WEAPON; w < MAX_WEAPONS; w++)
		{   /* dnweapons */
			addammo(w, p, max_ammo_amount[w]);
			p->gotweapon[w] = 1;
		}
	if (!stricmp(what, "ammo"))
		for (w = PISTOL_WEAPON; w < MAX_WEAPONS; w++) p->ammo_amount[w] = max_ammo_amount[w];
	if (!stricmp(what, "items") || !stricmp(what, "all"))
	{   /* dnitems */
		p->steroids_amount = 400;
		p->heat_amount = 1200;
		p->boot_amount = 200;
		p->shield_amount = 100;
		p->scuba_amount = 6400;
		p->holoduke_amount = 2400;
		p->jetpack_amount = 1600;
		p->firstaid_amount = max_player_health;
	}
	if (!stricmp(what, "keys") || !stricmp(what, "all")) p->got_access = 7;
	if ((w = agent_weaponnum(what)) >= 0 && w < MAX_WEAPONS)
	{
		p->gotweapon[w] = 1;
		if (p->ammo_amount[w] < max_ammo_amount[w]) addammo(w, p, max_ammo_amount[w]);
	}
}

static void writestate(FILE *f)
{
	struct player_struct *p = &ps[myconnectindex];
	int i, lev = ud.volume_number * 11 + ud.level_number;
	spritetype *s = (p->i >= 0) ? &sprite[p->i] : NULL;
	fprintf(f, "  \"state\": {\n");
	fprintf(f, "    \"volume\": %d, \"level\": %d, \"map\": \"E%dL%d\", \"level_name\": \"%s\", \"skill\": %d,\n",
	        ud.volume_number + 1, ud.level_number + 1, ud.volume_number + 1, ud.level_number + 1,
	        (lev >= 0 && lev < 44) ? level_names[lev] : "", ud.player_skill);
	if (boardfilename[0]) fprintf(f, "    \"boardfile\": \"%s\",\n", boardfilename);
	fprintf(f, "    \"pos\": [%d, %d, %d], \"ang\": %d, \"horiz\": %d, \"horizoff\": %d, \"sector\": %d,\n",
	        (int)p->posx, (int)p->posy, (int)p->posz, (int)p->ang, (int)p->horiz, (int)p->horizoff, (int)p->cursectnum);
	fprintf(f, "    \"setpos\": \"setpos %d %d %d %d %d\",\n", (int)p->posx, (int)p->posy, (int)p->posz, (int)p->ang, (int)p->horiz);
	fprintf(f, "    \"vel\": [%d, %d, %d], \"on_ground\": %d,\n", (int)p->posxv, (int)p->posyv, (int)p->poszv, (int)p->on_ground);
	if (p->cursectnum >= 0 && p->cursectnum < numsectors)
	{
		sectortype *sc = &sector[p->cursectnum];
		fprintf(f, "    \"sector_info\": {\"floorz\": %d, \"ceilingz\": %d, \"floorpicnum\": %d, \"ceilingpicnum\": %d, \"lotag\": %d, \"hitag\": %d},\n",
		        (int)sc->floorz, (int)sc->ceilingz, sc->floorpicnum, sc->ceilingpicnum, sc->lotag, sc->hitag);
	}
	fprintf(f, "    \"health\": %d, \"armor\": %d, \"weapon\": %d, \"weapon_name\": \"%s\",\n",
	        s ? s->extra : 0, p->shield_amount, p->curr_weapon,
	        (p->curr_weapon >= 0 && p->curr_weapon < MAX_WEAPONS) ? weaponnames[p->curr_weapon] : "");
	fprintf(f, "    \"ammo\": [");
	for (i = 0; i < MAX_WEAPONS; i++) fprintf(f, "%s%d", i ? ", " : "", p->ammo_amount[i]);
	fprintf(f, "],\n    \"gotweapon\": [");
	for (i = 0; i < MAX_WEAPONS; i++) fprintf(f, "%s%d", i ? ", " : "", p->gotweapon[i]);
	fprintf(f, "],\n");
	fprintf(f, "    \"inventory\": {\"firstaid\": %d, \"steroids\": %d, \"holoduke\": %d, \"jetpack\": %d, \"nightvision\": %d, \"scuba\": %d, \"boots\": %d, \"keys\": %d},\n",
	        p->firstaid_amount, p->steroids_amount, p->holoduke_amount, p->jetpack_amount, p->heat_amount,
	        p->scuba_amount, p->boot_amount, p->got_access);
	fprintf(f, "    \"kills\": %d, \"max_kills\": %d, \"secrets\": %d, \"max_secrets\": %d, \"time_tics\": %d,\n",
	        p->actors_killed, p->max_actors_killed, p->secret_rooms, p->max_secret_rooms, (int)p->player_par);
	fprintf(f, "    \"god\": %d, \"noclip\": %d, \"paused\": %d, \"totalclock\": %d, \"gm\": %d, \"in_game\": %d,\n",
	        ud.god, ud.clipping, sys_timerpaused, (int)totalclock, p->gm, ingame());
	fprintf(f, "    \"resolution\": [%d, %d], \"screen_mode\": %d, \"screen_size\": %d, \"numsectors\": %d, \"numwalls\": %d\n",
	        (int)xdim, (int)ydim, (int)vidoption, ud.screen_size, numsectors, numwalls);
	fprintf(f, "  }\n");
}

static int writejson(const char *file, int withbench)
{
	FILE *f = file ? fopen(file, "wb") : stdout;
	if (!f) { printf("agent: cannot write %s\n", file); return -1; }
	fprintf(f, "{\n");
	if (withbench)
	{
		double n = benchframes > 0 ? benchframes : 1;
		int32_t t = sdlport_microseconds() - benchstart_us;
		fprintf(f, "  \"bench\": {\n");
		fprintf(f, "    \"frames\": %d, \"seconds\": %.4f, \"fps\": %.2f,\n", benchframes, t / 1e6, benchframes / (t / 1e6));
		fprintf(f, "    \"frame_ms_avg\": %.3f, \"frame_ms_max\": %.3f, \"game_tics\": %d,\n",
		        ftimes_sum / n / 1000.0, ftimes_max / 1000.0, (int)(totalclock - benchclock0));
		fprintf(f, "    \"wall_scans_avg\": %.1f, \"wall_scans_max\": %d\n", sum_scans / n, max_scans);
		fprintf(f, "  },\n");
	}
	writestate(f);
	fprintf(f, "}\n");
	if (file) fclose(f); else fflush(f);
	return 0;
}

static kb_scancode keycode(const char *name)
{
	kb_scancode k = KB_StringToScanCode((char *)name);
	if (!k)
	{
		if (!stricmp(name, "esc") || !stricmp(name, "escape")) k = sc_Escape;
		else if (!stricmp(name, "enter") || !stricmp(name, "return")) k = sc_Return;
		else if (!stricmp(name, "space")) k = sc_Space;
	}
	return k;
}

	/* runs one command; returns 0 if the queue has to wait */
static int run(char *c)
{
	char a[64], b[256];
	long v[5];
	int n;
	a[0] = b[0] = 0;
	sscanf(c, "%63s %255[^\n]", a, b);

	if (!stricmp(a, "wait_ready"))
	{
		if (!ingame()) { readysince = -1; return 0; }
		if (readysince < 0) readysince = (int)vid_framecount();
		return (int)vid_framecount() - readysince >= 10;
	}
	if (!stricmp(a, "wait")) { waitframes = atoi(b); return 1; }
	if (!stricmp(a, "wait_tics")) { waittics_until = totalclock + atoi(b); return 1; }
	if (!stricmp(a, "wait_ms")) { waitms_until = sdlport_microseconds() + atoi(b) * 1000; waitms_active = 1; return 1; }
	if (!stricmp(a, "setpos") || !stricmp(a, "setview"))
	{
		/* setpos x y z [ang [horiz]], setview ang [horiz]; "cur" keeps a value */
		struct player_struct *p = &ps[myconnectindex];
		char *tok, *save = NULL;
		int have[5] = { 0, 0, 0, 0, 0 }, first = !stricmp(a, "setview") ? 3 : 0;
		v[0] = p->posx; v[1] = p->posy; v[2] = p->posz; v[3] = p->ang; v[4] = p->horiz;
		for (n = first, tok = strtok_r(b, " \t", &save); tok && n < 5; tok = strtok_r(NULL, " \t", &save), n++)
			if (stricmp(tok, "cur")) { v[n] = atoi(tok); have[n] = 1; }
		setpos(v[0], v[1], v[2], have[3], v[3], have[4], v[4]);
		return 1;
	}
	if (!stricmp(a, "getpos")) { printpos(stdout); return 1; }
	if (!stricmp(a, "god")) { godmode(b[0] ? atoi(b) != 0 : !ud.god); return 1; }
	if (!stricmp(a, "noclip")) { ud.clipping = b[0] ? atoi(b) != 0 : !ud.clipping; return 1; }
	if (!stricmp(a, "give")) { give(b); return 1; }
	if (!stricmp(a, "weapon"))
	{
		int w = agent_weaponnum(b);
		if (w >= 0 && w < MAX_WEAPONS)
		{
			struct player_struct *p = &ps[myconnectindex];
			if (w != KNEE_WEAPON && p->ammo_amount[w] <= 0) addammo(w, p, max_ammo_amount[w]);
			addweapon(p, (short)w);
		}
		return 1;
	}
	if (!stricmp(a, "set"))
	{
		char var[64]; int val = 0;
		if (sscanf(b, "%63s %d", var, &val) == 2)
		{
			if (!stricmp(var, "screen_size")) ud.screen_size = val;
			else if (!stricmp(var, "fta_on")) ud.fta_on = val;
			else if (!stricmp(var, "crosshair")) ud.crosshair = val;
			else if (!stricmp(var, "shadows")) ud.shadows = val;
			else if (!stricmp(var, "detail")) ud.detail = val;
			else if (!stricmp(var, "tilt")) ud.screen_tilting = val;
			else if (!stricmp(var, "brightness")) { ud.brightness = val; setbrightness(ud.brightness >> 2, &ps[myconnectindex].palette[0]); }
			else printf("agent: unknown variable %s\n", var);
		}
		return 1;
	}
	if (!stricmp(a, "key"))
	{
		char name[64]; int frames = 4;
		if (sscanf(b, "%63s %d", name, &frames) >= 1)
		{
			kb_scancode k = keycode(name);
			if (!k) { printf("agent: unknown key %s\n", name); return 1; }
			KB_KeyEvent(k, true);
			if (name[0] && !name[1]) KB_Addch((char)tolower((unsigned char)name[0]));
			if (k == sc_Return) KB_Addch(13);
			if (k == sc_Escape) KB_Addch(27);
			if (k == sc_Space) KB_Addch(' ');
			keyheld = k; keyframes = frames; keyuntil = totalclock + frames;
		}
		return 1;
	}
	if (!stricmp(a, "type")) { char *t; for (t = b; *t; t++) KB_Addch(*t); return 1; }
	if (!stricmp(a, "pause")) { sys_timerpaused = b[0] ? atoi(b) != 0 : 1; return 1; }
	if (!stricmp(a, "capture")) { snprintf(capturefile, sizeof(capturefile), "%s", b); return 1; }
	if (!stricmp(a, "bench"))
	{
		char file[256];
		benchframes = 60; file[0] = 0;
		sscanf(b, "%d %255s", &benchframes, file);
		snprintf(benchfile, sizeof(benchfile), "%s", file);
		benchleft = benchframes;
		benchstart_us = lastframe_us = sdlport_microseconds();
		benchclock0 = totalclock;
		ftimes_sum = 0; ftimes_max = 0;
		sum_bunches = sum_scans = sum_hits = 0; max_bunches = max_scans = max_hits = 0;
		return 1;
	}
	if (!stricmp(a, "info")) { writejson(b[0] ? b : NULL, 0); printpos(stdout); return 1; }
	if (!stricmp(a, "quit")) { fflush(stdout); exit(0); }
	printf("agent: unknown command '%s'\n", c);
	return 1;
}

void agent_frame(void)
{
	if (!loaded) load();

	if (keyheld && (totalclock >= keyuntil || (sys_timerpaused && --keyframes <= 0)))
		{ KB_KeyEvent(keyheld, false); keyheld = 0; }

	if (capturefile[0])
	{
		if (vid_writepng(capturefile) == 0) printf("agent: wrote %s\n", capturefile);
		else printf("agent: could not write %s\n", capturefile);
		capturefile[0] = 0;
	}

	if (benchleft > 0)
	{
		int32_t t = sdlport_microseconds(), d = t - lastframe_us;
		lastframe_us = t;
		ftimes_sum += d; if (d > ftimes_max) ftimes_max = d;
		sum_bunches += numbunches; sum_scans += numscans; sum_hits += numhits;
		if (numbunches > max_bunches) max_bunches = numbunches;
		if (numscans > max_scans) max_scans = numscans;
		if (numhits > max_hits) max_hits = numhits;
		if (--benchleft == 0)
		{
			writejson(benchfile[0] ? benchfile : NULL, 1);
			printf("agent: bench %d frames, %.1f fps\n", benchframes,
			       benchframes / ((t - benchstart_us) / 1e6));
		}
		return;
	}

	if (waitframes > 0) { waitframes--; return; }
	if (waittics_until >= 0)
	{
		if (totalclock < waittics_until && !sys_timerpaused) return;
		waittics_until = -1;
	}
	if (waitms_active)
	{
		if ((int32_t)(sdlport_microseconds() - waitms_until) < 0) return;
		waitms_active = 0;
	}
	while (curcmd < ncmds && waitframes == 0 && benchleft == 0 && !keyheld && waittics_until < 0 && !waitms_active)
	{
		if (!run(cmds[curcmd])) break;
		curcmd++;
		if (capturefile[0]) break;   /* the capture is the next frame */
	}
}
