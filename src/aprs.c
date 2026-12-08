// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32: APRS (see aprs.h). The demodulator: mark (1200 Hz) and space (2200 Hz) correlators over one bit,
// their difference low-passed, a bit clock that locks to the transitions, NRZI, HDLC with bit unstuffing, FCS check.
#include "aprs.h"
#include "port.h"
#include "c7000.h"
#include "board.h"
#include "ui.h"
#include "mini.h"

station_t stations[NSTATIONS];
int nstations;
uint32_t aprs_frames, aprs_bad;
static int changed;
int aprs_new(void) { int c = changed; changed = 0; return c; }

static const int16_t sintab[64] = { 0,1606,3196,4756,6270,7723,9102,10393,11585,12664,13622,14449,15136,15678,16068,16304,16383,16304,16068,15678,15136,14449,13622,12664,11585,10393,9102,7723,6270,4756,3196,1606,0,-1606,-3196,-4756,-6270,-7723,-9102,-10393,-11585,-12664,-13622,-14449,-15136,-15678,-16068,-16304,-16383,-16304,-16068,-15678,-15136,-14449,-13622,-12664,-11585,-10393,-9102,-7723,-6270,-4756,-3196,-1606 };
#define SIN(p) sintab[((p) >> 26) & 63]
#define COS(p) sintab[(((p) >> 26) + 16) & 63]
// phase steps per 8 kHz sample, in 2^32 units
#define STEP_MARK  644245094u	// 1200 / 8000 x 2^32
#define STEP_SPACE 1181116006u	// 2200 / 8000
#define WIN 7			// one bit is 6.67 samples

static int32_t mi[WIN], mq[WIN], si[WIN], sq[WIN];
static int32_t smi, smq, ssi, ssq, lp, hi, lo;
static uint32_t pm, ps, clk;
static int widx, last_sym;
static uint8_t frame[340];
static int flen, ones, inframe;
static uint8_t byte, nbits;

static uint16_t fcs(const uint8_t *p, int n)
{
	uint16_t c = 0xFFFF;
	while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c & 1 ? (c >> 1) ^ 0x8408 : c >> 1; }
	return (uint16_t)~c;
}

static void call_of(const uint8_t *a, char *out)	// an AX.25 address: six shifted letters, the SSID
{
	int n = 0;
	for (int i = 0; i < 6; i++) { char c = (char)(a[i] >> 1); if (c != ' ') out[n++] = c; }
	int ssid = (a[6] >> 1) & 15;
	if (ssid) { out[n++] = '-'; if (ssid >= 10) out[n++] = '1'; out[n++] = (char)('0' + ssid % 10); }
	out[n] = 0;
}

static int32_t coord(const uint8_t *p, int deg_digits, char *hemi)	// "4042.77N" -> 1e-5 degrees
{
	int32_t d = 0;
	for (int i = 0; i < deg_digits; i++) { if (p[i] < '0' || p[i] > '9') return 0x7FFFFFFF; d = d * 10 + (p[i] - '0'); }
	const uint8_t *m = p + deg_digits;	// MM.mm
	if (m[2] != '.') return 0x7FFFFFFF;
	for (int i = 0; i < 5; i++) if (i != 2 && (m[i] < '0' || m[i] > '9')) return 0x7FFFFFFF;
	int32_t mm100 = (m[0] - '0') * 1000 + (m[1] - '0') * 100 + (m[3] - '0') * 10 + (m[4] - '0');
	*hemi = (char)m[5];
	return d * 100000 + mm100 * 50 / 3;	// minutes x100 -> 1e-5 degrees
}

static void got_frame(const uint8_t *f, int n)
{
	int a = 0;
	while (a + 7 <= n && !(f[a + 6] & 1)) a += 7;	// to the last address
	a += 7;
	if (a < 14 || a + 2 > n || f[a] != 0x03 || f[a + 1] != 0xF0) return;
	const uint8_t *info = f + a + 2;
	int il = n - (a + 2);
	char call[10];
	call_of(f + 7, call);
	station_t *s = 0;
	for (int i = 0; i < nstations; i++) if (!strcmp(stations[i].call, call)) s = &stations[i];
	if (!s) {			// new: at the top, the oldest falls off
		memmove(&stations[1], &stations[0], sizeof stations[0] * (NSTATIONS - 1));
		s = &stations[0];
		memset(s, 0, sizeof *s);
		strcpy(s->call, call);
		s->lat_e5 = s->lon_e5 = 0x7FFFFFFF;
		if (nstations < NSTATIONS) nstations++;
	}
	s->count++; s->hour = rv.hour; s->minute = rv.minute;
	const uint8_t *t = info;
	int tl = il;
	if (il > 0 && (info[0] == '@' || info[0] == '/') && il >= 8) { t += 7; tl -= 7; }	// a time stamp first
	if (tl >= 19 && (t[0] == '!' || t[0] == '=' || t == info + 7)) {
		const uint8_t *p = t[0] == '!' || t[0] == '=' ? t + 1 : t;
		char h1 = 0, h2 = 0;
		int32_t la = coord(p, 2, &h1), lo = coord(p + 9, 3, &h2);
		if (la != 0x7FFFFFFF && lo != 0x7FFFFFFF) {
			s->lat_e5 = h1 == 'S' ? -la : la; s->lon_e5 = h2 == 'W' ? -lo : lo;
			t = p + 19; tl = (int)(info + il - t);
		}
	}
	int k = 0;
	for (int i = 0; i < tl && k < 27; i++) if (t[i] >= 32 && t[i] < 127) s->text[k++] = (char)t[i];
	s->text[k] = 0;
	changed = 1;
}

