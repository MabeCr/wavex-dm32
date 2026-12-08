// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: satellite element sets by sound. A phone plays Bell 202 AFSK (1200 baud, as APRS) at the microphone; each
// satellite is one HDLC frame: magic 'T', version (1, or 2 with a profile), transfer id, index, count, name length, name,
// the two 69-column lines, and in version 2 a 16-byte profile. This file is the frame and the tally of a transfer; the
// radio's decoder, the store and the screen are elsewhere. The frame is RadioFoundry's (docs/spec/sound-transfer.md and
// core/sat/sat_sound.c there, MIT), so a sender made for it works here and the test vectors are shared.
#pragma once
#include <stdint.h>

#define SS_MAGIC 0x54
#define SS_NAME_MAX 24
#define SS_SETS_MAX 32			// satellites a transfer can hold (the radio keeps fewer: sats.h MAXSATS)
#define SS_HEAD 6
#define SS_PROF_LEN 16

typedef struct { uint32_t up_hz, down_hz; uint16_t up_tone, arm_tone, arm_ms, armed_s; } satsound_prof_t;	// tones in 0.1 Hz
typedef struct {
	uint8_t id, index, count, has_prof;	// has_prof: a version 2 frame with a profile that is not all zero
	char name[SS_NAME_MAX + 1], line1[70], line2[70];
	satsound_prof_t prof;
} satsound_rec_t;
enum { SS_OK, SS_ERR_SHORT, SS_ERR_MAGIC, SS_ERR_VERSION, SS_ERR_INDEX, SS_ERR_NAME, SS_ERR_LENGTH, SS_ERR_TLE, SS_ERR_PROFILE };

int satsound_parse(const uint8_t *frame, int n, satsound_rec_t *r);	// a received frame (no FCS): SS_OK, or why not; r means something only on SS_OK
// The frame for one satellite (version 2 when p is given and not all zero); its length, 0 when an argument is out of range or a line is not a valid element set
int satsound_build(uint8_t *out, int max, uint8_t id, uint8_t index, uint8_t count, const char *name, const char *line1, const char *line2, const satsound_prof_t *p);

// One transfer as the radio hears it: frames come in any order and more than once (the sender plays the list twice)
typedef struct { uint8_t active, id, count, heard; uint32_t seen; uint16_t bad, dups; } satsound_rx_t;
enum { SSRX_BAD, SSRX_NEW, SSRX_DUP };
void satsound_rx_init(satsound_rx_t *rx);
int satsound_rx_frame(satsound_rx_t *rx, const uint8_t *frame, int n, satsound_rec_t *r);	// BAD: refused; NEW: a satellite not heard in this transfer yet (r holds it); DUP: a copy
