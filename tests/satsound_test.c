// SPDX-License-Identifier: GPL-3.0-or-later
// Host test of src/satsound.c: the frame, against RadioFoundry's shared vectors, and the tally of a transfer.
#include <stdio.h>
#include <string.h>
#include "../src/satsound.h"
#include "../src/satset.h"
#include "satsound_vectors.h"

static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)

static int unhex(const char *h, uint8_t *o) { int n = 0; for (; h[0] && h[1]; h += 2) { unsigned v; sscanf(h, "%2x", &v); o[n++] = (uint8_t)v; } return n; }

static void vector_tests(void)
{
	for (unsigned i = 0; i < sizeof GOOD / sizeof *GOOD; i++) {
		const vec_t *v = &GOOD[i];
		uint8_t f[256], b[256]; int n = unhex(v->hex, f);
		satsound_rec_t r;
		CHECK(satsound_parse(f, n, &r) == SS_OK);
		CHECK(!strcmp(r.name, v->name) && !strcmp(r.line1, v->l1) && !strcmp(r.line2, v->l2));
		CHECK(r.id == v->id && r.index == v->index && r.count == v->count);
		CHECK(r.prof.up_hz == v->up && r.prof.down_hz == v->down && r.prof.up_tone == v->up_tone);
		CHECK(r.has_prof == (v->up || v->down || v->up_tone || v->arm_tone || v->arm_ms || v->armed_s));
		satsound_prof_t p = { v->up, v->down, (uint16_t)v->up_tone, (uint16_t)v->arm_tone, (uint16_t)v->arm_ms, (uint16_t)v->armed_s };
		int m = satsound_build(b, sizeof b, (uint8_t)v->id, (uint8_t)v->index, (uint8_t)v->count, v->name, v->l1, v->l2, &p);
		CHECK(m == n && !memcmp(b, f, (size_t)n));				// the sender's bytes, exactly
		CHECK(satsound_parse(f, n - 1, &r) == SS_ERR_LENGTH && satsound_parse(f, 3, &r) == SS_ERR_SHORT);
	}
	for (unsigned i = 0; i < sizeof REFUSED / sizeof *REFUSED; i++) {
		const vec_t *v = &REFUSED[i]; uint8_t b[256];
		satsound_prof_t p = { v->up, v->down, (uint16_t)v->up_tone, (uint16_t)v->arm_tone, (uint16_t)v->arm_ms, (uint16_t)v->armed_s };
		CHECK(satsound_build(b, sizeof b, (uint8_t)v->id, (uint8_t)v->index, (uint8_t)v->count, v->name, v->l1, v->l2, &p) == 0);
	}
}

static void refusal_tests(void)
{
	uint8_t f[256], g[256]; satsound_rec_t r;
	int n = unhex(GOOD[3].hex, f);						// a version 2 frame
	memcpy(g, f, (size_t)n); g[0] = 0x55; CHECK(satsound_parse(g, n, &r) == SS_ERR_MAGIC);
	memcpy(g, f, (size_t)n); g[1] = 3; CHECK(satsound_parse(g, n, &r) == SS_ERR_VERSION);
	memcpy(g, f, (size_t)n); g[4] = 33; CHECK(satsound_parse(g, n, &r) == SS_ERR_INDEX);
	memcpy(g, f, (size_t)n); g[4] = 0; CHECK(satsound_parse(g, n, &r) == SS_ERR_INDEX);
	memcpy(g, f, (size_t)n); g[3] = g[4]; CHECK(satsound_parse(g, n, &r) == SS_ERR_INDEX);
	memcpy(g, f, (size_t)n); g[5] = 25; CHECK(satsound_parse(g, n, &r) == SS_ERR_NAME);
	memcpy(g, f, (size_t)n); g[6] = 0x07; CHECK(satsound_parse(g, n, &r) == SS_ERR_NAME);	// a control character in the name
	memcpy(g, f, (size_t)n); g[5] = 3; CHECK(satsound_parse(g, n, &r) == SS_ERR_LENGTH);
	memcpy(g, f, (size_t)n); g[6 + g[5] + 20] ^= 1; CHECK(satsound_parse(g, n, &r) == SS_ERR_TLE);	// a digit of line 1 changed
	memcpy(g, f, (size_t)n); g[n - 16 + 3] = 0x00; g[n - 16 + 2] = 0x00; g[n - 16 + 1] = 0x00; g[n - 16] = 100; CHECK(satsound_parse(g, n, &r) == SS_ERR_PROFILE);	// 100 Hz
	memcpy(g, f, (size_t)n); g[n - 8] = 0xFF; g[n - 7] = 0xFF; CHECK(satsound_parse(g, n, &r) == SS_ERR_PROFILE);	// 65535 s awake
}

static void tally_tests(void)
{
	satsound_rx_t rx; satsound_rec_t r; uint8_t a[256], b[256], c[256];
	int na = unhex(GOOD[0].hex, a), nb = unhex(GOOD[1].hex, b), nc = unhex(GOOD[2].hex, c);	// ids 7, 7, 255: two of one transfer, then another
	satsound_rx_init(&rx);
	CHECK(satsound_rx_frame(&rx, a, na, &r) == SSRX_NEW && rx.heard == 1 && rx.count == 2 && rx.id == 7 && !strcmp(r.name, "ISS (ZARYA)"));
	CHECK(satsound_rx_frame(&rx, a, na, &r) == SSRX_DUP && rx.dups == 1 && rx.heard == 1);	// the second pass
	CHECK(satsound_rx_frame(&rx, b, nb, &r) == SSRX_NEW && rx.heard == 2);
	a[10] ^= 0x20; CHECK(satsound_rx_frame(&rx, a, na, &r) == SSRX_BAD && rx.bad == 1 && rx.heard == 2);	// a damaged name: a frame refused, the tally stays
	CHECK(satsound_rx_frame(&rx, c, nc, &r) == SSRX_NEW && rx.id == 255 && rx.count == 32 && rx.heard == 1 && rx.dups == 0 && rx.bad == 1);	// a new transfer starts again, keeping the count of bad frames
}

int main(void)
{
	vector_tests(); refusal_tests(); tally_tests();
	printf(bad ? "satsound_test: %d FAILED\n" : "satsound_test: all passed\n", bad);
	return bad != 0;
}
