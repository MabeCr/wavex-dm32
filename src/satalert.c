// SPDX-License-Identifier: GPL-3.0-or-later
// Pass alerts: see satalert.h
#include <string.h>
#include "satalert.h"

static int near(uint32_t a, uint32_t b) { return (a > b ? a - b : b - a) <= SATALERT_MATCH_S; }
static int find(const satalert_pass_t *l, unsigned n, uint32_t norad, uint32_t aos)
{
	for (unsigned i = 0; i < n; i++) if (norad && l[i].norad == norad && near(l[i].aos, aos)) return (int)i;
	return -1;
}
void satalert_init(satalert_t *a) { memset(a, 0, sizeof *a); }
int satalert_marked(const satalert_t *a, uint32_t norad, uint32_t aos) { return find(a->marks, SATALERT_MARKS, norad, aos) >= 0; }
int satalert_toggle(satalert_t *a, uint32_t norad, uint32_t aos)
{
	if (!norad) return 0;
	int at = find(a->marks, SATALERT_MARKS, norad, aos);
	if (at >= 0) { a->marks[at].norad = 0; return 0; }
	unsigned s = 0;
	for (unsigned i = 0; i < SATALERT_MARKS; i++) {
		if (!a->marks[i].norad) { s = i; break; }
		if (a->marks[i].aos < a->marks[s].aos) s = i;
	}
	a->marks[s].norad = norad; a->marks[s].aos = aos;
	return 1;
}
int satalert_is_always(const satalert_t *a, uint32_t norad)
{
	for (unsigned i = 0; norad && i < SATALERT_ALWAYS; i++) if (a->always[i] == norad) return 1;
	return 0;
}
int satalert_toggle_always(satalert_t *a, uint32_t norad)
{
	if (!norad) return 0;
	for (unsigned i = 0; i < SATALERT_ALWAYS; i++) if (a->always[i] == norad) { a->always[i] = 0; return 0; }
	for (unsigned i = 0; i < SATALERT_ALWAYS; i++) if (!a->always[i]) { a->always[i] = norad; return 1; }
	return 0;
}
int satalert_due(satalert_t *a, double now, uint32_t lead_s, uint32_t norad, uint32_t aos)
{
	if (!lead_s || !norad || (double)aos <= now || (double)aos - now > (double)lead_s) return 0;
	int at = find(a->marks, SATALERT_MARKS, norad, aos);
	if (at < 0 && !satalert_is_always(a, norad)) return 0;
	if (find(a->done, SATALERT_DONE, norad, aos) >= 0) return 0;
	a->done[a->done_next].norad = norad; a->done[a->done_next].aos = aos;
	a->done_next = (uint8_t)((a->done_next + 1u) % SATALERT_DONE);
	if (at >= 0) a->marks[at].norad = 0;
	return 1;
}
uint32_t satalert_norad(const char *l)
{
	if (!l || l[0] != '1' || l[1] != ' ') return 0;
	uint32_t v = 0;
	for (int i = 2; i < 7; i++) { if (l[i] == ' ' && !v) continue; if (l[i] < '0' || l[i] > '9') return 0; v = v * 10 + (uint32_t)(l[i] - '0'); }
	return v;
}
void satalert_save(const satalert_t *a, uint8_t *o) { for (unsigned i = 0; i < SATALERT_ALWAYS; i++) for (int b = 0; b < 4; b++) o[i * 4 + b] = (uint8_t)(a->always[i] >> (8 * b)); }
void satalert_load(satalert_t *a, const uint8_t *in)
{
	for (unsigned i = 0; i < SATALERT_ALWAYS; i++) { uint32_t v = 0; for (int b = 0; b < 4; b++) v |= (uint32_t)in[i * 4 + b] << (8 * b); a->always[i] = v == 0xFFFFFFFFu ? 0 : v; }
}
