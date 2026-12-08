// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: APRS on 1200 baud AFSK (Bell 202). Receive: the demodulator on the HR_C7000's receive audio, AX.25
// frames, positions. Transmit: position beacons from the GPS.
#pragma once
#include <stdint.h>

#define NSTATIONS 16
typedef struct {
	char call[10];
	char text[28];		// the comment or status, cut
	int32_t lat_e5, lon_e5;	// 0x7FFFFFFF = no position
	uint8_t hour, minute;
	uint16_t count;
} station_t;
extern station_t stations[NSTATIONS];
extern int nstations;
extern uint32_t aprs_frames, aprs_bad;	// frames decoded, frames with a bad checksum

void aprs_samples(const int16_t *s, int n);	// feed 8 kHz receive audio
// Where APRS is: the frequency of a region (or of the ISS's packet digipeater) and how far digipeaters pass a packet on
#define APRS_REGIONS 8
#define APRS_PATHS 6
enum { APRS_PATH_NONE, APRS_PATH_W1, APRS_PATH_W1W2, APRS_PATH_W2, APRS_PATH_W22, APRS_PATH_ARISS };
uint32_t aprs_region_hz(int region);	// N America 144.390, Europe 144.800, Australia 145.175, New Zealand 144.575, Japan 144.660, China 144.640, ISS VHF 145.825, ISS UHF 437.550
const char *aprs_path_text(int path);	// "", "WIDE1-1", "WIDE1-1,WIDE2-1", "WIDE2-1", "WIDE2-2", "ARISS"
void aprs_set(int region, int path);	// what the next beacons use
uint32_t aprs_hz(void);			// the APRS frequency now
int aprs_frame(uint8_t *f, int max, const char *call, int ssid, int32_t lat_e5, int32_t lon_e5, const char *comment);	// the beacon's AX.25 frame (no FCS): its length
int aprs_beacon(const char *call, int ssid, int32_t lat_e5, int32_t lon_e5, const char *comment);	// 1 sent (blocks ~1 s)
const uint8_t *aprs_sent(int *n);	// the last frame sent (no FCS), for the tests
int aprs_send_raw(const uint8_t *frame, int len);	// an AX.25 frame without FCS (KISS); the caller keys
extern int (*aprs_raw)(const uint8_t *frame, int n);	// a frame (no FCS) that passed its check goes here first; 1: taken, it is no APRS (the satellite sound transfer)
int aprs_new(void);				// stations changed since the last call
