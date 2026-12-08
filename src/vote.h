// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: vote scan. A scan list whose channels are the sites of one conventional system (every site repeats the
// same calls on its own frequency): the radio listens to the strongest. This is the decision part only: it knows no
// radio. radio.c tells it what the receiver hears each tick and carries out what it answers (see vote.c).
#pragma once
#include <stdint.h>

#define VOTE_MAX 16
enum { VA_NONE, VA_PROBE, VA_FULL, VA_SAMPLE };
// what to do now: PROBE a member (a quick FM look for a carrier), tune it FULLy (its own decoder), or SAMPLE it: a quick
// retune, settle_ms, one signal reading handed back to vote_sample(), then back to the voted site
typedef struct { uint8_t act, m; uint16_t settle_ms; } vote_act_t;
typedef struct {
	uint8_t n, peek; int8_t thr; uint8_t margin;	// the list's own settings (vote_cfg)
	uint8_t ph, cur, pm, strong, rr, round_i, call_m, pcount, start;
	int16_t call_dbm; int32_t avg8;			// the voted site's signal in a call, eight times, averaged
	int16_t sample[VOTE_MAX];
	uint32_t t, idle, hang, since, wait;
} vote_t;

#define VOTE_THR_DEFAULT (-90)
#define VOTE_MARGIN_DEFAULT 6
void vote_cfg(vote_t *v, int n, int thr, int margin, int peek);	// thr 0 / margin 0: the defaults
vote_act_t vote_start(vote_t *v, int cur);				// begin on member cur
// every poll (about 20 ms): dt ms passed; carrier: the tuned member's signal is there; call: its own decoder has a call
// (P25 NAC, DMR colour code, ...); dbm: its signal
vote_act_t vote_tick(vote_t *v, uint32_t dt, int carrier, int call, int dbm);
vote_act_t vote_sample(vote_t *v, int dbm);				// the reading VA_SAMPLE asked for
int vote_cur(const vote_t *v);						// the voted member
