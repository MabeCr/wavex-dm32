// Heard lately: the last callers on a scan list or channel, for Home. Pure bookkeeping (no radio, no screen), so it
// is tested on the host. A call is kept under the scope it was heard in (a scan list, else the channel); the newest
// comes first, each caller (and talk group) once. RF's "heard lately" (MIT) was the reference.
#ifndef HEARD_H
#define HEARD_H
#include <stdint.h>

#define HEARD_MAX 9			// calls kept over every scope; Home shows the newest three of the scope it is on

typedef struct {
	uint32_t src, dst;		// the caller and the talk group (or the called unit)
	uint8_t group;			// 1 a talk group, 0 a private call
	uint8_t site;			// the site that carried it on a vote scan (1-based), else 0
} heard_t;

#define HEARD_LIST_SCOPE(zone)	((uint16_t)(0x8000u | (zone)))	// a scan list scan; a channel's scope is its number

void heard_clear(void);
// A call heard now. src 0 and our own ID (own, 0 = none) are left out. A caller already in the scope moves to
// the top (with the site it is on now).
void heard_note(uint16_t scope, uint32_t src, uint32_t dst, int group, int site, uint32_t own);
int heard_get(uint16_t scope, heard_t *out, int max);	// newest first; returns how many
uint32_t heard_seq(void);		// counts changes, for redraws
#endif
