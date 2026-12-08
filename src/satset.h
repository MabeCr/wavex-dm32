// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: the radio's own element sets. Checking a two-line element set (the shape, the check digits that catch a
// mistyped or garbled digit, the catalog number on both lines) and keeping a list of satellites in the sector the
// website's list uses (flash.h, FLASH_TLE): "WXTL", count, 176-byte records. Pure: the caller reads and writes the
// 4 KB sector. (RadioFoundry's sat_tle.c and sat_store.c, MIT, were the reference.)
#pragma once
#include <stdint.h>

#define SATSET_REC 176
#define SATSET_MAX 10		// satellites the radio keeps (sats.h MAXSATS)
enum { SATSET_OK, SATSET_ERR_LENGTH, SATSET_ERR_LINE, SATSET_ERR_CHECKSUM, SATSET_ERR_MISMATCH };

int satset_check(const char *l1, const char *l2);	// 0, or why not: a 69-column line each, numbered 1 and 2, check digits right, the same catalog number
uint32_t satset_norad(const char *l1);			// the catalog number of a line 1 or 2 (columns 3-7; a leading letter in the Alpha-5 form counts 10-33), 0 if none

double satset_epoch(const char *l1);			// the element set's epoch from line 1 (columns 19-32) as year * 1000 + day of year: bigger is later

// A 4 KB sector as the website writes it: "WXTL", count (u16) at 4, record size at 8, records from byte 16. A record:
// name 0-15, line 1 16-85, line 2 86-155, down 156, up 160 (Hz, u32), tone 164 (u16, 0.1 Hz), note 166-175
void satset_blank(uint8_t *sec);			// an empty list
int satset_count(const uint8_t *sec);			// satellites held, -1 when this is not a list
int satset_find(const uint8_t *sec, uint32_t norad, const char *name);	// the index of the satellite with this catalog number and name (one orbit can carry several profiles: the ISS's voice and its repeater), -1 for none
void satset_rec(uint8_t *rec, const char *name, const char *l1, const char *l2, uint32_t down, uint32_t up, uint16_t tone, const char *note);
int satset_put(uint8_t *sec, const uint8_t *rec);	// replaces the one with the same catalog number and name, else adds it; 0 when full
int satset_del(uint8_t *sec, int i);			// the others close up; 0 when there is no i
