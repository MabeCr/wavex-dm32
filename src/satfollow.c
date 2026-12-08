// SPDX-License-Identifier: GPL-3.0-or-later
#include "satfollow.h"

void satf_retuned(satf_t *f, uint32_t now_ms) { f->last_ms = now_ms ? now_ms : 1; }

int satf_step(satf_t *f, uint32_t now_ms, uint32_t tuned_hz, uint32_t want_hz, int busy)
{
	if (!f->on || busy) return 0;
	uint32_t err = tuned_hz > want_hz ? tuned_hz - want_hz : want_hz - tuned_hz;
	if (err < SATF_THRESHOLD_HZ) return 0;
	if (f->last_ms && now_ms - f->last_ms < SATF_MIN_MS) return 0;
	satf_retuned(f, now_ms);
	return 1;
}
