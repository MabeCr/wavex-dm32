// Host test of the satellite clock, the place and the pass search:
// gcc -o build/sat_test tests/sat_test.c src/satclk.c src/satloc.c src/satpass.c src/sgp4.c src/fmath.c
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../src/gps.h"
#include "../src/settings.h"
#include "../src/satclk.h"
#include "../src/satloc.h"
#include "../src/satpass.h"
#include "../src/satfollow.h"
#include "../src/satsig.h"
#include "../src/satarm.h"
#include "../src/satalert.h"
uint32_t doppler(uint32_t hz, double rate_kms, int uplink);
gps_t gps; saved_t saved;
void settings_dirty(void) {}
static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)
static int near(double a, double b, double e) { return fabs(a - b) <= e; }

static void clock_tests(void)
{
	double j;
	CHECK(satclk_jd(&j) == SATCLK_NONE);
	satclk_set(2026, 12, 6, 16, 30, 0);
	CHECK(satclk_jd(&j) == SATCLK_COUNTED);
	double j0 = j;
	for (int i = 0; i < 6000; i++) satclk_tick(10);			// a minute
	satclk_jd(&j); CHECK(near((j - j0) * 86400, 60, 0.001));
	gps.have_time = 1; gps.year = 26; gps.month = 12; gps.day = 6; gps.hour = 16; gps.minute = 33; gps.second = 0;
	satclk_tick(10);						// the GPS says 16:33:00, the counted clock had 16:31:00: off by 120 s
	CHECK(satclk_jd(&j) == SATCLK_GPS);
	CHECK(near(j, jd_of(2026, 12, 6, 16, 33, 0), 1e-9));
	CHECK(satclk_off_s() == -120);
	for (int i = 0; i < 100; i++) satclk_tick(10);			// a second on with no new GPS second: counted on from it
	satclk_jd(&j); CHECK(near((j - jd_of(2026, 12, 6, 16, 33, 0)) * 86400, 1.0, 0.001));
	gps.second = 1; satclk_tick(10);
	CHECK(satclk_off_s() == 0);					// 1.0 s counted against 1 s read: in step
	for (int i = 0; i < 700; i++) satclk_tick(10);			// the GPS goes quiet for 7 s: counted, and still ticking
	CHECK(satclk_jd(&j) == SATCLK_COUNTED);
	CHECK(near((j - jd_of(2026, 12, 6, 16, 33, 1)) * 86400, 7.01, 0.05));
	gps.second = 9; satclk_tick(10);				// and back
	CHECK(satclk_jd(&j) == SATCLK_GPS);
	// a time typed in while the GPS is there is put right by the next GPS second
	satclk_set(2020, 1, 1, 0, 0, 0); gps.second = 10; satclk_tick(10);
	satclk_jd(&j); CHECK(near(j, jd_of(2026, 12, 6, 16, 33, 10), 1e-6));
}

