// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: your own channels and zones in the data flash (see chans.h for the layout)
#include <string.h>
#include "chans.h"
#include "flash.h"

#define HDR FLASH_CH
#define MEMB (FLASH_CH + 4096u)
#define RECS (FLASH_CH + 3u * 4096u)

static int header_write(void);
static struct { char name[17]; uint16_t first, n; uint8_t kind, opt[3]; } zl[CH_ZONES];	// kind: 1 a scan list; opt: its options
static int nz;
extern uint8_t port_sect[4096];	// one sector, for the writes (shared with the cable link's buffer)
#define sec port_sect

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

// a small cache of decoded channels: zone_chan() is called many times for the same channel
#define NC 16
static struct { int rec; chan_t c; } cache[NC];
static int cache_next;
static void cache_clear(void) { for (int i = 0; i < NC; i++) cache[i].rec = -1; }

void chans_load(void)
{
	uint8_t h[16];
	nz = 0; cache_clear();
	if (!flash_read(HDR, h, 16) || memcmp(h, "WXC1", 4)) return;
	int n = rd16(h + 4);
	if (n > CH_ZONES) n = CH_ZONES;
	for (int z = 0; z < n; z++) {
		uint8_t e[24];
		if (!flash_read(HDR + 16u + 24u * (uint32_t)z, e, 24)) break;
		int k = 0;
		for (; k < 16 && e[k] && e[k] != 0xFF; k++) zl[z].name[k] = (char)(e[k] >= 32 && e[k] < 127 ? e[k] : '?');
		zl[z].name[k] = 0;
		if (!k) strcpy(zl[z].name, "Zone");
		zl[z].first = rd16(e + 16); zl[z].n = rd16(e + 18);
		zl[z].kind = e[20] == 'L'; zl[z].opt[0] = zl[z].opt[1] = zl[z].opt[2] = 0;
		if (zl[z].kind) { zl[z].opt[0] = e[21]; zl[z].opt[1] = e[22]; zl[z].opt[2] = e[23]; }
		if (zl[z].first >= CH_MEMBERS || zl[z].first + zl[z].n > CH_MEMBERS) zl[z].n = 0;
	}
	nz = n;
}
int chans_zones(void) { return nz; }
const char *chans_zone_name(int z) { return z >= 0 && z < nz ? zl[z].name : ""; }
int chans_zone_is_list(int z) { return z >= 0 && z < nz && zl[z].kind; }
void chans_list_opts(int z, uint8_t o[3]) { for (int i = 0; i < 3; i++) o[i] = z >= 0 && z < nz && zl[z].kind ? zl[z].opt[i] : 0; }
int chans_list_set_opts(int z, const uint8_t o[3])
{
	if (z < 0 || z >= nz || !zl[z].kind) return 0;
	for (int i = 0; i < 3; i++) zl[z].opt[i] = o[i];
	return header_write();
}
int chans_zone_len(int z) { return z >= 0 && z < nz ? zl[z].n : 0; }
int chans_rec_of(int z, int i)
{
	uint8_t m[2];
	if (z < 0 || z >= nz || i < 0 || i >= zl[z].n) return -1;
	if (!flash_read(MEMB + 2u * (uint32_t)(zl[z].first + i), m, 2)) return -1;
	int r = rd16(m);
	return r < CH_RECS ? r : -1;
}
static void decode(const uint8_t *r, chan_t *c)
{
	memset(c, 0, sizeof *c);
	int k = 0;
	for (; k < 14 && r[k] && r[k] != 0xFF; k++) c->name[k] = (char)(r[k] >= 32 && r[k] < 127 ? r[k] : '?');
	c->name[k] = 0;
	c->rx = rd32(r + 14); c->tx = rd32(r + 18);
	if (c->rx < 16000000 || c->rx > 1300000000) c->rx = 0;
	if (c->tx == 0xFFFFFFFF || (c->tx && (c->tx < 16000000 || c->tx > 1300000000))) c->tx = 0;
	c->rx_tone = rd16(r + 22); c->tx_tone = rd16(r + 24);
	if (c->rx_tone == 0xFFFF) c->rx_tone = 0;
	if (c->tx_tone == 0xFFFF) c->tx_tone = 0;
	c->wide = r[26] & 1; c->group = (r[26] >> 1) & 1;
	c->digital = r[27] <= 8 ? r[27] : 0;
	c->cc = r[28] & 15; c->ts = r[28] & 0x10 ? 2 : 1;
	c->tg = rd32(r + 30); if (c->tg == 0xFFFFFFFF) c->tg = 0;
	if (!c->name[0]) strcpy(c->name, "Channel");
}
static void encode(const chan_t *c, uint8_t *r)
{
	memset(r, 0, CH_REC);
	strncpy((char *)r, c->name, 14);
	wr32(r + 14, c->rx); wr32(r + 18, c->tx);
	wr16(r + 22, c->rx_tone); wr16(r + 24, c->tx_tone);
	r[26] = (uint8_t)((c->wide & 1) | (c->group & 1) << 1);
	r[27] = c->digital;
	r[28] = (uint8_t)((c->cc & 15) | (c->ts == 2 ? 0x10 : 0));
	wr32(r + 30, c->tg);
}
static chan_t blank = { "-", 0, 0, 0, 0, 0, 1, 1, 1, 1, 0 };
const chan_t *chans_get(int z, int i)
{
	int rec = chans_rec_of(z, i);
	if (rec < 0) return &blank;
	for (int k = 0; k < NC; k++) if (cache[k].rec == rec) return &cache[k].c;
	uint8_t r[CH_REC];
	if (!flash_read(RECS + CH_REC * (uint32_t)rec, r, CH_REC)) return &blank;
	int k = cache_next; cache_next = (cache_next + 1) % NC;
	decode(r, &cache[k].c); cache[k].rec = rec;
	return &cache[k].c;
}
int chans_total(void)
{
	int n = 0; uint8_t f[4];
	for (int r = 0; r < CH_RECS; r++) if (flash_read(RECS + CH_REC * (uint32_t)r, f, 4) && rd32(f) != 0xFFFFFFFF) n++;
	return n;
}

