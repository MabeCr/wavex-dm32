// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: FM satellites. Orbit data: AMSAT's current elements, 5 December 2026 (nasabare.txt). Elements age:
// passes stay good to a minute or so for a few weeks; new ones come with each WaveX build (later: from the website).
#include "sats.h"
#include "fmath.h"
#include "flash.h"
#include "mini.h"
#include "satset.h"
#include "satsound.h"
#include "aprs.h"

#define NBUILT 8
static const satdef_t builtin[NBUILT] = {
	{ "ISS", "1 25544U 98067A   26339.00491399  .00008056  00000-0  15037-3 0  9996",
		 "2 25544  51.6302 174.7198 0007324  96.2338 263.9486 15.49722988598233", 145800000, 145800000, 0, "Voice / SSTV", 0 },
	{ "ISS rptr", "1 25544U 98067A   26339.00491399  .00008056  00000-0  15037-3 0  9996",
		 "2 25544  51.6302 174.7198 0007324  96.2338 263.9486 15.49722988598233", 437800000, 145990000, 670, "Cross-band FM", 0 },
	{ "SO-50", "1 27607U 02058C   26338.94303169  .00001003  00000-0  13563-3 0  9999",
		 "2 27607  64.5525 320.5445 0066259 230.7916 128.7296 14.83382634289781", 436795000, 145850000, 670, "74.4 Hz arms it", 0 },
	{ "PO-101", "1 43678U 18084H   26339.25948186  .00002101  00000-0  16954-3 0  9997",
		 "2 43678  98.1189 183.0023 0011252 330.4461  29.6125 15.01011202441877", 145900000, 437500000, 1413, "Scheduled", 0 },
	{ "AO-91", "1 43017U 17073E   26339.07183263  .00007280  00000-0  30019-3 0  9999",
		 "2 43017  97.4435 202.7955 0145667  97.1336 264.6484 15.15085647491243", 145960000, 435250000, 670, "In sunlight", 0 },
	{ "AO-123", "1 61781U 24199AY  26339.27878581  .00011946  00000-0  31959-3 0  9998",
		 "2 61781  97.2728 206.4013 0014707  56.9299 303.3357 15.38085779160201", 435400000, 145850000, 670, "FM repeater", 0 },
	{ "AO-27", "1 22825U 93061C   26339.17126561  .00000070  00000-0  43631-4 0  9998",
		 "2 22825  98.6694  46.3441 0007645 324.6885  35.3791 14.30979064731454", 436795000, 145850000, 0, "When on", 0 },
	{ "LilacSat-2", "1 40908U 15049K   26339.27350713  .00026516  00000-0  36450-3 0  9992",
		 "2 40908  97.4429  23.0897 0005729   1.5262 358.6009 15.57259087622321", 437200000, 144350000, 0, "FM repeater", 0 },
};
satdef_t satdefs[MAXSATS];
sat_t sats[MAXSATS];
int nsats;
static int web;
int sats_from_web(void) { return web; }
// The website's list (FLASH_TLE): "WXTL", count (u16), record size 176 at byte 8, records from byte 16. A record: name 0-15,
// TLE line 1 16-85, line 2 86-155, down 156, up 160 (u32 Hz), tone 164 (u16, 0.1 Hz), note 166-175. Lines are parsed, then dropped.
static char names[MAXSATS][16], notes[MAXSATS][12];
void sats_init(void)
{
	uint8_t h[12]; static uint8_t r[176]; static char l1[71], l2[71];
	nsats = 0; web = 0;
	if (flash_read(FLASH_TLE, h, sizeof h) && !memcmp(h, "WXTL", 4) && h[8] == 176) {
		int n = h[4] | h[5] << 8; if (n > MAXSATS) n = MAXSATS;
		for (int i = 0; i < n; i++) {
			if (!flash_read(FLASH_TLE + 16 + 176u * (uint32_t)i, r, sizeof r)) break;
			memcpy(names[nsats], r, 15); names[nsats][15] = 0;
			memcpy(l1, r + 16, 70); l1[70] = 0; memcpy(l2, r + 86, 70); l2[70] = 0;
			memcpy(notes[nsats], r + 166, 10); notes[nsats][10] = 0;
			satdef_t *d = &satdefs[nsats];
			d->name = names[nsats]; d->note = notes[nsats]; d->l1 = d->l2 = 0;
			d->norad = satset_norad(l1);
			d->down = (uint32_t)(r[156] | r[157] << 8 | r[158] << 16) | (uint32_t)r[159] << 24;
			d->up = (uint32_t)(r[160] | r[161] << 8 | r[162] << 16) | (uint32_t)r[163] << 24;
			d->tone = (uint16_t)(r[164] | r[165] << 8);
			if (l1[0] != '1' || l2[0] != '2' || !sgp4_init(&sats[nsats], l1, l2)) continue;
			nsats++;
		}
		web = nsats > 0;
	}
	if (!nsats) for (int i = 0; i < NBUILT; i++) { satdefs[i] = builtin[i]; satdefs[i].norad = satset_norad(builtin[i].l1); sgp4_init(&sats[i], builtin[i].l1, builtin[i].l2); nsats++; }
	sats_reset();
}

