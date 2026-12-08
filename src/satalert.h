// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: which satellite pass is worth a chime, and when. A satellite can be marked to alert on every pass (the
// list the settings keep: its NORAD numbers) and single passes can be marked (kept in RAM: forgotten at power off). An
// alert is due once per pass, a lead time before the rise. No hardware and no clock: the caller gives the time.
// (RadioFoundry's sat_alert.c, MIT, was the reference.)
#pragma once
#include <stdint.h>

#define SATALERT_ALWAYS 10u	// satellites marked for every pass
#define SATALERT_MARKS 4u	// single passes marked at once
#define SATALERT_DONE 4u	// passes alerted on lately: not alerted on again
#define SATALERT_MATCH_S 600u	// a pass is "the same" when its rise is this close: a new element set moves it by seconds

typedef struct { uint32_t norad, aos; } satalert_pass_t;
typedef struct {
	satalert_pass_t marks[SATALERT_MARKS], done[SATALERT_DONE];	// norad 0: free
	uint32_t always[SATALERT_ALWAYS];				// norad 0: free
	uint8_t done_next;
} satalert_t;

void satalert_init(satalert_t *a);
int satalert_marked(const satalert_t *a, uint32_t norad, uint32_t aos);
int satalert_toggle(satalert_t *a, uint32_t norad, uint32_t aos);	// mark or unmark one pass; 1 when marked now. All slots taken: the earliest mark goes
int satalert_is_always(const satalert_t *a, uint32_t norad);
int satalert_toggle_always(satalert_t *a, uint32_t norad);		// 1 when on now; 0 when off, or when the list is full
// Is an alert due for this satellite's pass (rise aos, UTC seconds) at time now: lead_s seconds or less before the rise, not yet
// risen, marked (the satellite or the pass) and not alerted on already. True once per pass: it records the alert and takes a
// single mark off. lead_s 0: alerts are off
int satalert_due(satalert_t *a, double now, uint32_t lead_s, uint32_t norad, uint32_t aos);
// the NORAD number out of the first line of an element set (0 when it is not one)
uint32_t satalert_norad(const char *line1);
// the always-list as bytes for the settings (4 bytes each, little-endian) and back
void satalert_save(const satalert_t *a, uint8_t *out);
void satalert_load(satalert_t *a, const uint8_t *in);
