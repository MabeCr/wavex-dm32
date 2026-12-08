// SPDX-License-Identifier: GPL-3.0-or-later
#include "satclk.h"
#include "gps.h"
#include "sgp4.h"

static double base_jd;			// the time at acc_ms = 0
static uint32_t acc_ms;			// counted since base_jd (whole days at most: it is folded into base_jd)
static uint32_t since_gps_ms = 0xFFFFFFFFu;
static double gps_last;
static int known, off_s;

static double now_jd(void) { return base_jd + (double)acc_ms / 86400000.0; }

void satclk_tick(uint32_t ms)
{
	acc_ms += ms;
	if (since_gps_ms < 0xFFFFFFF0u) since_gps_ms += ms;
	if (acc_ms >= 3600000u) { base_jd += (double)acc_ms / 86400000.0; acc_ms = 0; }	// keep the sum small
	if (!gps.have_time) return;
	double g = jd_of(2000 + gps.year, gps.month, gps.day, gps.hour, gps.minute, gps.second);
	if (g == gps_last) return;		// the same second as before
	if (known) { double d = (now_jd() - g) * 86400.0; off_s = (int)(d < 0 ? d - 0.5 : d + 0.5); }
	gps_last = g; base_jd = g; acc_ms = 0; since_gps_ms = 0; known = 1;
}

int satclk_jd(double *jd)
{
	if (!known) return SATCLK_NONE;
	*jd = now_jd();
	return since_gps_ms < 5000u ? SATCLK_GPS : SATCLK_COUNTED;
}

void satclk_set(int y, int mo, int d, int h, int mi, int s)
{
	base_jd = jd_of(y, mo, d, h, mi, s); acc_ms = 0; known = 1;
	since_gps_ms = 0xFFFFFFFFu;
}

int satclk_off_s(void) { return off_s; }