int (*aprs_raw)(const uint8_t *frame, int n);
static void bit_in(int b)	// one NRZI-decoded bit
{
	if (b) {
		if (++ones > 6) { inframe = 0; ones = 0; }	// abort
		byte = (uint8_t)(byte >> 1 | 0x80); nbits++;
	} else {
		if (ones == 6) {			// a flag: the end of one frame, the start of the next
			if (flen >= 18) {
				uint16_t c = (uint16_t)(frame[flen - 2] | frame[flen - 1] << 8);
				if (c == fcs(frame, flen - 2)) { aprs_frames++; if (!aprs_raw || !aprs_raw(frame, flen - 2)) { port_kiss_ax25(frame, flen - 2); got_frame(frame, flen - 2); } } else aprs_bad++;
			}
			flen = 0; nbits = 0; byte = 0; inframe = 1; ones = 0;
			return;
		}
		if (ones == 5) { ones = 0; return; }	// a stuffed zero
		byte >>= 1; nbits++;
	}
	if (!b) ones = 0;
	if (nbits == 8) {
		if (inframe && flen < (int)sizeof frame) frame[flen++] = byte;
		nbits = 0;
	}
}

void aprs_samples(const int16_t *x, int n)
{
	for (int k = 0; k < n; k++) {
		int32_t v = x[k] >> 4;
		smi -= mi[widx]; smq -= mq[widx]; ssi -= si[widx]; ssq -= sq[widx];
		mi[widx] = v * SIN(pm) >> 14; mq[widx] = v * COS(pm) >> 14;
		si[widx] = v * SIN(ps) >> 14; sq[widx] = v * COS(ps) >> 14;
		smi += mi[widx]; smq += mq[widx]; ssi += si[widx]; ssq += sq[widx];
		widx = (widx + 1) % WIN;
		pm += STEP_MARK; ps += STEP_SPACE;
		// tone amplitudes (|I| + |Q| / 2 style magnitude), their difference; the slicer's threshold sits halfway between
		// the recent mark and space levels, so de-emphasis (a weaker 2200 Hz) doesn't bias it
		int32_t am = smi < 0 ? -smi : smi, bm = smq < 0 ? -smq : smq, as = ssi < 0 ? -ssi : ssi, bs = ssq < 0 ? -ssq : ssq;
		int32_t m = am > bm ? am + bm / 2 : bm + am / 2, s = as > bs ? as + bs / 2 : bs + as / 2;
		int32_t d = m - s;
		lp += (d - lp) >> 1;
		int sym = lp > (hi + lo) / 2;	// 1 = mark
		if (sym) hi += (lp - hi) >> 5; else lo += (lp - lo) >> 5;	// the mark and space levels, averaged
		// the bit clock: a turn per bit; bits are read as it wraps; a transition should come half a turn later,
		// and each one pulls the clock a quarter of the way there
		uint32_t before = clk;
		clk += 644245094u;		// 1200 / 8000 of a turn
		if (sym != last_sym) {
			int32_t e = (int32_t)(clk - 0x80000000u);
			clk -= (uint32_t)(e / 4);
			last_sym = sym;
		}
		if (clk < before) {
			static int prev;
			bit_in(sym == prev);	// NRZI: no change = 1
			prev = sym;
		}
	}
}

// ---- transmit: the frame as tones from the HR_C7000's tone sender, NRZI, LSB first, bit stuffed ----
static int tone_hi;
static uint32_t t_next;
static void tx_bit(int b)	// NRZI: a 0 changes the tone
{
	if (!b) { tone_hi = !tone_hi; c7_tone_freq(tone_hi ? 2200 : 1200); }
	t_next += 70000;		// 84 MHz / 1200 baud
	while ((int32_t)(board_ticks() - t_next) < 0) {}
}
static int tx_ones;
static void tx_byte(uint8_t b, int stuff)
{
	for (int i = 0; i < 8; i++) {
		int bit = (b >> i) & 1;
		tx_bit(bit);
		if (stuff) { if (bit) { if (++tx_ones == 5) { tx_bit(0); tx_ones = 0; } } else tx_ones = 0; }
	}
}
static int addr(uint8_t *p, const char *call, int ssid, int last)
{
	int i = 0;
	for (; i < 6 && call[i]; i++) p[i] = (uint8_t)(call[i] << 1);
	for (; i < 6; i++) p[i] = ' ' << 1;
	p[6] = (uint8_t)(0x60 | (ssid & 15) << 1 | (last ? 1 : 0));
	return 7;
}
static char *num(char *p, int32_t v, int digits) { for (int i = digits - 1; i >= 0; i--) { p[i] = (char)('0' + v % 10); v /= 10; } return p + digits; }

