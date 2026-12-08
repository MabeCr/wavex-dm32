// SPDX-License-Identifier: GPL-3.0-or-later
#include "satsound.h"
#include "satset.h"
#include "mini.h"

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static int name_ok(const uint8_t *s, int n) { if (n > SS_NAME_MAX) return 0; for (int i = 0; i < n; i++) if (s[i] < 0x20 || s[i] > 0x7E) return 0; return 1; }
static int freq_ok(uint32_t hz) { return hz == 0 || (hz >= 100000000u && hz <= 1300000000u); }
static int tone_ok(uint16_t t) { return t == 0 || (t >= 600 && t <= 2600); }
static int prof_ok(const satsound_prof_t *p) { return freq_ok(p->up_hz) && freq_ok(p->down_hz) && tone_ok(p->up_tone) && tone_ok(p->arm_tone) && p->arm_ms <= 10000 && p->armed_s <= 3600; }
static int prof_zero(const satsound_prof_t *p) { return !(p->up_hz | p->down_hz | p->up_tone | p->arm_tone | p->arm_ms | p->armed_s); }

int satsound_build(uint8_t *out, int max, uint8_t id, uint8_t index, uint8_t count, const char *name, const char *l1, const char *l2, const satsound_prof_t *p)
{
	int nl = 0; while (name && name[nl]) nl++;
	int with = p && !prof_zero(p);
	if (!name || count == 0 || count > SS_SETS_MAX || index >= count || !name_ok((const uint8_t *)name, nl) || (with && !prof_ok(p))) return 0;
	if (!l1 || !l2 || satset_check(l1, l2)) return 0;
	int total = SS_HEAD + nl + 138 + (with ? SS_PROF_LEN : 0);
	if (max < total) return 0;
	out[0] = SS_MAGIC; out[1] = with ? 2 : 1; out[2] = id; out[3] = index; out[4] = count; out[5] = (uint8_t)nl;
	memcpy(out + SS_HEAD, name, (size_t)nl);
	memcpy(out + SS_HEAD + nl, l1, 69); memcpy(out + SS_HEAD + nl + 69, l2, 69);
	if (with) {
		uint8_t *o = out + SS_HEAD + nl + 138;
		put32(o, p->up_hz); put32(o + 4, p->down_hz); put16(o + 8, p->up_tone); put16(o + 10, p->arm_tone); put16(o + 12, p->arm_ms); put16(o + 14, p->armed_s);
	}
	return total;
}

int satsound_parse(const uint8_t *f, int n, satsound_rec_t *r)
{
	if (n < SS_HEAD) return SS_ERR_SHORT;
	if (f[0] != SS_MAGIC) return SS_ERR_MAGIC;
	if (f[1] != 1 && f[1] != 2) return SS_ERR_VERSION;
	int extra = f[1] == 2 ? SS_PROF_LEN : 0, count = f[4], index = f[3], nl = f[5];
	if (count == 0 || count > SS_SETS_MAX || index >= count) return SS_ERR_INDEX;
	if (!name_ok(f + SS_HEAD, nl <= n - SS_HEAD ? nl : SS_NAME_MAX + 1)) return SS_ERR_NAME;
	if (n != SS_HEAD + nl + 138 + extra) return SS_ERR_LENGTH;
	memset(r, 0, sizeof *r);
	r->id = f[2]; r->index = (uint8_t)index; r->count = (uint8_t)count;
	memcpy(r->name, f + SS_HEAD, (size_t)nl);
	memcpy(r->line1, f + SS_HEAD + nl, 69); memcpy(r->line2, f + SS_HEAD + nl + 69, 69);
	if (satset_check(r->line1, r->line2)) return SS_ERR_TLE;
	if (extra) {
		const uint8_t *o = f + SS_HEAD + nl + 138;
		r->prof.up_hz = get32(o); r->prof.down_hz = get32(o + 4); r->prof.up_tone = get16(o + 8);
		r->prof.arm_tone = get16(o + 10); r->prof.arm_ms = get16(o + 12); r->prof.armed_s = get16(o + 14);
		if (!prof_ok(&r->prof)) return SS_ERR_PROFILE;
		r->has_prof = !prof_zero(&r->prof);
	}
	return SS_OK;
}

void satsound_rx_init(satsound_rx_t *rx) { memset(rx, 0, sizeof *rx); }
int satsound_rx_frame(satsound_rx_t *rx, const uint8_t *frame, int n, satsound_rec_t *r)
{
	if (satsound_parse(frame, n, r) != SS_OK) { rx->bad++; return SSRX_BAD; }
	if (!rx->active || r->id != rx->id || r->count != rx->count) {	// a new transfer: the tally starts again
		uint16_t bad = rx->bad;
		memset(rx, 0, sizeof *rx);
		rx->bad = bad; rx->active = 1; rx->id = r->id; rx->count = r->count;
	}
	uint32_t bit = 1u << r->index;
	if (rx->seen & bit) { rx->dups++; return SSRX_DUP; }
	rx->seen |= bit; rx->heard++;
	return SSRX_NEW;
}
