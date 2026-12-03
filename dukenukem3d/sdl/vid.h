/* SDL port: the "video card" (sdl/vid.c): an 8-bit frame buffer shown in an SDL window. */
#ifndef SDLPORT_VID_H
#define SDLPORT_VID_H

int  vid_modecount(void);
void vid_mode(int i, int *x, int *y);
int  vid_setmode(int x, int y);             /* graphics mode of x*y pixels */
void vid_setvmode(int mode);                /* BIOS mode: 0x13 = 320x200, 0x03 = text */
void vid_present(unsigned char *buf, int x, int y, int pitch);
void vid_setpalette(int start, int num, const unsigned char *bgrx6);
void vid_getpalette(int start, int num, unsigned char *bgrx6);

void vid_togglefullscreen(void);
void vid_grabmouse(int on);
void vid_shutdown(void);
void vid_refresh(void);                     /* show a changed palette */
void vid_idle(void);                        /* run agent commands while no frames are drawn */

/* the last presented frame, for tools/agentshot.py */
int  vid_lastframe(const unsigned char **pixels, int *w, int *h, const unsigned char **rgbpal);
int  vid_writepng(const char *filename);    /* last frame as PNG; 0 on success */
int  vid_hidden(void);
unsigned int vid_framecount(void);

#endif
