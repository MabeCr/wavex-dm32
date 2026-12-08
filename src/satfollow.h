// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: when the receiver follows a satellite's Doppler shift. Given where the receiver is and where it should be, say
// whether to retune now. No hardware and no clock of its own, so the host test runs it against a whole pass. (RadioFoundry's
// sat_follow.c, MIT, was the reference: its numbers come from retune tests and a real SO-50 pass.)
//
// A 25 kHz FM receiver loses nothing within about 2 kHz, but a signal 1.5 kHz off is too far for comfort: retune when 500 Hz
// behind, and not more often than every 3 s (about 36 retunes a pass at 70 cm, each a click too short to hear on air).
#pragma once
#include <stdint.h>

#define SATF_THRESHOLD_HZ 500u
#define SATF_MIN_MS 3000u
#define SATF_WARN_HZ 1000u	// the receive line turns to a warning from here: a signal starts to suffer

typedef struct { uint8_t on; uint32_t last_ms; } satf_t;	// last_ms 0: no retune yet

// Retune to want_hz now? 1 when following, not busy (transmitting), the receiver is at least the threshold from want_hz and
// the last retune was long enough ago. A 1 counts as the retune. A retune made another way is noted with satf_retuned.
int satf_step(satf_t *f, uint32_t now_ms, uint32_t tuned_hz, uint32_t want_hz, int busy);
void satf_retuned(satf_t *f, uint32_t now_ms);