static void loc_tests(void)
{
	int32_t la, lo; double a, b; char g[7];
	memset(&saved, 0, sizeof saved); memset(&gps, 0, sizeof gps); saved.last_lat = 0x7FFFFFFF;
	CHECK(satloc_get(&a, &b) == SATLOC_NONE);
	saved.last_lat = 4071280; saved.last_lon = -7400600;
	CHECK(satloc_get(&a, &b) == SATLOC_LAST && near(a, 40.7128, 1e-6));
	CHECK(satloc_from_grid("FN20", &la, &lo) && la == 4050000 && lo == -7500000);	// the middle of FN20
	CHECK(satloc_from_grid("fn20xr", &la, &lo) && near(la / 1e5, 40.73, 0.01) && near(lo / 1e5, -74.04, 0.01));
	CHECK(!satloc_from_grid("FN2", &la, &lo) && !satloc_from_grid("ZZ20", &la, &lo) && !satloc_from_grid("FN2O", &la, &lo) && !satloc_from_grid("FN20ya", &la, &lo) && !satloc_from_grid("", &la, &lo));
	satloc_set_typed(la = 4050000, lo = -7500000);
	CHECK(satloc_get(&a, &b) == SATLOC_TYPED && near(a, 40.5, 1e-6) && near(b, -75.0, 1e-6));	// typed beats the last fix
	gps.fix = 1; gps.lat_e5 = 5100000; gps.lon_e5 = 10000;
	CHECK(satloc_get(&a, &b) == SATLOC_GPS && near(a, 51.0, 1e-6));	// a fix beats typed
	gps.fix = 0; satloc_clear_typed();
	CHECK(satloc_get(&a, &b) == SATLOC_LAST);
	satloc_to_grid(4050000, -7500000, g); CHECK(!strncmp(g, "FN20", 4));
	satloc_to_grid(5150000, -12000, g); CHECK(!strncmp(g, "IO91", 4));	// London
	satloc_to_grid(-3386000, 15121000, g); CHECK(!strncmp(g, "QF56", 4));	// Sydney
	CHECK(satloc_from_latlon("40.7128 -74.0060", &la, &lo) && la == 4071280 && lo == -7400600);
	CHECK(satloc_from_latlon("40.7128,-74.0060", &la, &lo) && la == 4071280 && lo == -7400600);
	CHECK(satloc_from_latlon("40.7128N 74.0060W", &la, &lo) && la == 4071280 && lo == -7400600);
	CHECK(satloc_from_latlon("33.9S 151.2E", &la, &lo) && la == -3390000 && lo == 15120000);
	CHECK(!satloc_from_latlon("91 0", &la, &lo) && !satloc_from_latlon("40 200", &la, &lo) && !satloc_from_latlon("abc", &la, &lo) && !satloc_from_latlon("40", &la, &lo));
}

