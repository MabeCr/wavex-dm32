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

int main(void)
{
	clock_tests(); loc_tests(); pass_tests();
	printf(bad ? "sat_test: %d FAILED\n" : "sat_test: all passed\n", bad);
	return bad != 0;
}
