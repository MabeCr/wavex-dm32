// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/track.h"
// WaveX DM-32 in the browser: the firmware's UI and radio logic (the same C as the radio), a 240 x 320 screen.
#include <string.h>
#include "../src/gfx.h"
#include "../src/ui.h"
#include "../src/gps.h"
#include "../src/radio.h"
#include "../src/aprs.h"
#include "../src/settings.h"
void gps_power(int on) { (void)on; }
void gps_poll(void) {}
static color_t fb[LCD_H][LCD_W];
static int wx, wy, ww, cx, cy;
void disp_init(void) { memset(fb, 0, sizeof fb); }
void disp_window(int x, int y, int w, int h) { (void)h; wx = x; wy = y; ww = w; cx = x; cy = y; }
static int flipped;
void disp_flip(int on) { flipped = on; }
static void put(color_t c) { if (cx >= 0 && cx < LCD_W && cy >= 0 && cy < LCD_H) { if (flipped) fb[LCD_H - 1 - cy][LCD_W - 1 - cx] = c; else fb[cy][cx] = c; } if (++cx >= wx + ww) { cx = wx; cy++; } }
void disp_color(color_t c, uint32_t n) { while (n--) put(c); }
void disp_push(const color_t *px, uint32_t n) { while (n--) put(*px++); }
__attribute__((export_name("fb"))) void *web_fb(void) { return fb; }
__attribute__((export_name("start"))) void web_start(void) { disp_init(); settings_load(); ui_init(); { void ui_demo_tz(int); ui_demo_tz(6); } radio_init(); ui_redraw(); }
__attribute__((export_name("key"))) void web_key(int k) { if (k > 0 && k < K_COUNT && k != K_PTT) ui_key(k); }
__attribute__((export_name("keyraw"))) void web_keyraw(int k) { ui_key_raw(k); }
__attribute__((export_name("tick"))) void web_tick(int ms) { for (; ms > 0; ms -= 10) { radio_tick(10); ui_tick(10); track_tick(10); } }
__attribute__((export_name("signal"))) void web_signal(int level) { rv.rx = level > 0; rv.level = (uint8_t)level; ui_redraw(); }
// a GPS fix in New York (the demo's place, as on the UV-32 emulator) at the browser's UTC time: the clock, GPS and satellites work
static char *two(char *p, int v) { *p++ = (char)('0' + v / 10 % 10); *p++ = (char)('0' + v % 10); return p; }
static void nmea(const char *body)
{
	unsigned char x = 0; for (const char *p = body; *p; p++) x ^= (unsigned char)*p;
	const char *h = "0123456789ABCDEF"; gps_byte('$'); for (const char *p = body; *p; p++) gps_byte(*p);
	gps_byte('*'); gps_byte(h[x >> 4]); gps_byte(h[x & 15]); gps_byte('\r'); gps_byte('\n');
}
__attribute__((export_name("gps_at"))) void web_gps_at(int y, int mo, int d, int hh, int mi, int ss)
{
	char t[7], dt[7], b[96], *p;
	p = two(t, hh); p = two(p, mi); p = two(p, ss); *p = 0;
	p = two(dt, d); p = two(p, mo); p = two(p, y % 100); *p = 0;
	p = b; for (const char *q = "GPRMC,"; *q; q++) *p++ = *q; for (int i = 0; t[i]; i++) *p++ = t[i];
	for (const char *q = ".00,A,4042.7680,N,07400.3600,W,0.0,0.0,"; *q; q++) *p++ = *q; for (int i = 0; dt[i]; i++) *p++ = dt[i];
	for (const char *q = ",,,A"; *q; q++) *p++ = *q; *p = 0; nmea(b);
	p = b; for (const char *q = "GPGGA,"; *q; q++) *p++ = *q; for (int i = 0; t[i]; i++) *p++ = t[i];
	for (const char *q = ".00,4042.7680,N,07400.3600,W,1,08,0.9,12.0,M,,,,"; *q; q++) *p++ = *q; *p = 0; nmea(b);
	if (!rv.battery) { rv.battery = 84; rv.battery_mv = 8120; }
}
__attribute__((export_name("gps"))) void web_gps(void) { web_gps_at(2026, 12, 6, 16, 30, 15); ui_redraw(); }
int abs(int v) { return v < 0 ? -v : v; }
void ui_demo_open(int i);
__attribute__((export_name("open"))) void web_open(int i) { ui_demo_open(i); }
// the try page's buttons and status chips: PTT (the emulated radio "transmits": no RF here), frequency, receive, mode
void ui_ptt(int down);
__attribute__((export_name("ptt"))) void web_ptt(int down) { ui_ptt(down); }
__attribute__((export_name("hz"))) unsigned web_hz(void) { return rv.tx ? (rv.tx_hz ? rv.tx_hz : rv.hz) : rv.hz; }
__attribute__((export_name("rx"))) int web_rx(void) { return rv.rx ? (rv.level ? rv.level : 1) : 0; }
__attribute__((export_name("tx"))) int web_tx(void) { return rv.tx; }
__attribute__((export_name("scanning"))) int web_scanning(void) { return radio_scanning(); }
__attribute__((export_name("vote"))) int web_vote(void) { extern int radio_vote_site(int *); int n; return radio_vote_site(&n) | n << 8; }	// the voted site (1-based) | the sites << 8
__attribute__((export_name("mode"))) int web_mode(void) { return rv.mode; }
void sim_stations(int n); void sim_station(int i, uint32_t hz, int dbm);
__attribute__((export_name("stations"))) void web_stations(int n) { sim_stations(n); }
__attribute__((export_name("station"))) void web_station(int i, unsigned hz, int dbm) { sim_station(i, hz, dbm); }
void ui_demo_setting(int i, int v);
__attribute__((export_name("setting"))) void web_setting(int i, int v) { ui_demo_setting(i, v); }
void boot_demo(int s);
__attribute__((export_name("boot"))) void web_boot(int s) { boot_demo(s); }
// satellites in view for the GPS sky picture (demo)
__attribute__((export_name("demo_gsv"))) void web_demo_gsv(void)
{
	nmea("GPGSV,3,1,10,02,65,045,42,05,40,120,38,07,22,200,31,09,12,300,18");
	nmea("GPGSV,3,2,10,13,70,250,44,15,30,330,25,18,55,160,40,20,08,080,12");
	nmea("GPGSV,3,3,10,24,35,010,33,29,15,270,0");
	ui_redraw();
}

