// SPDX-License-Identifier: GPL-3.0-or-later
#include <string.h>
#include "satsig.h"

#define OFF 141
#define SEC (1.0 / 86400.0)

void satsig_reset(satsig_t *s, double aos, double los)
{
	memset(s, 0, sizeof *s);
	s->aos = aos; s->los = los; s->t0 = aos - SATSIG_PAD_S * SEC;
	double n = (los + SATSIG_PAD_S * SEC - s->t0) / (SATSIG_STEP_S * SEC) + 1.0;
	s->n = (uint16_t)(n > SATSIG_MAX ? SATSIG_MAX : n < 1 ? 1 : n);
}
int satsig_is(const satsig_t *s, double aos, double los) { return s->n && s->aos == aos && s->los == los; }
int satsig_add(satsig_t *s, double jd, int dbm)
{
	if (!s->n || jd < s->t0) return 0;
	int i = (int)((jd - s->t0) / (SATSIG_STEP_S * SEC));
	if (i >= s->n) return 0;
	int v = dbm + OFF; if (v < 1) v = 1; if (v > 255) v = 255;
	if (s->v[i] < v) s->v[i] = (uint8_t)v;
	return 1;
}
int satsig_has(const satsig_t *s, int i) { return i >= 0 && i < s->n && s->v[i] != 0; }
int satsig_dbm(const satsig_t *s, int i) { return (int)s->v[i] - OFF; }
double satsig_bin_jd(const satsig_t *s, int i) { return s->t0 + i * (SATSIG_STEP_S * SEC); }
void satsig_stats(const satsig_t *s, satsig_stats_t *st)
{
	memset(st, 0, sizeof *st);
	for (int i = 0; i < s->n; i++) {
		if (!s->v[i]) continue;
		int d = satsig_dbm(s, i);
		if (!st->any || d < st->lo) st->lo = (int16_t)d;
		if (!st->any || d > st->hi) { st->hi = (int16_t)d; st->hi_jd = satsig_bin_jd(s, i); }
		st->any = 1; st->samples++;
	}
}
static int f5(int v) { return (v >= 0 ? v / 5 : -((-v + 4) / 5)) * 5; }
void satsig_range(const satsig_stats_t *st, int16_t *lo, int16_t *hi)
{
	if (!st || !st->any) { *lo = -130; *hi = -80; return; }
	int l = f5(st->lo) - 5, h = -f5(-st->hi) + 5;
	if (h - l < 20) { int mid = (l + h) / 2; l = mid - 10; h = mid + 10; }
	if (l < -140) l = -140;
	if (h > -30) h = -30;
	if (h - l < 20) { if (l <= -140) h = l + 20; else l = h - 20; }
	*lo = (int16_t)l; *hi = (int16_t)h;
}
