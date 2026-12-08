// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: pass prediction, a little at a time. A search keeps the next few passes of one satellite: steps sized to how
// far below the horizon it is, then a bisection to under a second at the rise and the set, and the peak from a parabola
// through three samples. One orbit calculation per call, so the screens stay quick on the radio. (RadioFoundry's
// sat_pass.c, MIT, was the reference for the method.)
#pragma once
#include <stdint.h>
#include "sgp4.h"

#define SAT_NP 4			// passes kept for each satellite
typedef struct {
	int state;			// slot 0 only: 0 not started, 1 searching, 2 found, 3 none in the next day and a half
	double rise_jd, max_jd, set_jd;	// the pass in Julian days (UTC)
	double max_el;			// degrees at the peak
	float rise_az, set_az;		// degrees at the rise and the set
} pass_t;

typedef struct {
	uint8_t ph, it, cnt, n;		// phase, bisection step, steps back, passes found
	uint8_t take;
	double t, lo, hi, prev_t, bt, bel, e_prev, be0, be2, rise, done_at;
	float rise_az;
} psearch_t;

void psearch_reset(psearch_t *s);
int psearch_idle(const psearch_t *s);	// 1 when it has nothing more to look for just now
// One orbit calculation's worth of the search for sat at lat, lon (degrees); now is the Julian date now. Passes that have
// set are dropped from list (SAT_NP entries); returns 1 when list changed.
int psearch_step(psearch_t *s, const sat_t *sat, double lat, double lon, double now, pass_t *list);
// The sky path of a pass: n (az, el) points evenly from the rise to the set
void pass_path(const sat_t *sat, double lat, double lon, const pass_t *p, int n, float *az, float *el);