// the ISS, elements of 5 December 2026
static const char *L1 = "1 25544U 98067A   26339.00491399  .00008056  00000-0  15037-3 0  9996";
static const char *L2 = "2 25544  51.6302 174.7198 0007324  96.2338 263.9486 15.49722988598233";
static double el_of(const sat_t *s, double lat, double lon, double jd, double *az)
{
	look_t L; look(s, jd, lat, lon, 0.05, &L); if (az) *az = L.az; return L.el;
}
static void pass_tests(void)
{
	sat_t s; CHECK(sgp4_init(&s, L1, L2));
	double lat = 40.7128, lon = -74.006, now = jd_of(2026, 12, 6, 16, 30, 0);
	psearch_t ps; pass_t list[SAT_NP]; psearch_reset(&ps); memset(list, 0, sizeof list);
	int steps = 0;
	while (ps.n < SAT_NP && steps < 20000) { psearch_step(&ps, &s, lat, lon, now, list); steps++; }
	CHECK(ps.n == SAT_NP);
	printf("  %d passes after %d orbit calculations\n", ps.n, steps);
	// brute force: every pass over the same window, from 10-second looks
	double ar[40], as[40], mx[40]; int np = 0, up = 0;
	for (double t = now; t < now + 1.5 && np < 40; t += 10.0 / 86400) {
		double e = el_of(&s, lat, lon, t, 0);
		if (e > 0 && !up) { up = 1; ar[np] = t; mx[np] = 0; }
		if (up && e > mx[np]) mx[np] = e;
		if (e <= 0 && up) { up = 0; as[np] = t; np++; }
	}
	int first = 0; if (list[0].rise_jd < now) first = 0;
	for (int i = 0; i < SAT_NP && i < np; i++) {
		pass_t *p = &list[i];
		double dur = (p->set_jd - p->rise_jd) * 1440;
		CHECK(p->rise_jd < p->max_jd && p->max_jd < p->set_jd);
		CHECK(dur > 1 && dur < 20);
		CHECK(p->max_el > 0 && p->max_el <= 90);
		if (i > 0) CHECK(p->rise_jd > list[i - 1].set_jd);
		if (p->rise_jd > now) CHECK(near((p->rise_jd - ar[i]) * 86400, 0, 10.5));	// within the brute force's 10 s
		CHECK(near((p->set_jd - as[i]) * 86400, 0, 10.5));
		CHECK(near(p->max_el, mx[i], 0.6));
		CHECK(fabs(el_of(&s, lat, lon, p->rise_jd, 0)) < 0.05);			// the rise is on the horizon (the bisection ends under a second)
		CHECK(fabs(el_of(&s, lat, lon, p->set_jd, 0)) < 0.05);
		if (!near(el_of(&s, lat, lon, p->max_jd, 0), p->max_el, 0.3)) printf("  pass %d: el at max_jd %.2f, max_el %.2f\n", i, el_of(&s, lat, lon, p->max_jd, 0), p->max_el);
		CHECK(near(el_of(&s, lat, lon, p->max_jd, 0), p->max_el, 0.3));
		double az; el_of(&s, lat, lon, p->rise_jd, &az); CHECK(near(az, p->rise_az, 0.5));
		printf("  pass %d: %.1f min, peak %.1f deg, rise az %.0f, set az %.0f; brute force peak %.1f\n", i, dur, p->max_el, p->rise_az, p->set_az, mx[i]);
	}
	(void)first;
	// a pass in progress: asked just as one is on, its rise lies behind us
	double mid = list[1].rise_jd + (list[1].set_jd - list[1].rise_jd) * 0.5;
	psearch_reset(&ps); memset(list, 0, sizeof list); steps = 0;
	while (ps.n < 2 && steps < 20000) { psearch_step(&ps, &s, lat, lon, mid, list); steps++; }
	CHECK(list[0].rise_jd < mid && list[0].set_jd > mid);
	CHECK(fabs(el_of(&s, lat, lon, list[0].rise_jd, 0)) < 0.05);
	CHECK(list[0].state == 2);
	// when a pass has set, it is dropped and the list is filled up again
	double later = list[0].set_jd + 2.0 / 1440;
	double was1 = list[1].rise_jd;
	psearch_step(&ps, &s, lat, lon, later, list);
	CHECK(list[0].rise_jd == was1);
	steps = 0; while (ps.n < SAT_NP && steps < 20000) { psearch_step(&ps, &s, lat, lon, later, list); steps++; }
	CHECK(ps.n == SAT_NP);
	// the sky path
	float az[24], el[24]; pass_path(&s, lat, lon, &list[1], 24, az, el);
	CHECK(el[0] < 0.2 && el[23] < 0.2);
	float top = 0; for (int i = 0; i < 24; i++) if (el[i] > top) top = el[i];
	CHECK(near(top, list[1].max_el, 8.0) && top > 0);
	// a place the satellite never reaches in a day: nothing found, state 3 (the poles: the ISS goes to 51.6 degrees)
	psearch_reset(&ps); memset(list, 0, sizeof list); steps = 0;
	while (ps.ph != 6 && steps < 20000) { psearch_step(&ps, &s, 89.0, 0.0, now, list); steps++; }
	CHECK(ps.n == 0 && list[0].state == 3);
	printf("  no pass at the pole after %d calculations\n", steps);
}

