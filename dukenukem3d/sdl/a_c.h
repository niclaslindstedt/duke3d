// "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
// Ken Silverman's official web site: "http://www.advsys.net/ken"
// See the included license file "BUILDLIC.TXT" for license info.
// This file has been modified from Ken Silverman's original release

/* SDL port: prototypes of sdl/a_c.c (the C version of SRC/A.ASM); they
   replace the "extern ... #pragma aux" block at the top of SRC/ENGINE.C.
   Arguments that carry addresses are intptr_t. */
#ifndef SDLPORT_A_C_H
#define SDLPORT_A_C_H

#include <stdint.h>

int32_t mmxoverlay(void);
int32_t sethlinesizes(int32_t, int32_t, intptr_t);
int32_t setpalookupaddress(intptr_t);
int32_t setuphlineasm4(int32_t, int32_t);
int32_t hlineasm4(int32_t, int32_t, int32_t, uint32_t, uint32_t, intptr_t);
int32_t setuprhlineasm4(int32_t, int32_t, int32_t, intptr_t, int32_t, int32_t);
int32_t rhlineasm4(int32_t, intptr_t, int32_t, uint32_t, uint32_t, intptr_t);
int32_t setuprmhlineasm4(int32_t, int32_t, int32_t, intptr_t, int32_t, int32_t);
int32_t rmhlineasm4(int32_t, intptr_t, int32_t, uint32_t, uint32_t, intptr_t);
int32_t setupqrhlineasm4(int32_t, int32_t, int32_t, intptr_t, int32_t, int32_t);
int32_t qrhlineasm4(int32_t, intptr_t, int32_t, uint32_t, uint32_t, intptr_t);
int32_t setvlinebpl(int32_t);
int32_t fixtransluscence(intptr_t);
int32_t prevlineasm1(int32_t, intptr_t, int32_t, uint32_t, intptr_t, intptr_t);
int32_t vlineasm1(int32_t, intptr_t, int32_t, uint32_t, intptr_t, intptr_t);
int32_t setuptvlineasm(int32_t);
int32_t tvlineasm1(int32_t, intptr_t, int32_t, uint32_t, intptr_t, intptr_t);
int32_t setuptvlineasm2(int32_t, intptr_t, intptr_t);
int32_t tvlineasm2(uint32_t, int32_t, intptr_t, intptr_t, uint32_t, intptr_t);
int32_t mvlineasm1(int32_t, intptr_t, int32_t, uint32_t, intptr_t, intptr_t);
int32_t setupvlineasm(int32_t);
int32_t vlineasm4(int32_t, intptr_t);
int32_t setupmvlineasm(int32_t);
int32_t mvlineasm4(int32_t, intptr_t);
void setupspritevline(intptr_t, int32_t, int32_t, int32_t, int32_t, int32_t);
void spritevline(int32_t, uint32_t, int32_t, uint32_t, intptr_t, intptr_t);
void msetupspritevline(intptr_t, int32_t, int32_t, int32_t, int32_t, int32_t);
void mspritevline(int32_t, uint32_t, int32_t, uint32_t, intptr_t, intptr_t);
void tsetupspritevline(intptr_t, int32_t, int32_t, int32_t, int32_t, int32_t);
void tspritevline(int32_t, uint32_t, int32_t, uint32_t, intptr_t, intptr_t);
int32_t mhline(intptr_t, uint32_t, int32_t, int32_t, uint32_t, intptr_t);
int32_t mhlineskipmodify(intptr_t, uint32_t, int32_t, int32_t, uint32_t, intptr_t);
int32_t msethlineshift(int32_t, int32_t);
int32_t thline(intptr_t, uint32_t, int32_t, int32_t, uint32_t, intptr_t);
int32_t thlineskipmodify(intptr_t, uint32_t, int32_t, int32_t, uint32_t, intptr_t);
int32_t tsethlineshift(int32_t, int32_t);
int32_t setupslopevlin(int32_t, intptr_t, int32_t);
int32_t slopevlin(intptr_t, int32_t, intptr_t, int32_t, int32_t, int32_t);
int32_t settransnormal(void);
int32_t settransreverse(void);
int32_t setupdrawslab(int32_t, intptr_t);
int32_t drawslab(int32_t, int32_t, int32_t, int32_t, intptr_t, intptr_t);

#endif
