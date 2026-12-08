// SPDX-License-Identifier: GPL-3.0-or-later
#include <string.h>
#include "satarm.h"

// As AMSAT lists them (FM satellites), December 2026; matched by the name in the satellite list
static const satarm_profile_t table[] = { { "SO-50", 744, 2000, 600 } };
const satarm_profile_t *satarm_find(const char *n)
{
	for (unsigned i = 0; i < sizeof table / sizeof table[0]; i++) if (!strcmp(table[i].name, n)) return &table[i];
	return 0;
}

static int reached(uint32_t now, uint32_t until) { return (int32_t)(now - until) >= 0; }	// the clock wraps every 49 days

void satarm_reset(satarm_t *a, const satarm_profile_t *p, uint16_t up_tone)
{
	memset(a, 0, sizeof *a);
	a->up_tone = up_tone;
	if (p) { a->arm_tone = p->arm_tone; a->arm_ms = p->arm_ms; a->armed_s = p->armed_s; }
}
int satarm_start(satarm_t *a, uint32_t now_ms)
{
	if (!a->arm_tone || a->state == SATARM_SENDING) return 0;
	a->state = SATARM_SENDING; a->expired = 0; a->until = now_ms + a->arm_ms;
	return 1;
}
void satarm_abort(satarm_t *a) { if (a->state == SATARM_SENDING) a->state = SATARM_IDLE; }
satarm_out_t satarm_poll(satarm_t *a, uint32_t now_ms)
{
	satarm_out_t o = { 0, a->up_tone, 0 };
	if (a->state == SATARM_SENDING) {
		if (!reached(now_ms, a->until)) { o.key = 1; o.tone = a->arm_tone; return o; }
		a->state = SATARM_ARMED;			// the awake time counts from the carrier's end, when the repeater has heard all of it
		a->until += (uint32_t)a->armed_s * 1000u;
	}
	if (a->state == SATARM_ARMED) {
		if (reached(now_ms, a->until)) { a->state = SATARM_IDLE; a->expired = 1; }
		else o.armed_left_s = (uint16_t)((a->until - now_ms + 999u) / 1000u);
	}
	return o;
}
