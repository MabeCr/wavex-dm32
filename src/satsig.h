// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: the receiver's signal level over a satellite pass, for the Chart page: a reading every few seconds kept in bins
// by time, so a stretch with no readings (the radio was not following) stays empty instead of the line closing over it.
// No hardware and no clock of its own: the caller gives the time as a Julian date. (RadioFoundry's sat_sig.c, MIT, was the
// reference.)
#pragma once
#include <stdint.h>

#define SATSIG_STEP_S 2		// seconds a bin covers
#define SATSIG_PAD_S 30		// kept before the rise and after the set
#define SATSIG_MAX 512		// bins: a pass of up to about 16 minutes with its padding

typedef struct {
	double aos, los, t0;	// the pass the readings belong to, and the time of the first bin (Julian dates)
	uint16_t n;		// bins in use
	uint8_t v[SATSIG_MAX];	// 0 nothing read, else dBm + 141 (1..255: -140 dBm or less to +114)
} satsig_t;
typedef struct { int any; uint16_t samples; int16_t lo, hi; double hi_jd; } satsig_stats_t;

void satsig_reset(satsig_t *s, double aos, double los);	// start over for a pass
int satsig_is(const satsig_t *s, double aos, double los);	// are these readings of that pass
int satsig_add(satsig_t *s, double jd, int dbm);	// the bin keeps the highest it is given; 0 if outside the window
int satsig_has(const satsig_t *s, int i);
int satsig_dbm(const satsig_t *s, int i);
double satsig_bin_jd(const satsig_t *s, int i);
void satsig_stats(const satsig_t *s, satsig_stats_t *st);
void satsig_range(const satsig_stats_t *st, int16_t *lo, int16_t *hi);	// the vertical span: 5 dB margins, at least 20 dB, -140..-30