uint32_t doppler(uint32_t hz, double rate_kms, int uplink) { double k = rate_kms / 299792.458; return (uint32_t)((double)hz * (uplink ? 1 + k : 1 - k) + 0.5); }
static void follow_tests(void)
{
	satf_t f = { 0, 0 };
	CHECK(!satf_step(&f, 10000, 437800000, 437810000, 0));		// not following: never
	f.on = 1;
	CHECK(!satf_step(&f, 10000, 437800000, 437800400, 0));		// 400 Hz behind: within the threshold
	CHECK(satf_step(&f, 10000, 437800000, 437800500, 0));		// 500 Hz: retune
	CHECK(!satf_step(&f, 11000, 437800500, 437801500, 0));		// 1 s later: too soon
	CHECK(satf_step(&f, 13000, 437800500, 437801500, 0));		// 3 s on: yes
	CHECK(!satf_step(&f, 20000, 437800000, 437810000, 1));		// transmitting: never
	satf_retuned(&f, 30000);
	CHECK(!satf_step(&f, 31000, 437800000, 437810000, 0));		// a retune made another way counts
	// a whole pass of the ISS at 437.8 MHz: the third pass, 250 ms steps
	sat_t s; sgp4_init(&s, L1, L2);
	double lat = 40.7128, lon = -74.006, now = jd_of(2026, 12, 6, 16, 30, 15);
	psearch_t ps; pass_t list[SAT_NP]; psearch_reset(&ps); memset(list, 0, sizeof list);
	for (int i = 0; i < 20000 && ps.n < 3; i++) psearch_step(&ps, &s, lat, lon, now, list);
	pass_t *p = &list[2];
	f.on = 1; f.last_ms = 0;
	uint32_t tuned = 0, ms = 0; int retunes = 0; uint32_t last = 0, min_gap = 0xFFFFFFFFu; double worst = 0;
	for (double t = p->rise_jd; t < p->set_jd; t += 0.25 / 86400, ms += 250) {
		look_t L; look(&s, t, lat, lon, 0.05, &L);
		uint32_t want = doppler(437800000, L.rate_kms, 0);
		if (!tuned) { tuned = want; satf_retuned(&f, ms); last = ms; }
		if (satf_step(&f, ms, tuned, want, 0)) { tuned = want; retunes++; if (ms - last < min_gap) min_gap = ms - last; last = ms; }
		double err = fabs((double)tuned - (double)want); if (err > worst) worst = err;
	}
	printf("  a %.0f s pass at 437.8 MHz: %d retunes, the receiver at most %.0f Hz off, retunes at least %u ms apart\n", (p->set_jd - p->rise_jd) * 86400, retunes, worst, min_gap);
	CHECK(retunes > 5 && retunes < 45);
	CHECK(worst < 1000);
	CHECK(min_gap >= SATF_MIN_MS);
}

static void sig_tests(void)
{
	static satsig_t s; satsig_stats_t st; int16_t lo, hi;
	double aos = jd_of(2026, 12, 6, 16, 39, 0), los = aos + 9.0 / 1440;
	satsig_reset(&s, aos, los);
	CHECK(s.n == (9 * 60 + 60) / 2 + 1);					// the pass and 30 s each side, a bin every 2 s
	CHECK(satsig_is(&s, aos, los) && !satsig_is(&s, aos, los + 1.0 / 1440));
	satsig_stats(&s, &st); CHECK(!st.any);
	satsig_range(&st, &lo, &hi); CHECK(lo == -130 && hi == -80);		// nothing read: the default span
	CHECK(satsig_add(&s, aos, -100));
	CHECK(!satsig_add(&s, aos - 31.0 / 86400, -90) && !satsig_add(&s, los + 40.0 / 86400, -90));	// outside the window
	CHECK(satsig_add(&s, aos + 61.0 / 86400, -88) && satsig_add(&s, aos + 61.6 / 86400, -95));	// one bin: the higher is kept
	CHECK(satsig_dbm(&s, 45) == -88 && satsig_has(&s, 45) && !satsig_has(&s, 44));
	CHECK(satsig_add(&s, aos + 121.0 / 86400, -300) && satsig_dbm(&s, 75) == -140);	// clamped
	satsig_stats(&s, &st);
	CHECK(st.any && st.samples == 3 && st.hi == -88 && st.lo == -140);
	CHECK(fabs(st.hi_jd - (aos + 60.0 / 86400)) < 1e-9);
	satsig_range(&st, &lo, &hi); CHECK(lo == -140 && hi == -80);		// the highest (-88) rounded up to -85, then 5 dB more; the floor -140
	satsig_stats(&s, &st); st.lo = -92; st.hi = -90; satsig_range(&st, &lo, &hi);
	CHECK(hi - lo >= 20 && lo <= -95 && hi >= -85);				// a narrow spread is widened to 20 dB
	st.lo = st.hi = -35; satsig_range(&st, &lo, &hi); CHECK(hi == -30 && hi - lo == 20);	// the ceiling
	// a long pass cannot overrun the bins
	satsig_reset(&s, aos, aos + 1.0); CHECK(s.n == SATSIG_MAX);
	CHECK(!satsig_add(&s, aos + 0.9, -90));
}