// ---- the radio's own list: the sector read into the shared 4 KB buffer (the website's list as it is, else the built-in ones), changed, written back ----
extern uint8_t port_sect[4096];
static int store_load(uint8_t *sec)
{
	if (web && flash_read(FLASH_TLE, sec, 4096) && satset_count(sec) > 0) return 1;
	satset_blank(sec);
	for (int i = 0; i < NBUILT; i++) {
		uint8_t r[SATSET_REC];
		satset_rec(r, builtin[i].name, builtin[i].l1, builtin[i].l2, builtin[i].down, builtin[i].up, builtin[i].tone, builtin[i].note);
		satset_put(sec, r);
	}
	return 1;
}
static int store_save(uint8_t *sec)
{
	static uint8_t back[16];
	int ok = flash_save(FLASH_TLE, sec, 4096) && flash_read(FLASH_TLE, back, sizeof back) && !memcmp(back, sec, sizeof back);
	sats_init();
	return ok;
}
int sats_put(const char *name, const char *l1, const char *l2, uint32_t down, uint32_t up, uint16_t tone, const char *note)
{
	sat_t t; uint8_t r[SATSET_REC];
	if (satset_check(l1, l2) || !sgp4_init(&t, l1, l2)) return 0;
	store_load(port_sect);
	satset_rec(r, name, l1, l2, down, up, tone, note);
	return satset_put(port_sect, r) && store_save(port_sect);
}
int sats_delete(int i)
{
	if (i < 0 || i >= nsats) return 0;
	store_load(port_sect);
	int at = satset_find(port_sect, satdefs[i].norad, satdefs[i].name);
	return at >= 0 && satset_del(port_sect, at) && store_save(port_sect);
}
// ---- by sound ----
static satsound_rx_t rx; static satsound_rec_t rrec; static sats_rxs_t rxs; static uint8_t rx_on, rx_dirty;
static void rx_apply(const satsound_rec_t *r)
{
	sat_t t; char name[16];
	if (!sgp4_init(&t, r->line1, r->line2)) { rxs.refused++; return; }	// a deep-space orbit: the model does not handle it
	uint32_t nr = satset_norad(r->line1);
	memcpy(name, r->name, 15); name[15] = 0;
	int at = satset_find(port_sect, nr, name), n = satset_count(port_sect);
	if (at >= 0) {
		uint8_t *rec = port_sect + 16 + SATSET_REC * at;
		int later = satset_epoch(r->line1) > satset_epoch((const char *)rec + 16), fill = 0;
		for (int j = 0; later && j < n; j++) {	// one orbit, every profile of it (the ISS's voice and its repeater)
			uint8_t *o = port_sect + 16 + SATSET_REC * j;
			if (satset_norad((const char *)o + 16) == nr) { memcpy(o + 16, r->line1, 69); memcpy(o + 86, r->line2, 69); }
		}
		if (r->has_prof && !(rec[156] | rec[157] | rec[158] | rec[159] | rec[160] | rec[161] | rec[162] | rec[163])) {	// a satellite loaded without frequencies takes the sender's
			for (int b = 0; b < 4; b++) { rec[156 + b] = (uint8_t)(r->prof.down_hz >> (8 * b)); rec[160 + b] = (uint8_t)(r->prof.up_hz >> (8 * b)); }
			rec[164] = (uint8_t)r->prof.up_tone; rec[165] = (uint8_t)(r->prof.up_tone >> 8); fill = 1;
		}
		if (later || fill) { rxs.updated++; rx_dirty = 1; } else rxs.kept++;
		return;
	}
	if (n >= SATSET_MAX) { rxs.full++; return; }
	uint32_t dn = 0, up = 0; uint16_t tone = 0; const char *note = "";
	if (r->has_prof) { dn = r->prof.down_hz; up = r->prof.up_hz; tone = r->prof.up_tone; }
	else for (int pass = 0; pass < 2 && !dn && !up; pass++)	// the built-in one with this name, else with this number
		for (int i = 0; i < NBUILT; i++) {
			if (satset_norad(builtin[i].l1) != nr || (pass == 0 && strcmp(builtin[i].name, name))) continue;
			dn = builtin[i].down; up = builtin[i].up; tone = builtin[i].tone; note = builtin[i].note; break;
		}
	uint8_t rec[SATSET_REC];
	satset_rec(rec, name, r->line1, r->line2, dn, up, tone, note);
	if (satset_put(port_sect, rec)) { rxs.added++; rx_dirty = 1; } else rxs.full++;
}
static int rx_frame(const uint8_t *f, int n)
{
	if (!rx_on || n < 1 || f[0] != SS_MAGIC) return 0;
	if (satsound_rx_frame(&rx, f, n, &rrec) == SSRX_NEW) rx_apply(&rrec);
	return 1;
}
void sats_rx_begin(void)
{
	store_load(port_sect);
	satsound_rx_init(&rx); memset(&rxs, 0, sizeof rxs); rx_dirty = 0; rx_on = 1; aprs_raw = rx_frame;
}
void sats_rx_get(sats_rxs_t *s) { *s = rxs; s->heard = rx.heard; s->count = rx.count; s->bad = (uint8_t)(rx.bad > 255 ? 255 : rx.bad); s->dups = (uint8_t)(rx.dups > 255 ? 255 : rx.dups); }
int sats_rx_end(void)
{
	if (!rx_on) return 0;
	rx_on = 0; aprs_raw = 0;
	if (!rx_dirty) return 0;
	return store_save(port_sect) ? rxs.added + rxs.updated : -1;
}

