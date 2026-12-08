// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: arming a satellite repeater. SO-50 sleeps until a 2 s carrier with a 74.4 Hz tone wakes it for ten minutes;
// contacts then use the 67.0 Hz tone. A state machine on the caller's millisecond clock: it says when to key and with which
// tone, and how long the repeater stays awake. No hardware: the UI keys the transmitter. (RadioFoundry's sat_profile.c, MIT,
// was the reference.)
#pragma once
#include <stdint.h>

typedef struct { const char *name; uint16_t arm_tone, arm_ms, armed_s; } satarm_profile_t;	// tone in 0.1 Hz
const satarm_profile_t *satarm_find(const char *sat_name);	// the arming a satellite needs, 0 for none

enum { SATARM_IDLE, SATARM_SENDING, SATARM_ARMED };
typedef struct {
	uint8_t state;
	uint8_t expired;		// the last arming ran out its awake time (cleared by the next start)
	uint16_t arm_tone, up_tone, arm_ms, armed_s;
	uint32_t until;			// SENDING: the carrier's end; ARMED: the end of the awake time (ms)
} satarm_t;
typedef struct { uint8_t key; uint16_t tone, armed_left_s; } satarm_out_t;	// what to do now: key the carrier; the tone for any transmission; seconds of awake time left

void satarm_reset(satarm_t *a, const satarm_profile_t *p, uint16_t up_tone);	// p 0: no arming
int satarm_start(satarm_t *a, uint32_t now_ms);	// 0 (nothing changes) for a satellite that needs none, or while the carrier is on the air
void satarm_abort(satarm_t *a);			// the carrier stopped early: not armed (an armed repeater stays armed)
satarm_out_t satarm_poll(satarm_t *a, uint32_t now_ms);