static void arm_tests(void)
{
	const satarm_profile_t *so50 = satarm_find("SO-50");
	CHECK(so50 && so50->arm_tone == 744 && so50->arm_ms == 2000 && so50->armed_s == 600);
	CHECK(!satarm_find("ISS") && !satarm_find("AO-91") && !satarm_find(""));
	satarm_t a; satarm_out_t o;
	satarm_reset(&a, satarm_find("ISS"), 670);				// the ISS needs no arming: contacts use the tone at once
	CHECK(!satarm_start(&a, 1000));
	o = satarm_poll(&a, 1000); CHECK(!o.key && o.tone == 670 && o.armed_left_s == 0 && a.state == SATARM_IDLE);
	satarm_reset(&a, so50, 670);						// SO-50: 2 s of carrier with 74.4 Hz, then ten minutes with 67.0
	o = satarm_poll(&a, 500); CHECK(!o.key && o.tone == 670 && a.state == SATARM_IDLE);
	CHECK(satarm_start(&a, 1000));
	CHECK(!satarm_start(&a, 1500));						// already on the air
	o = satarm_poll(&a, 1000); CHECK(o.key && o.tone == 744);
	o = satarm_poll(&a, 2999); CHECK(o.key && o.tone == 744 && a.state == SATARM_SENDING);
	o = satarm_poll(&a, 3000); CHECK(!o.key && o.tone == 670 && a.state == SATARM_ARMED && o.armed_left_s == 600);
	o = satarm_poll(&a, 3000 + 599000); CHECK(o.armed_left_s == 1 && a.state == SATARM_ARMED);
	o = satarm_poll(&a, 3000 + 600000); CHECK(o.armed_left_s == 0 && a.state == SATARM_IDLE && a.expired && o.tone == 670);
	CHECK(satarm_start(&a, 700000) && !a.expired);				// arming again clears the expiry
	satarm_reset(&a, so50, 670);						// the carrier cut short: not armed
	CHECK(satarm_start(&a, 1000)); satarm_abort(&a);
	o = satarm_poll(&a, 1500); CHECK(!o.key && a.state == SATARM_IDLE && !a.expired);
	CHECK(satarm_start(&a, 2000)); satarm_poll(&a, 4000); satarm_abort(&a);	// aborting while armed changes nothing
	CHECK(a.state == SATARM_ARMED);
	CHECK(satarm_start(&a, 10000) && a.state == SATARM_SENDING);		// re-arming while armed starts a new carrier
	satarm_reset(&a, so50, 670);						// across the millisecond clock's wrap
	CHECK(satarm_start(&a, 0xFFFFFC00u));
	o = satarm_poll(&a, 0xFFFFFF00u); CHECK(o.key);
	o = satarm_poll(&a, 0x00000800u); CHECK(!o.key && a.state == SATARM_ARMED && o.armed_left_s == 599);
}

