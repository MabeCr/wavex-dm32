// SPDX-License-Identifier: GPL-3.0-or-later
// Host test of src/satset.c: checking an element set, and the satellite list in its sector.
#include <stdio.h>
#include <string.h>
#include "../src/satset.h"

static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)

static const char *ISS1 = "1 25544U 98067A   26339.00491399  .00008056  00000-0  15037-3 0  9996";
static const char *ISS2 = "2 25544  51.6302 174.7198 0007324  96.2338 263.9486 15.49722988598233";
static const char *SO1 = "1 27607U 02058C   26338.94303169  .00001003  00000-0  13563-3 0  9999";
static const char *SO2 = "2 27607  64.5525 320.5445 0066259 230.7916 128.7296 14.83382634289781";

static void check_tests(void)
{
	CHECK(satset_check(ISS1, ISS2) == SATSET_OK);
	CHECK(satset_check(SO1, SO2) == SATSET_OK);
	CHECK(satset_norad(ISS1) == 25544 && satset_norad(SO2) == 27607 && satset_norad("X 25544U") == 0);
	char t[80];
	strcpy(t, ISS1); t[20] = t[20] == '3' ? '4' : '3';				// a digit changed: the check digit says so
	CHECK(satset_check(t, ISS2) == SATSET_ERR_CHECKSUM);
	strcpy(t, ISS2); t[30] = t[30] == '5' ? '6' : '5';
	CHECK(satset_check(ISS1, t) == SATSET_ERR_CHECKSUM);
	strcpy(t, ISS1); t[68] = '7';
	CHECK(satset_check(t, ISS2) == SATSET_ERR_CHECKSUM);
	CHECK(satset_check(ISS2, ISS1) == SATSET_ERR_LINE);				// the lines the wrong way round
	CHECK(satset_check(ISS1, SO2) == SATSET_ERR_MISMATCH);				// two different satellites
	strcpy(t, ISS1); t[68] = 0;
	CHECK(satset_check(t, ISS2) == SATSET_ERR_LENGTH);				// a line cut short
	strcpy(t, ISS1); t[40] = '\n';
	CHECK(satset_check(t, ISS2) == SATSET_ERR_LENGTH);
	CHECK(satset_check("", ISS2) == SATSET_ERR_LENGTH);
	// a minus sign counts 1 in the check digit
	char m[80]; strcpy(m, ISS1);							// "00000-0": the minus is in the sum already; drop it and the sum changes
	*strchr(m, '-') = ' '; CHECK(satset_check(m, ISS2) == SATSET_ERR_CHECKSUM);
	CHECK(satset_norad("1  7530U 74089B   26001.5") == 7530);			// a catalog number with a space in front
	CHECK(satset_norad("1 A0001U") == 100001 && satset_norad("1 Z9999U") == 339999);	// Alpha-5
	CHECK(satset_norad("1 I0001U") == 0 && satset_norad("1 O0001U") == 0);		// no I and no O in it
	CHECK(satset_norad("1 2x544U") == 0 && satset_norad("3 25544") == 0 && satset_norad(0) == 0);
}

static uint8_t sec[4096];
static void rec(uint8_t *r, const char *name, const char *l1, const char *l2, uint32_t dn) { satset_rec(r, name, l1, l2, dn, 145850000, 670, "note"); }

static void list_tests(void)
{
	uint8_t r[SATSET_REC], q[SATSET_REC], k0[SATSET_REC];
	CHECK(satset_count(sec) == -1);							// not a list (zeros)
	memset(sec, 0xFF, sizeof sec); CHECK(satset_count(sec) == -1);			// erased flash
	satset_blank(sec); CHECK(satset_count(sec) == 0 && satset_find(sec, 25544, "ISS") < 0);
	rec(r, "ISS", ISS1, ISS2, 145800000); CHECK(satset_put(sec, r) && satset_count(sec) == 1);
	rec(q, "SO-50", SO1, SO2, 436795000); CHECK(satset_put(sec, q) && satset_count(sec) == 2);
	CHECK(satset_find(sec, 25544, "ISS") == 0 && satset_find(sec, 27607, "SO-50") == 1 && satset_find(sec, 1, "ISS") < 0 && satset_find(sec, 25544, "SO-50") < 0 && satset_find(sec, 27607, "SO-5") < 0);
	CHECK(!memcmp(sec + 16, r, SATSET_REC) && !memcmp(sec + 16 + SATSET_REC, q, SATSET_REC));
	rec(r, "ISS", ISS1, ISS2, 145825000);						// the same satellite: replaced in place
	CHECK(satset_put(sec, r) && satset_count(sec) == 2 && !memcmp(sec + 16, r, SATSET_REC) && !memcmp(sec + 16 + SATSET_REC, q, SATSET_REC));
	rec(k0, "ISS rptr", ISS1, ISS2, 437800000);					// the same orbit with another profile: a satellite of its own
	CHECK(satset_put(sec, k0) && satset_count(sec) == 3 && satset_find(sec, 25544, "ISS rptr") == 2 && satset_find(sec, 25544, "ISS") == 0);
	CHECK(satset_del(sec, 2) && satset_count(sec) == 2);
	CHECK(!memcmp(sec + 16, "ISS", 4) && sec[16 + 156] == (145825000 & 255) && sec[16 + 164] == (670 & 255) && !memcmp(sec + 16 + 166, "note", 5));
	CHECK(sec[4090] == 0xFF && sec[4095] == 0xFF);					// the rest stays erased
	CHECK(satset_del(sec, 0) && satset_count(sec) == 1 && !memcmp(sec + 16, q, SATSET_REC) && satset_find(sec, 27607, "SO-50") == 0);	// the others close up
	CHECK(sec[16 + SATSET_REC] == 0xFF && sec[16 + SATSET_REC + 175] == 0xFF);	// and the freed slot is erased again
	CHECK(!satset_del(sec, 1) && !satset_del(sec, -1) && satset_count(sec) == 1);
	CHECK(satset_del(sec, 0) && satset_count(sec) == 0 && !satset_del(sec, 0));
	// a full list takes no new satellite, but still replaces one it has
	char l1[71], l2[71]; uint8_t k[SATSET_REC];
	for (uint32_t n = 0; n < SATSET_MAX; n++) {
		strcpy(l1, ISS1); strcpy(l2, ISS2);
		memcpy(l1 + 2, "30000", 5); l1[2] = (char)('0' + n); memcpy(l2 + 2, l1 + 2, 5);	// 0000x..: ten catalog numbers
		rec(k, "SAT", l1, l2, 100000000 + n); CHECK(satset_put(sec, k));
	}
	CHECK(satset_count(sec) == SATSET_MAX);
	rec(k, "ONE MORE", ISS1, ISS2, 1); CHECK(!satset_put(sec, k) && satset_count(sec) == SATSET_MAX);
	strcpy(l1, ISS1); strcpy(l2, ISS2); memcpy(l1 + 2, "30000", 5); l1[2] = '3'; memcpy(l2 + 2, l1 + 2, 5);
	rec(k, "SAT", l1, l2, 7); CHECK(satset_put(sec, k) && satset_count(sec) == SATSET_MAX);
	// a sector another program wrote, or a count out of range
	satset_blank(sec); sec[4] = 200; CHECK(satset_count(sec) == -1);
	satset_blank(sec); sec[8] = 175; CHECK(satset_count(sec) == -1 && !satset_put(sec, r));
}

int main(void)
{
	check_tests(); list_tests();
	printf(bad ? "satset_test: %d FAILED\n" : "satset_test: all passed\n", bad);
	return bad != 0;
}
