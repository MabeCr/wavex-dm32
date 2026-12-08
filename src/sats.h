// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include "sgp4.h"
#include "satpass.h"
#define MAXSATS 10
typedef struct { const char *name, *l1, *l2; uint32_t down, up; uint16_t tone; const char *note; uint32_t norad; } satdef_t;	// norad: filled in when the list is loaded
extern int nsats;
#define NSATS nsats
extern satdef_t satdefs[MAXSATS];
extern sat_t sats[MAXSATS];
extern pass_t plist[MAXSATS][SAT_NP];	// the next passes of each satellite, soonest first; plist[i][0].state: 0 not started, 1 searching, 2 found, 3 none
int sats_from_web(void);
// The radio's own list (the website's sector, FLASH_TLE, rewritten here): add or update a satellite from its element set,
// or remove one. Each returns 1 when the sector was written and the list reloaded. Removing the last one gives back the built-in list
int sats_put(const char *name, const char *l1, const char *l2, uint32_t down, uint32_t up, uint16_t tone, const char *note);
int sats_delete(int i);
// Receiving element sets by sound (satsound.h): begin stages the list in the shared sector buffer, the frames the decoder passes in are applied
// to it (a satellite the radio has is updated by a later element set; a new one is added while there is room), end writes it
typedef struct { uint8_t heard, count, added, updated, kept, full, refused, bad, dups; } sats_rxs_t;
void sats_rx_begin(void);
void sats_rx_get(sats_rxs_t *s);
int sats_rx_end(void);			// the number of satellites added or updated and now saved; -1 when the flash would not take them
double sats_age_days(int i, double jd_now);	// how old satellite i's element set is		// 1: the list came from the website (My radio > Satellites)
void sats_init(void);
void sats_step(double jd_now, double lat, double lon, int budget);	// pass search, budget look() calls
void sats_reset(void);		// forget the passes (the place or the elements changed)
void sats_focus(int i);		// search this satellite first (-1 none)
uint32_t doppler(uint32_t hz, double rate_kms, int uplink);
