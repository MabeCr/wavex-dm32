// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: UTC for the satellite screens. The GPS time wins whenever it is there; between fixes (and before the
// first one, if the time was typed in) a counted clock carries on from the last time it was told. Every GPS time
// re-sets the counted clock, so the first lock after a start puts right whatever it had counted or been given.
#pragma once
#include <stdint.h>

#define SATCLK_NONE 0		// no time known yet
#define SATCLK_COUNTED 1	// counted from a typed time, or from the last GPS time
#define SATCLK_GPS 2		// the GPS time, a few seconds old at most

void satclk_tick(uint32_t ms);		// time passes (and the GPS time, if there, is taken)
int satclk_jd(double *jd);		// UTC as a Julian date; the source (SATCLK_*), 0 and jd untouched when unknown
void satclk_set(int y, int mo, int d, int h, int mi, int s);	// a typed time (UTC); a GPS time overrides it
int satclk_off_s(void);			// the counted clock minus the GPS time at the last GPS time, seconds (0 until one came)
