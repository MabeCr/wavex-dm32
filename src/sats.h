// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include "sgp4.h"
#include "satpass.h"
#define MAXSATS 10
typedef struct { const char *name, *l1, *l2; uint32_t down, up; uint16_t tone; const char *note; } satdef_t;
extern int nsats;
#define NSATS nsats
extern satdef_t satdefs[MAXSATS];
extern sat_t sats[MAXSATS];
extern pass_t plist[MAXSATS][SAT_NP];	// the next passes of each satellite, soonest first; plist[i][0].state: 0 not started, 1 searching, 2 found, 3 none
int sats_from_web(void);		// 1: the list came from the website (My radio > Satellites)
void sats_init(void);
void sats_step(double jd_now, double lat, double lon, int budget);	// pass search, budget look() calls
void sats_reset(void);		// forget the passes (the place or the elements changed)
void sats_focus(int i);		// search this satellite first (-1 none)
uint32_t doppler(uint32_t hz, double rate_kms, int uplink);
