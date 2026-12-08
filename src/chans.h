// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: your own channels and zones (1.1), in the data flash at FLASH_CH, written by the website's channel
// editor or edited on the radio. Read as needed (only the zone list stays in memory), so thousands of channels fit.
//
// Layout (all little-endian):
//   sector 0: "WXC1", zones (u16), records in use (u16, informational), then 128 zone entries of 24 bytes:
//             name (16, zero padded), first member (u16, index into the member list), member count (u16), 4 spare:
//             byte 20 'L' marks a scan list (a zone whose members are links to channels kept in your other zones; the
//             records are shared, so an edit shows everywhere); bytes 21-23 are that list's options (vote scan, see radio.c: flags, threshold, margin). Anything
//             else in byte 20 is an ordinary zone, so an editor that zeroes the spare bytes turns lists into plain zones
//   sectors 1-2: the member list: u16 record numbers, zone by zone (4096 entries)
//   sector 3 on: 40-byte channel records; a free record starts FF FF FF FF at its receive frequency:
//             0 name (14, zero padded)   14 rx Hz (u32)   18 tx Hz (u32, 0 = receive only)
//             22 rx tone (u16)   24 tx tone (u16)   (0 none; CTCSS 0.1 Hz; DCS 0x8000 | octal, 0x4000 inverted)
//             26 flags: bit 0 wide, bit 1 group call, bits 4-5 power (0 the radio's setting, 1 low, 2 mid, 3 high)
//             27 digital: 0 FM, 1 DMR, 2 NXDN, 3 P25, 4 NXDN 9600, 6 YSF, 7 M17, 8 D-STAR
//             28 DMR color code (low 4 bits), timeslot 2 (bit 4)   29 spare   30 talk group or ID (u32)   34-39 spare
#pragma once
#include <stdint.h>
#include "radio.h"

#define CH_ZONES 128
#define CH_MEMBERS 4096
#define CH_REC 40
#define CH_RECS 4000

void chans_load(void);				// read the zone list again (after the website wrote it)
int chans_zones(void);
const char *chans_zone_name(int z);
int chans_zone_len(int z);
const chan_t *chans_get(int z, int i);		// i-th channel of zone z (a cached copy)
int chans_rec_of(int z, int i);		// its record number, -1 if none
// Editing on the radio (each returns 1 when written)
int chans_add(int z, int at, const chan_t *c);	// a new channel into zone z at position at (or the end)
int chans_set(int z, int i, const chan_t *c);	// change a channel (every zone that holds it sees the change)
int chans_remove(int z, int i);		// take it out of the zone; the record is freed when no zone holds it
int chans_move(int z, int i, int to);		// reorder within the zone
int chans_new_zone(const char *name);		// a new empty zone, its number (-1 if full)
int chans_new_list(const char *name);		// a new empty scan list (a zone flagged as one), its number (-1 if full)
int chans_zone_is_list(int z);
void chans_list_opts(int z, uint8_t o[3]);	// a scan list's options (vote scan: radio.c), zeros for a zone
int chans_list_set_opts(int z, const uint8_t o[3]);	// written to the flash; 1 done			// 1: a scan list
int chans_link(int z, int at, int rec);	// put the channel with record number rec into zone z too (1 done, 2 already there, 0 failed)
int chans_total(void);				// records in use