static void alert_tests(void)
{
	satalert_t a; satalert_init(&a);
	const uint32_t SO = 27607, ISS = 25544, AOS = 1000000;
	CHECK(satalert_norad("1 27607U 02058C   26001.5  .0000") == 27607);	// the number out of an element line
	CHECK(satalert_norad("1  7530U 74089B   26001.5") == 7530);
	CHECK(satalert_norad("2 27607") == 0 && satalert_norad("1 2x607U") == 0 && satalert_norad(0) == 0);
	CHECK(!satalert_due(&a, AOS - 100, 300, SO, AOS));			// nothing marked: no alert
	CHECK(satalert_toggle(&a, SO, AOS) && satalert_marked(&a, SO, AOS));	// a marked pass
	CHECK(satalert_marked(&a, SO, AOS + 599) && !satalert_marked(&a, SO, AOS + 601) && !satalert_marked(&a, ISS, AOS));	// the same pass, moved by a new element set
	CHECK(!satalert_due(&a, AOS - 301, 300, SO, AOS));			// too early: the lead is 300 s
	CHECK(!satalert_due(&a, AOS - 100, 0, SO, AOS));			// alerts off
	CHECK(!satalert_due(&a, AOS + 1, 300, SO, AOS));			// already risen
	CHECK(satalert_due(&a, AOS - 300, 300, SO, AOS));			// due, once
	CHECK(!satalert_due(&a, AOS - 200, 300, SO, AOS));
	CHECK(!satalert_marked(&a, SO, AOS));					// and the single mark is gone
	CHECK(satalert_toggle(&a, SO, AOS) && !satalert_toggle(&a, SO, AOS) && !satalert_marked(&a, SO, AOS));	// a mark toggles off
	CHECK(satalert_toggle_always(&a, SO) && satalert_is_always(&a, SO) && !satalert_is_always(&a, ISS));
	CHECK(!satalert_due(&a, AOS - 200, 300, ISS, AOS + 5));		// another satellite: not marked
	CHECK(!satalert_due(&a, AOS - 200, 300, SO, AOS + 5));			// the pass already alerted on, moved a few seconds: not again
	CHECK(satalert_due(&a, AOS + 5000 - 200, 300, SO, AOS + 5000));	// but the next pass is, for an every-pass satellite
	CHECK(!satalert_toggle_always(&a, SO) && !satalert_is_always(&a, SO));	// off again
	for (uint32_t i = 0; i < SATALERT_ALWAYS; i++) CHECK(satalert_toggle_always(&a, 100 + i));	// the list fills ...
	CHECK(!satalert_toggle_always(&a, 999) && !satalert_is_always(&a, 999));	// ... and refuses an eleventh
	satalert_init(&a);								// all marks taken: the earliest goes
	for (uint32_t i = 0; i < SATALERT_MARKS; i++) CHECK(satalert_toggle(&a, 100 + i, 100000 + 10000 * (3 - i)));
	CHECK(satalert_toggle(&a, 500, 200000));
	CHECK(!satalert_marked(&a, 103, 100000) && satalert_marked(&a, 102, 110000) && satalert_marked(&a, 500, 200000));
	satalert_init(&a);								// the done list forgets the oldest after four
	satalert_toggle_always(&a, SO);
	for (uint32_t i = 0; i < SATALERT_DONE; i++) CHECK(satalert_due(&a, 100000 * i + 10, 100, SO, 100000 * i + 50));
	CHECK(satalert_due(&a, 10, 100, SO, 50) == 0);				// still remembered
	CHECK(satalert_due(&a, 400000 + 10, 100, SO, 400000 + 50));		// a fifth pass pushes the first out
	CHECK(satalert_due(&a, 10, 100, SO, 50));
	satalert_init(&a); satalert_toggle_always(&a, SO); satalert_toggle_always(&a, ISS);	// the settings' bytes
	uint8_t b[SATALERT_ALWAYS * 4]; satalert_save(&a, b);
	satalert_t c; satalert_init(&c); satalert_load(&c, b);
	CHECK(satalert_is_always(&c, SO) && satalert_is_always(&c, ISS) && !satalert_is_always(&c, 1));
	memset(b, 0xFF, sizeof b); satalert_load(&c, b);				// erased flash: nothing is marked
	CHECK(!satalert_is_always(&c, SO) && !satalert_is_always(&c, 0xFFFFFFFFu));
}

int main(void)
{
	clock_tests(); loc_tests(); pass_tests(); follow_tests(); sig_tests(); arm_tests(); alert_tests();
	printf(bad ? "sat_test: %d FAILED\n" : "sat_test: all passed\n", bad);
	return bad != 0;
}
