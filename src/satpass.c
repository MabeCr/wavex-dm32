// SPDX-License-Identifier: GPL-3.0-or-later
#include <string.h>
#include "satpass.h"

#define SEC (1.0 / 86400.0)
#define HORIZON 1.5			// days ahead that are searched
enum { PH_START, PH_SCAN, PH_BACK, PH_BRISE, PH_TRACK, PH_BSET, PH_DONE, PH_PEAK };

void psearch_reset(psearch_t *s) { memset(s, 0, sizeof *s); }
int psearch_idle(const psearch_t *s) { return s->ph == PH_DONE; }

static double el_at(const sat_t *sat, double lat, double lon, double jd, float *az)
{
	look_t L; look(sat, jd, lat, lon, 0.05, &L);
	if (az) *az = (float)L.az;
	return L.el;
}
static double step_for(double el)	// the next look, days on: a pass is always longer than this at the elevation
{
	return (el > -8 ? 60.0 : el > -20 ? 120.0 : el > -45 ? 240.0 : 360.0) * SEC;
}

static void drop_set(psearch_t *s, pass_t *list, double now, int *changed)
{
	while (s->n && list[0].set_jd < now) {
		memmove(list, list + 1, sizeof(pass_t) * (size_t)(SAT_NP - 1));
		s->n--; memset(&list[s->n], 0, sizeof(pass_t)); *changed = 1;
		if (s->ph == PH_DONE) { s->ph = PH_START; s->done_at = 0; }
	}
	list[0].state = s->n ? 2 : s->ph == PH_DONE ? 3 : s->ph == PH_START && !s->t ? 0 : 1;
}

int psearch_step(psearch_t *s, const sat_t *sat, double lat, double lon, double now, pass_t *list)
{
	int changed = 0;
	drop_set(s, list, now, &changed);
	float az = 0;
	double e, mid;
	switch (s->ph) {
	case PH_DONE:
		if (s->n < SAT_NP && now - s->done_at > 20.0 / 1440.0) s->ph = PH_START;	// the window has moved: look again
		break;
	case PH_START:
		if (s->n >= SAT_NP) { s->ph = PH_DONE; s->done_at = now; break; }
		s->t = s->n ? list[s->n - 1].set_jd + 60 * SEC : now;
		if (s->t < now) s->t = now;
		e = el_at(sat, lat, lon, s->t, &az);
		if (e > 0) {				// a pass is on: walk back to where it began
			s->hi = s->t; s->t -= 30 * SEC; s->cnt = 0; s->ph = PH_BACK;
		} else { s->prev_t = s->t; s->t += step_for(e); s->ph = PH_SCAN; }
		break;
	case PH_SCAN:
		e = el_at(sat, lat, lon, s->t, &az);
		if (e > 0) { s->lo = s->prev_t; s->hi = s->t; s->it = 0; s->ph = PH_BRISE; }
		else {
			s->prev_t = s->t; s->t += step_for(e);
			if (s->t > now + HORIZON) { s->ph = PH_DONE; s->done_at = now; changed = 1; }
		}
		break;
	case PH_BACK:
		e = el_at(sat, lat, lon, s->t, &az);
		if (e > 0 && s->cnt < 80) { s->hi = s->t; s->t -= 30 * SEC; s->cnt++; }
		else { s->lo = s->t; s->it = 0; s->ph = PH_BRISE; }
		break;
	case PH_BRISE:				// the rise is between lo (below) and hi (above)
		mid = (s->lo + s->hi) / 2;
		if (el_at(sat, lat, lon, mid, 0) > 0) s->hi = mid; else s->lo = mid;
		if (++s->it >= 9) {
			s->rise = s->hi; el_at(sat, lat, lon, s->hi, &az); s->rise_az = az;
			s->bel = -90; s->e_prev = 0; s->take = 0; s->t = s->hi + 30 * SEC; s->ph = PH_TRACK;
		}
		break;
	case PH_TRACK:
		e = el_at(sat, lat, lon, s->t, 0);
		if (s->take) { s->be2 = e; s->take = 0; }
		if (e > 0) {
			if (e > s->bel) { s->bel = e; s->bt = s->t; s->be0 = s->e_prev; s->take = 1; s->be2 = e; }
			s->e_prev = e; s->t += 30 * SEC;
			if (s->t > s->rise + 0.1) { s->ph = PH_DONE; s->done_at = now; }	// 2.4 hours up: not a pass
		} else { s->lo = s->t - 30 * SEC; s->hi = s->t; s->it = 0; s->ph = PH_BSET; }
		break;
	case PH_BSET:				// the set is between lo (above) and hi (below)
		mid = (s->lo + s->hi) / 2;
		if (el_at(sat, lat, lon, mid, 0) > 0) s->lo = mid; else s->hi = mid;
		if (++s->it >= 9) {
			s->prev_t = s->lo;		// the set
			s->lo = s->bt - 30 * SEC; s->hi = s->bt + 30 * SEC; s->it = 0; s->ph = PH_PEAK;
		}
		break;
	case PH_PEAK: {				// the peak lies between lo and hi: narrow it, two looks a step
		double m1 = s->lo + (s->hi - s->lo) / 3, m2 = s->hi - (s->hi - s->lo) / 3;
		if (el_at(sat, lat, lon, m1, 0) < el_at(sat, lat, lon, m2, 0)) s->lo = m1; else s->hi = m2;
		if (++s->it < 9) break;
		double pt = (s->lo + s->hi) / 2;
		pass_t *p = &list[s->n < SAT_NP ? s->n : SAT_NP - 1];
		memset(p, 0, sizeof *p);
		p->rise_jd = s->rise; p->set_jd = s->prev_t; p->rise_az = s->rise_az;
		el_at(sat, lat, lon, s->prev_t, &az); p->set_az = az;
		p->max_jd = pt; p->max_el = el_at(sat, lat, lon, pt, 0);
		if (s->n < SAT_NP) s->n++;
		changed = 1;
		s->ph = PH_START;
		}
		break;
	}
	drop_set(s, list, now, &changed);
	return changed;
}

void pass_path(const sat_t *sat, double lat, double lon, const pass_t *p, int n, float *az, float *el)
{
	for (int i = 0; i < n; i++) {
		double t = p->rise_jd + (p->set_jd - p->rise_jd) * i / (n - 1);
		float a; double e = el_at(sat, lat, lon, t, &a);
		az[i] = a; el[i] = (float)(e < 0 ? 0 : e);
	}
}
