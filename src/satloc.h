// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: where the satellite screens think you are. The GPS fix when there is one; else a place typed in (a grid
// square, or latitude and longitude); else the last GPS fix the radio kept.
#pragma once
#include <stdint.h>

#define SATLOC_NONE 0
#define SATLOC_GPS 1
#define SATLOC_TYPED 2
#define SATLOC_LAST 3

int satloc_get(double *lat, double *lon);	// degrees, east positive; the source (SATLOC_*), 0 for none
int satloc_typed(int32_t *lat_e5, int32_t *lon_e5);	// 1 if a place is typed in
void satloc_set_typed(int32_t lat_e5, int32_t lon_e5);
void satloc_clear_typed(void);
// A Maidenhead locator of 4 or 6 characters ("FN20", "FN20xr"), any case: the middle of its square, in 1e-5 degrees. 0 if malformed
int satloc_from_grid(const char *g, int32_t *lat_e5, int32_t *lon_e5);
void satloc_to_grid(int32_t lat_e5, int32_t lon_e5, char out[7]);	// six characters and a 0
// "40.7128 -74.0060" or "40.7128,-74.0060" (also N/S/E/W after a number): 1e-5 degrees. 0 if malformed or out of range
int satloc_from_latlon(const char *s, int32_t *lat_e5, int32_t *lon_e5);
