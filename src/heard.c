#include <string.h>
#include "heard.h"

typedef struct { heard_t h; uint16_t scope; } ent_t;
static ent_t ent[HEARD_MAX];
static int n;
static uint32_t seq;

void heard_clear(void) { n = 0; seq++; }
uint32_t heard_seq(void) { return seq; }

void heard_note(uint16_t scope, uint32_t src, uint32_t dst, int group, int site, uint32_t own)
{
	if (!src || (own && src == own)) return;
	int i;
	for (i = 0; i < n; i++) if (ent[i].scope == scope && ent[i].h.src == src && ent[i].h.dst == dst) break;
	if (i == n) { if (n < HEARD_MAX) n++; i = n - 1; }		// new: the oldest of all makes room when full
	ent_t e = { { src, dst, (uint8_t)(group != 0), (uint8_t)site }, scope };
	int same = i == 0 && ent[0].scope == scope && ent[0].h.src == src && ent[0].h.dst == dst
		&& ent[0].h.group == e.h.group && ent[0].h.site == e.h.site;
	memmove(&ent[1], &ent[0], (size_t)i * sizeof ent[0]);
	ent[0] = e;
	if (!same) seq++;
}

int heard_get(uint16_t scope, heard_t *out, int max)
{
	int k = 0;
	for (int i = 0; i < n && k < max; i++) if (ent[i].scope == scope) out[k++] = ent[i].h;
	return k;
}