double sats_age_days(int i, double jd_now) { return i >= 0 && i < nsats ? jd_now - sats[i].epoch_jd : 0; }

// Next passes, a little at a time (satpass.c): each satellite keeps SAT_NP of them, the one being looked at (sats_focus) first.
pass_t plist[MAXSATS][SAT_NP];
static psearch_t ps[MAXSATS];
static int focus = -1;
void sats_focus(int i) { focus = i; }
void sats_step(double jd_now, double lat, double lon, int budget)
{
	static int cur;
	while (budget-- > 0) {
		int i = focus >= 0 && focus < NSATS ? focus : -1;
		for (int k = 0; i < 0 && k < NSATS; k++) { int c = (cur + k) % NSATS; if (!psearch_idle(&ps[c])) { i = c; cur = c; break; } }
		if (i < 0) return;
		psearch_step(&ps[i], &sats[i], lat, lon, jd_now, plist[i]);
		if (psearch_idle(&ps[i]) && i == cur) cur = (cur + 1) % NSATS;	// done: the next satellite
		if (focus >= 0 && psearch_idle(&ps[focus])) focus = -1;
	}
}
void sats_reset(void) { memset(plist, 0, sizeof plist); for (int i = 0; i < MAXSATS; i++) psearch_reset(&ps[i]); }

uint32_t doppler(uint32_t hz, double rate_kms, int uplink)	// what to tune: down = f(1 - v/c), up = f(1 + v/c)
{
	double k = rate_kms / 299792.458;
	return (uint32_t)((double)hz * (uplink ? 1 + k : 1 - k) + 0.5);
}