static const uint32_t region_hz[APRS_REGIONS] = { 144390000, 144800000, 145175000, 144575000, 144660000, 144640000, 145825000, 437550000 };
static const char *const path_text[APRS_PATHS] = { "", "WIDE1-1", "WIDE1-1,WIDE2-1", "WIDE2-1", "WIDE2-2", "ARISS" };
static int cur_region, cur_path = APRS_PATH_W1W2;
uint32_t aprs_region_hz(int r) { return r >= 0 && r < APRS_REGIONS ? region_hz[r] : region_hz[0]; }
const char *aprs_path_text(int p) { return p >= 0 && p < APRS_PATHS ? path_text[p] : ""; }
void aprs_set(int region, int path) { cur_region = region >= 0 && region < APRS_REGIONS ? region : 0; cur_path = path >= 0 && path < APRS_PATHS ? path : APRS_PATH_W1W2; }
uint32_t aprs_hz(void) { return region_hz[cur_region]; }
int aprs_frame(uint8_t *f, int max, const char *call, int ssid, int32_t lat_e5, int32_t lon_e5, const char *comment)
{
	if (max < 100) return 0;
	const char *path = path_text[cur_path];
	int n = 0;
	n += addr(f + n, "APWVX1", 0, 0);	// destination: WaveX (experimental APZ-style)
	n += addr(f + n, call, ssid, !*path);
	for (const char *s = path; *s; ) {	// the path: digipeaters, "NAME-n" each, comma between
		char nm[7]; int i = 0, sub = 0;
		while (*s && *s != ',' && *s != '-' && i < 6) nm[i++] = *s++;
		nm[i] = 0;
		if (*s == '-') { s++; while (*s >= '0' && *s <= '9') sub = sub * 10 + (*s++ - '0'); }
		while (*s && *s != ',') s++;
		if (*s == ',') s++;
		n += addr(f + n, nm, sub, !*s);
	}
	f[n++] = 0x03; f[n++] = 0xF0;
	char *p = (char *)f + n, *start = p;
	*p++ = '!';
	int32_t la = lat_e5 < 0 ? -lat_e5 : lat_e5, lo = lon_e5 < 0 ? -lon_e5 : lon_e5;
	int32_t lad = la / 100000, lam = (la % 100000) * 6000 / 100000;	// minutes x100
	int32_t lod = lo / 100000, lom = (lo % 100000) * 6000 / 100000;
	p = num(p, lad, 2); p = num(p, lam / 100, 2); *p++ = '.'; p = num(p, lam % 100, 2); *p++ = lat_e5 < 0 ? 'S' : 'N';
	*p++ = '/';
	p = num(p, lod, 3); p = num(p, lom / 100, 2); *p++ = '.'; p = num(p, lom % 100, 2); *p++ = lon_e5 < 0 ? 'W' : 'E';
	*p++ = '[';			// symbol: a person on foot (handheld)
	for (int i = 0; comment[i] && p - start < 60; i++) *p++ = comment[i];
	n += (int)(p - start);
	return n;
}
int aprs_beacon(const char *call, int ssid, int32_t lat_e5, int32_t lon_e5, const char *comment)
{
	static uint8_t f[160];
	return aprs_send_raw(f, aprs_frame(f, sizeof f, call, ssid, lat_e5, lon_e5, comment));
}
static uint8_t f[340]; static int sent_n;	// the frame being sent (and the last one sent)
const uint8_t *aprs_sent(int *n) { *n = sent_n; return f; }
int aprs_send_raw(const uint8_t *frame, int len)	// an AX.25 frame (no FCS) as 1200 baud AFSK
{
	if (len < 16 || len > 330) return 0;
	for (int i = 0; i < len; i++) f[i] = frame[i];
	int n = len; sent_n = len;
	uint16_t c = fcs(f, n);
	f[n++] = (uint8_t)c; f[n++] = (uint8_t)(c >> 8);
	tone_hi = 0;
	c7_tone(1200);
	t_next = board_ticks();
	for (int i = 0; i < 40; i++) tx_byte(0x7E, 0);	// ~270 ms of flags: the far squelch opens
	tx_ones = 0;
	for (int i = 0; i < n; i++) tx_byte(f[i], 1);
	for (int i = 0; i < 3; i++) tx_byte(0x7E, 0);
	c7_tone(0);
	return 1;
}
