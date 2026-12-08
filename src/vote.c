// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: vote scan, the decisions (vote.h). The sites are silent between calls, so there is nothing to compare
// then: the vote happens while a call is on the air.
//   HOLD   on the voted site, nothing heard. Kept while it was strong in its last call; after RECHECK with no call, or
//          at once if it was weak or is not known yet, one SWEEP
//   SWEEP  each member in turn, DWELL ms, a quick look for a carrier. A carrier: tune it fully and WAIT for its decoder
//   WAIT   up to PROBE ms for the member's own sync (a P25 frame is 180 ms, so the dwell alone would miss most calls);
//          a call: ROUND, none: the sweep goes on
//   ROUND  a call is on the air on the member in hand: every other member is sampled, then the strongest is voted if it
//          beats the one in hand by the margin (so two near-equal sites don't trade the call back and forth)
//   CALL   on the voted site while the call lasts; its signal is averaged. A weak site (under the threshold) is PEEKed
//          at: one other member sampled every PEEK_GAP ms, the call moves if that one is better by the margin. A good
//          site is never left, so nothing is lost on it. HANG ms after the call ends, back to HOLD
#include "vote.h"

enum { V_HOLD, V_SWEEP, V_WAIT, V_ROUND, V_CALL, V_PEEK };
#define DWELL 150
#define PROBE 700
#define SAMPLE_MS 100
#define PEEK_MS 60
#define PEEK_GAP 2000
#define HANG 1000
#define RECHECK 30000

static vote_act_t act(int a, int m, int settle) { vote_act_t r; r.act = (uint8_t)a; r.m = (uint8_t)m; r.settle_ms = (uint16_t)settle; return r; }

void vote_cfg(vote_t *v, int n, int thr, int margin, int peek)
{
	v->n = (uint8_t)(n < 1 ? 1 : n > VOTE_MAX ? VOTE_MAX : n);
	v->thr = (int8_t)(thr ? thr : VOTE_THR_DEFAULT);
	v->margin = (uint8_t)(margin ? margin : VOTE_MARGIN_DEFAULT);
	v->peek = (uint8_t)(peek != 0);
}
int vote_cur(const vote_t *v) { return v->cur; }

static vote_act_t next_probe(vote_t *v)
{
	if (v->pcount >= v->n) { v->ph = V_HOLD; v->idle = 0; return act(VA_FULL, v->cur, 0); }	// swept them all: back to the voted site
	v->pm = (uint8_t)((v->start + v->pcount++) % v->n);
	v->ph = V_SWEEP; v->t = 0;
	return act(VA_PROBE, v->pm, 0);
}
vote_act_t vote_start(vote_t *v, int cur)
{
	v->cur = (uint8_t)(cur < 0 || cur >= v->n ? 0 : cur);
	v->strong = 0; v->avg8 = 0; v->rr = v->cur; v->idle = v->hang = v->since = v->wait = 0;
	v->start = v->cur; v->pcount = 0;
	return next_probe(v);
}
static int next_other(vote_t *v, int not_m)		// round robin over the members except not_m
{
	if (v->n < 2) return -1;
	do v->rr = (uint8_t)((v->rr + 1) % v->n); while (v->rr == not_m);
	return v->rr;
}
static vote_act_t round_step(vote_t *v)		// the next member to sample, or the verdict
{
	while (v->round_i < v->n && v->round_i == v->call_m) v->round_i++;
	if (v->round_i < v->n) { v->pm = v->round_i++; v->ph = V_ROUND; return act(VA_SAMPLE, v->pm, SAMPLE_MS); }
	int best = -1, bd = -999;
	for (int i = 0; i < v->n; i++) if (i != v->call_m && v->sample[i] > bd) { bd = v->sample[i]; best = i; }
	v->ph = V_CALL; v->hang = 0; v->since = 0;
	if (best >= 0 && bd >= v->call_dbm + v->margin) { v->cur = (uint8_t)best; v->avg8 = bd * 8; return act(VA_FULL, best, 0); }
	v->cur = v->call_m; v->avg8 = v->call_dbm * 8;
	return act(VA_NONE, 0, 0);
}
vote_act_t vote_sample(vote_t *v, int dbm)
{
	if (v->ph == V_ROUND) { v->sample[v->pm] = (int16_t)dbm; return round_step(v); }
	if (v->ph == V_PEEK) {
		v->ph = V_CALL;
		if (dbm >= v->avg8 / 8 + v->margin) { v->cur = v->pm; v->avg8 = dbm * 8; return act(VA_FULL, v->pm, 0); }
	}
	return act(VA_NONE, 0, 0);
}
vote_act_t vote_tick(vote_t *v, uint32_t dt, int carrier, int call, int dbm)
{
	switch (v->ph) {
	case V_HOLD:
		if (call) { v->avg8 = dbm * 8; v->ph = V_CALL; v->hang = 0; v->since = 0; break; }
		v->idle += dt;
		if (!v->strong || v->idle >= RECHECK) { v->start = (uint8_t)((v->cur + 1) % v->n); v->pcount = 0; return next_probe(v); }
		break;
	case V_SWEEP:
		v->t += dt;
		if (carrier) { v->ph = V_WAIT; v->wait = 0; return act(VA_FULL, v->pm, 0); }
		if (v->t >= DWELL) return next_probe(v);
		break;
	case V_WAIT:
		if (call) {
			v->call_m = v->pm; v->cur = v->pm; v->call_dbm = (int16_t)dbm; v->round_i = 0;
			for (int i = 0; i < v->n; i++) v->sample[i] = -999;
			return round_step(v);
		}
		if ((v->wait += dt) >= PROBE) return next_probe(v);
		break;
	case V_CALL:
		if (call) {
			v->avg8 += dbm - v->avg8 / 8; v->hang = 0; v->since += dt;
			if (v->peek && v->avg8 / 8 < v->thr && v->since >= PEEK_GAP) {
				int k = next_other(v, v->cur);
				v->since = 0;
				if (k >= 0) { v->pm = (uint8_t)k; v->ph = V_PEEK; return act(VA_SAMPLE, k, PEEK_MS); }
			}
		} else if ((v->hang += dt) >= HANG) { v->strong = v->avg8 / 8 >= v->thr; v->ph = V_HOLD; v->idle = 0; }
		break;
	default: break;		// ROUND and PEEK wait for their sample
	}
	return act(VA_NONE, 0, 0);
}
