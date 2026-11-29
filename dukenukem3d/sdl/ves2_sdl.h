// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
// This file has been modified from Ken Silverman's original release

/*
 * SDL port: replaces the body of SRC/VES2.H (VESA 2.0 BIOS calls through DPMI)
 * for ENGINE.C. The "video card" is sdl/vid.c: a linear 8-bit frame buffer
 * that is converted with the current palette and shown in an SDL window
 * whenever the engine flips pages. Every resolution is offered as a VESA
 * linear mode with one page, so the engine always draws into its own buffer
 * (buffermode 1) and setvisualpage() presents it, as with a VESA card that
 * has no room for page flipping.
 */

#include "vid.h"

static char *screen = NULL;
long xres, yres, bytesperline, imageSize, maxpages;
intptr_t frameplace;  // SDL port: address of the buffer the engine draws into
long buffermode, origbuffermode, linearmode;
char permanentupdate = 0, vgacompatible = 1;
intptr_t activepagelookup[64];

	// mode 0x13 (320x200) or 0x03 (text); the frame buffer is set up by setgamemode
void setvmode(long mode)
{
	vid_setvmode(mode);
	if (mode == 0x13) { vid_setmode(320, 200); frameplace = FP_OFF(screen); }
}

void getvalidvesamodes(void)
{
	int i, n;
	validmodecnt = 0;
	n = vid_modecount();
	for (i = 0; i < n && validmodecnt < 256; i++)
	{
		validmode[validmodecnt] = 0x100 + i;
		vid_mode(i, &validmodexdim[validmodecnt], &validmodeydim[validmodecnt]);
		validmodecnt++;
	}
}

long setvesa(long x, long y)
{
	if (vid_setmode(x, y) < 0) return(-1);
	xres = x; yres = y;
	bytesperline = x;
	maxpages = 1;
	linearmode = 1;
	buffermode = origbuffermode = 1;
	imageSize = bytesperline*yres;
	frameplace = FP_OFF(screen);
	activepagelookup[0] = frameplace;
	return(0);
}

long setdacbits(long newdacbits) { (void)newdacbits; return(6L); }

void setactivepage(long dapagenum) { (void)dapagenum; frameplace = FP_OFF(screen); }

void setvisualpage(long dapagenum)
{
	(void)dapagenum;
	vid_present((unsigned char *)FP_OFF(screen), xdim, ydim, bytesperline);
	permanentupdate = 0;
	if (dapagenum >= 0) faketimerhandler();
}

void uninitvesa(void) { }

	// dapal: num entries of 4 bytes (blue, green, red, 0), 6 bits per component
long VBE_setPalette(long start, long num, char *dapal)
{
	vid_setpalette(start, num, (unsigned char *)dapal);
	return(1);
}

long VBE_getPalette(long start, long num, char *dapal)
{
	vid_getpalette(start, num, (unsigned char *)dapal);
	return(1);
}