__attribute__((export_name("chmem"))) unsigned char *web_chmem(void) { extern unsigned char *sim_ch_mem(void); extern int sim_ch_hit(unsigned, unsigned); sim_ch_hit(0xF80000u, 1); return sim_ch_mem(); }
__attribute__((export_name("chreload"))) void web_chreload(void) { radio_channels_reload(); ui_redraw(); }
__attribute__((export_name("demo_wxa"))) void web_demo_wxa(int hz) { void radio_demo_wx_alert(int); radio_demo_wx_alert(hz); }
// heard lately, for the tests: the caller (and talk group << 32 ... kept apart) at place i of the scope now on; the count
#include "../src/heard.h"
uint16_t heard_scope_now(void);
__attribute__((export_name("heard_n"))) int web_heard_n(void) { heard_t h[HEARD_MAX]; return heard_get(heard_scope_now(), h, HEARD_MAX); }
__attribute__((export_name("heard_src"))) unsigned web_heard_src(int i) { heard_t h[HEARD_MAX]; return heard_get(heard_scope_now(), h, HEARD_MAX) > i ? h[i].src : 0; }
__attribute__((export_name("heard_dst"))) unsigned web_heard_dst(int i) { heard_t h[HEARD_MAX]; return heard_get(heard_scope_now(), h, HEARD_MAX) > i ? h[i].dst : 0; }
// satellites, for the tests
#include "../src/sats.h"
#include "../src/satclk.h"
#include "../src/satloc.h"
__attribute__((export_name("sat_time"))) void web_sat_time(int y, int mo, int d, int h, int mi, int s) { satclk_set(y, mo, d, h, mi, s); }	// a typed time
__attribute__((export_name("sat_place"))) void web_sat_place(int la, int lo) { satloc_set_typed(la, lo); sats_reset(); }	// a typed place, 1e-5 degrees
__attribute__((export_name("sat_src"))) int web_sat_src(void) { double j, a, b; return satclk_jd(&j) | satloc_get(&a, &b) << 4; }	// clock source | place source << 4
__attribute__((export_name("sat_jd"))) double web_sat_jd(void) { double j = 0; satclk_jd(&j); return j; }
int ui_alarm_count(void);
extern int sim_tx_hz;
const uint8_t *aprs_sent(int *n);
__attribute__((export_name("air_hz"))) unsigned web_air_hz(void) { return (unsigned)sim_tx_hz; }	// the frequency the transmitter was last keyed on
__attribute__((export_name("aprs_len"))) int web_aprs_len(void) { int n; aprs_sent(&n); return n; }	// the last APRS frame sent, byte by byte
__attribute__((export_name("aprs_byte"))) int web_aprs_byte(int i) { int n; return aprs_sent(&n)[i]; }
// the satellites the radio keeps, for the tests: strings go in through tlebuf as "name|line 1|line 2|note"
static char tlebuf[256];
__attribute__((export_name("tlebuf"))) char *web_tlebuf(void) { return tlebuf; }
int sats_put(const char *, const char *, const char *, uint32_t, uint32_t, uint16_t, const char *);
int sats_delete(int);
double sats_age_days(int, double);
__attribute__((export_name("sat_put"))) int web_sat_put(unsigned down, unsigned up, int tone)
{
	char *s = tlebuf, *f[4]; int n = 0; f[n++] = s;
	for (; *s && n < 4; s++) if (*s == '|') { *s = 0; f[n++] = s + 1; }
	return n == 4 && sats_put(f[0], f[1], f[2], down, up, (uint16_t)tone, f[3]);
}
__attribute__((export_name("sat_down"))) unsigned web_sat_down(int i) { return satdefs[i].down; }
__attribute__((export_name("sats_from_web"))) int web_sats_from_web(void) { return sats_from_web(); }
__attribute__((export_name("sat_del"))) int web_sat_del(int i) { return sats_delete(i); }
__attribute__((export_name("sat_age"))) double web_sat_age(int i, double jd) { return sats_age_days(i, jd); }
// the microphone, for the tests: samples go into micbuf (8 kHz, 16 bit), then mic_feed(n) hands n of them to the radio as the microphone's
static int16_t micbuf[4096];
__attribute__((export_name("micbuf"))) int16_t *web_micbuf(void) { return micbuf; }
__attribute__((export_name("mic_feed"))) void web_mic_feed(int n) { radio_sound_feed(micbuf, n); }
__attribute__((export_name("aprs_counts"))) int web_aprs_counts(int bad) { return (int)(bad ? aprs_bad : aprs_frames); }
__attribute__((export_name("alarms"))) int web_alarms(void) { return ui_alarm_count(); }
__attribute__((export_name("sat_n"))) int web_sat_n(void) { return nsats; }
// field: 0 rise (Julian date), 1 set, 2 peak elevation, 3 state of the first pass
__attribute__((export_name("sat_pass"))) double web_sat_pass(int i, int k, int f) { const pass_t *p = &plist[i][k]; return f == 0 ? p->rise_jd : f == 1 ? p->set_jd : f == 2 ? p->max_el : plist[i][0].state; }
extern int sim_quick_n, sim_full_n;
__attribute__((export_name("tunes"))) int web_tunes(int quick) { return quick ? sim_quick_n : sim_full_n; }	// retunes so far: quiet ones / full ones
uint32_t doppler(uint32_t hz, double rate_kms, int uplink);
__attribute__((export_name("sat_want"))) unsigned web_sat_want(int i, int up)	// the corrected frequency the satellite needs now
{ double j = 0, la = 0, lo = 0; satclk_jd(&j); satloc_get(&la, &lo); look_t L; look(&sats[i], j, la, lo, 0.05, &L); return doppler(up ? satdefs[i].up : satdefs[i].down, L.rate_kms, up); }
__attribute__((export_name("txhz"))) unsigned web_txhz(void) { return rv.tx_hz; }	// the transmit frequency the radio would use (the split)
// the signal chart's data: f 0 readings, 1 highest dBm, 2 lowest dBm, 3 bins
#include "../src/satsig.h"
__attribute__((export_name("sat_sig"))) int web_sat_sig(int f) { extern satsig_t sat_sig_data; satsig_stats_t st; satsig_stats(&sat_sig_data, &st); return f == 0 ? st.samples : f == 1 ? st.hi : f == 2 ? st.lo : sat_sig_data.n; }
uint16_t radio_tone(void); uint16_t radio_tx_tone(void);
extern int sim_tx_tone;
__attribute__((export_name("rxtone"))) int web_rxtone(void) { return radio_tone(); }	// the receive CTCSS the radio is set to (0.1 Hz)
__attribute__((export_name("txtone"))) int web_txtone(void) { return radio_tx_tone(); }	// the CTCSS it would transmit with
__attribute__((export_name("airtone"))) int web_airtone(void) { return sim_tx_tone; }	// the CTCSS the transmitter was last keyed with
