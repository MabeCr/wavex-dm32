// SPDX-License-Identifier: GPL-3.0-or-later
#include "satloc.h"
#include "gps.h"
#include "settings.h"

// the typed place lives in saved.x[130..138]: 0xA5, latitude (le32), longitude (le32), in 1e-5 degrees
#define F saved.x[130]
static int32_t rd(int o) { return (int32_t)((uint32_t)saved.x[o] | (uint32_t)saved.x[o + 1] << 8 | (uint32_t)saved.x[o + 2] << 16 | (uint32_t)saved.x[o + 3] << 24); }
static void wr(int o, int32_t v) { for (int i = 0; i < 4; i++) saved.x[o + i] = (uint8_t)((uint32_t)v >> (8 * i)); }

int satloc_typed(int32_t *la, int32_t *lo)
{
	if (F != 0xA5) return 0;
	if (la) *la = rd(131);
	if (lo) *lo = rd(135);
	return 1;
}
void satloc_set_typed(int32_t la, int32_t lo) { F = 0xA5; wr(131, la); wr(135, lo); settings_dirty(); }
void satloc_clear_typed(void) { if (F == 0xA5) { F = 0; wr(131, 0); wr(135, 0); settings_dirty(); } }

int satloc_get(double *lat, double *lon)
{
	int32_t la, lo;
	if (gps.fix) { *lat = gps.lat_e5 / 1e5; *lon = gps.lon_e5 / 1e5; return SATLOC_GPS; }
	if (satloc_typed(&la, &lo)) { *lat = la / 1e5; *lon = lo / 1e5; return SATLOC_TYPED; }
	if (saved.last_lat != 0x7FFFFFFF) { *lat = saved.last_lat / 1e5; *lon = saved.last_lon / 1e5; return SATLOC_LAST; }
	return SATLOC_NONE;
}

static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int satloc_from_grid(const char *g, int32_t *la, int32_t *lo)
{
	int n = 0; while (g[n]) n++;
	if (n != 4 && n != 6) return 0;
	int a = up(g[0]) - 'A', b = up(g[1]) - 'A', c = g[2] - '0', d = g[3] - '0';
	if (a < 0 || a > 17 || b < 0 || b > 17 || c < 0 || c > 9 || d < 0 || d > 9) return 0;
	// in 1e-5 degrees: a field is 20 x 10 degrees, a square 2 x 1, a subsquare 5' x 2.5'
	int32_t lon = a * 2000000 + c * 200000 - 18000000, lat = b * 1000000 + d * 100000 - 9000000;
	if (n == 6) {
		int e = up(g[4]) - 'A', f = up(g[5]) - 'A';
		if (e < 0 || e > 23 || f < 0 || f > 23) return 0;
		lon += e * 8333 + 4167; lat += f * 4167 + 2083;		// the middle of the subsquare
	} else { lon += 100000; lat += 50000; }			// the middle of the square
	*la = lat; *lo = lon;
	return 1;
}
void satloc_to_grid(int32_t la, int32_t lo, char out[7])
{
	int32_t x = lo + 18000000, y = la + 9000000;
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x > 35999999) x = 35999999;
	if (y > 17999999) y = 17999999;
	out[0] = (char)('A' + x / 2000000); out[1] = (char)('A' + y / 1000000);
	x %= 2000000; y %= 1000000;
	out[2] = (char)('0' + x / 200000); out[3] = (char)('0' + y / 100000);
	x %= 200000; y %= 100000;
	out[4] = (char)('a' + x * 24 / 200000); out[5] = (char)('a' + y * 24 / 100000); out[6] = 0;
}

// one number: digits, one point, an optional leading sign, then optionally N S E W; returns the end or 0
static const char *num5(const char *s, int32_t *v, int *dir)
{
	int neg = 0, any = 0, dot = 0, fr = 0; int32_t i = 0, f = 0, sc = 100000;
	while (*s == ' ') s++;
	if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
	for (;; s++) {
		if (*s >= '0' && *s <= '9') { any = 1; if (dot) { if (sc > 1) { sc /= 10; f += (*s - '0') * sc; } fr++; } else { i = i * 10 + (*s - '0'); if (i > 999) return 0; } }
		else if (*s == '.' && !dot) dot = 1;
		else break;
	}
	if (!any) return 0;
	*dir = 0;
	int c = up(*s);
	if (c == 'N' || c == 'E') { *dir = 1; s++; } else if (c == 'S' || c == 'W') { *dir = -1; s++; }
	int32_t r = i * 100000 + f;
	if (*dir < 0) neg = !neg;
	*v = neg ? -r : r;
	return s;
}
int satloc_from_latlon(const char *s, int32_t *la, int32_t *lo)
{
	int32_t a, b; int da, db;
	s = num5(s, &a, &da); if (!s) return 0;
	while (*s == ' ' || *s == ',') s++;
	s = num5(s, &b, &db); if (!s) return 0;
	while (*s == ' ') s++;
	if (*s) return 0;
	if (a < -9000000 || a > 9000000 || b < -18000000 || b > 18000000) return 0;
	*la = a; *lo = b;
	return 1;
}