// ---- writing ----
static int sector_edit(uint32_t addr, const void *data, uint32_t len)	// read the sector, change len bytes at addr, write it
{
	uint32_t base = addr & ~4095u, off = addr - base;
	if (off + len > 4096 || !flash_read(base, sec, 4096)) return 0;
	memcpy(sec + off, data, len);
	return flash_save(base, sec, 4096);
}
static int header_write(void)		// the header from the zone list in memory
{
	uint8_t h[16];
	if (!flash_read(HDR, sec, 4096)) return 0;
	memset(sec, 0xFF, 4096);
	memcpy(h, "WXC1", 4); wr16(h + 4, (uint16_t)nz); wr16(h + 6, 0); memset(h + 8, 0, 8);
	memcpy(sec, h, 16);
	for (int z = 0; z < nz; z++) {
		uint8_t *e = sec + 16 + 24 * z;
		memset(e, 0, 24); strncpy((char *)e, zl[z].name, 16);
		wr16(e + 16, zl[z].first); wr16(e + 18, zl[z].n);
		if (zl[z].kind) { e[20] = 'L'; e[21] = zl[z].opt[0]; e[22] = zl[z].opt[1]; e[23] = zl[z].opt[2]; }
	}
	return flash_save(HDR, sec, 4096);
}
static int members_used(void) { int m = 0; for (int z = 0; z < nz; z++) if (zl[z].first + zl[z].n > m) m = zl[z].first + zl[z].n; return m; }
static int member_get(int k) { uint8_t m[2]; return flash_read(MEMB + 2u * (uint32_t)k, m, 2) ? rd16(m) : 0xFFFF; }
// insert value v at list position p (everything from p moves up one); the upper sector first, so its new contents
// are made from old entries that are still unchanged
static int members_insert(int p, uint16_t v)
{
	int used = members_used();
	if (used >= CH_MEMBERS || p > used) return 0;
	for (int s = 1; s >= 0; s--) {
		int k0 = s * 2048;
		if (k0 > used) continue;
		if (!flash_read(MEMB + 4096u * (uint32_t)s, sec, 4096)) return 0;
		for (int j = 2047; j >= 0; j--) {
			int k = k0 + j;
			if (k < p || k > used) continue;
			uint16_t nv = k == p ? v : j > 0 ? rd16(sec + 2 * (j - 1)) : (uint16_t)member_get(k - 1);
			wr16(sec + 2 * j, nv);
		}
		if (!flash_save(MEMB + 4096u * (uint32_t)s, sec, 4096)) return 0;
	}
	return 1;
}
// remove the entry at p (everything above moves down one); the lower sector first
static int members_remove(int p)
{
	int used = members_used();
	for (int s = 0; s < 2; s++) {
		int k0 = s * 2048;
		if (k0 + 2047 < p || k0 >= used) continue;
		if (!flash_read(MEMB + 4096u * (uint32_t)s, sec, 4096)) return 0;
		for (int j = 0; j < 2048; j++) {
			int k = k0 + j;
			if (k < p) continue;
			uint16_t nv = k + 1 < used ? (j + 1 < 2048 ? rd16(sec + 2 * (j + 1)) : (uint16_t)member_get(k + 1)) : 0xFFFF;
			wr16(sec + 2 * j, nv);
		}
		if (!flash_save(MEMB + 4096u * (uint32_t)s, sec, 4096)) return 0;
	}
	return 1;
}
static int free_record(void)
{
	uint8_t f[4];
	for (int r = 0; r < CH_RECS; r++) if (flash_read(RECS + CH_REC * (uint32_t)r, f, 4) && rd32(f) == 0xFFFFFFFF) return r;
	return -1;
}
static int record_write(int rec, const chan_t *c)
{
	uint8_t r[CH_REC];
	if (c) encode(c, r); else memset(r, 0xFF, CH_REC);
	cache_clear();
	uint32_t a = RECS + CH_REC * (uint32_t)rec, b = a + CH_REC - 1;
	if ((a & ~4095u) == (b & ~4095u)) return sector_edit(a, r, CH_REC);
	uint32_t first = 4096 - (a & 4095u);		// a record across two sectors
	return sector_edit(a, r, first) && sector_edit(a + first, r + first, CH_REC - first);
}
static int new_zone(const char *name, int kind)
{
	if (nz >= CH_ZONES) return -1;
	if (!nz) {				// nothing yet: a fresh header (the member list starts empty)
		uint8_t h[4];
		if (!flash_read(HDR, h, 4) || memcmp(h, "WXC1", 4)) {	// the area may hold old data: clear the list and records
			memset(sec, 0xFF, 4096);
			for (uint32_t a = MEMB; a < FLASH_CH_END; a += 4096u) if (!flash_save(a, sec, 4096)) return -1;
		}
	}
	memset(zl[nz].name, 0, sizeof zl[nz].name); strncpy(zl[nz].name, name, 16);
	zl[nz].first = (uint16_t)members_used(); zl[nz].n = 0; zl[nz].kind = (uint8_t)kind; zl[nz].opt[0] = zl[nz].opt[1] = zl[nz].opt[2] = 0;
	nz++;
	if (!header_write()) { nz--; return -1; }
	return nz - 1;
}
int chans_new_zone(const char *name) { return new_zone(name, 0); }
int chans_new_list(const char *name) { return new_zone(name, 1); }
static int record_used(int rec)
{
	uint8_t f[4];
	return rec >= 0 && rec < CH_RECS && flash_read(RECS + CH_REC * (uint32_t)rec, f, 4) && rd32(f) != 0xFFFFFFFF;
}
int chans_link(int z, int at, int rec)
{
	if (z < 0 || z >= nz || !record_used(rec)) return 0;
	for (int i = 0; i < zl[z].n; i++) if (chans_rec_of(z, i) == rec) return 2;
	if (at < 0 || at > zl[z].n) at = zl[z].n;
	int p = zl[z].first + at;
	if (!members_insert(p, (uint16_t)rec)) return 0;
	zl[z].n++;
	for (int k = 0; k < nz; k++) if (k != z && zl[k].first >= p) zl[k].first++;
	return header_write();
}
int chans_add(int z, int at, const chan_t *c)
{
	if (z < 0 || z >= nz) return 0;
	int rec = free_record();
	if (rec < 0 || !record_write(rec, c)) return 0;
	if (at < 0 || at > zl[z].n) at = zl[z].n;
	int p = zl[z].first + at;
	if (!members_insert(p, (uint16_t)rec)) { record_write(rec, 0); return 0; }
	zl[z].n++;
	for (int k = 0; k < nz; k++) if (k != z && zl[k].first >= p) zl[k].first++;
	return header_write();
}
int chans_set(int z, int i, const chan_t *c)
{
	int rec = chans_rec_of(z, i);
	return rec >= 0 && record_write(rec, c);
}
static int referenced(int rec)
{
	int used = members_used();
	for (int k = 0; k < used; k++) if (member_get(k) == rec) return 1;
	return 0;
}
int chans_remove(int z, int i)
{
	int rec = chans_rec_of(z, i);
	if (rec < 0) return 0;
	int p = zl[z].first + i;
	if (!members_remove(p)) return 0;
	zl[z].n--;
	for (int k = 0; k < nz; k++) if (k != z && zl[k].first > p) zl[k].first--;
	if (!header_write()) return 0;
	if (!referenced(rec)) record_write(rec, 0);
	cache_clear();
	return 1;
}
int chans_move(int z, int i, int to)
{
	int rec = chans_rec_of(z, i);
	if (rec < 0 || to < 0 || to >= zl[z].n || to == i) return rec >= 0;
	int p = zl[z].first + i, q = zl[z].first + to;
	if (!members_remove(p)) return 0;
	if (!members_insert(q, (uint16_t)rec)) return 0;
	cache_clear();
	return 1;
}
