// SPDX-License-Identifier: GPL-3.0-or-later
// WaveX DM-32 simulator: the firmware's screens on a PC. Usage: sim "key key ..." out.rgb565
// Keys: 0-9 * # ok back up down p1 p2 sk1 sk2. Writes the 240 x 320 panel as RGB565, little endian.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../src/gfx.h"
#include "../src/ui.h"
#include "../src/gps.h"
#include "../src/radio.h"
#include "../src/settings.h"
#include "../src/p25.h"
#include "../src/nxdn.h"
void gps_power(int on) { (void)on; }
void gps_poll(void) {}

static color_t fb[LCD_H][LCD_W];
static int wx, wy, ww, wh, cx, cy;

void disp_init(void) { memset(fb, 0, sizeof fb); }
void disp_window(int x, int y, int w, int h) { wx = x; wy = y; ww = w; wh = h; cx = x; cy = y; }
static int flipped;
void disp_flip(int on) { flipped = on; }
static void put(color_t c)
{
	if (cx >= 0 && cx < LCD_W && cy >= 0 && cy < LCD_H) { if (flipped) fb[LCD_H - 1 - cy][LCD_W - 1 - cx] = c; else fb[cy][cx] = c; }
	if (++cx >= wx + ww) { cx = wx; cy++; }
}
void disp_color(color_t c, uint32_t n) { while (n--) put(c); }
void disp_push(const color_t *px, uint32_t n) { while (n--) put(*px++); }

static int key_of(const char *s)
{
	static const char *names[K_COUNT] = { "", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "#",
		"ok", "back", "up", "down", "p1", "p2", "sk1", "sk2", "ptt" };
	for (int k = 1; k < K_COUNT; k++) if (!strcmp(s, names[k])) return k;
	return 0;
}

int main(int argc, char **argv)
{
	disp_init();
	settings_load();
	ui_init();
	radio_init();
	ui_redraw();
	if (argc > 1) {
		char buf[1024];
		strncpy(buf, argv[1], sizeof buf - 1);
		for (char *t = strtok(buf, " "); t; t = strtok(0, " ")) {
			if (!strncmp(t, "gps", 3)) {	// a fix in New York, ten satellites
				const char *n[] = { "$GPRMC,083015.00,A,4042.7680,N,07400.3600,W,0.0,0.0,061226,,,A*00",
					"$GPGGA,083015.00,4042.7680,N,07400.3600,W,1,08,0.9,184.0,M,,,,*00",
					"$GPGSV,3,1,10,02,65,045,42,05,40,120,38,07,22,200,31,09,12,300,18*00",
					"$GPGSV,3,2,10,13,70,250,44,15,30,330,25,18,55,160,40,20,08,080,12*00",
					"$GPGSV,3,3,10,24,35,010,33,29,15,270,0*00" };
				for (unsigned i = 0; i < 5; i++) {	// checksums filled in here
					char line[128]; strcpy(line, n[i]);
					unsigned char x = 0; char *p = line + 1; while (*p != '*') x ^= (unsigned char)*p++;
					sprintf(p, "*%02X\r\n", x);
					for (char *q = line; *q; q++) gps_byte(*q);
				}
				rv.battery = 84; rv.battery_mv = 8120;
				ui_tick(1000); ui_redraw(); continue;
			}
			if (!strcmp(t, "logo")) { void boot_logo(void); void boot_jingle(int, int); boot_logo(); boot_jingle(0, 1); continue; }
			if (!strncmp(t, "sig:", 4)) { void sim_sig(char k); sim_sig(t[4]); continue; }
			if (!strcmp(t, "banner")) { void ui_demo_banner(void); ui_demo_banner(); continue; }
			if (!strcmp(t, "holdback")) { ui_key_raw(K_BACK); for (int ms = 0; ms < 1600; ms += 10) ui_tick(10); ui_key_raw(0); continue; }
			if (!strcmp(t, "PTT")) { ui_ptt(1); continue; }
			if (!strcmp(t, "PTTUP")) { ui_ptt(0); continue; }
			if (!strncmp(t, "t:", 2)) {	// let time pass: t:500 = half a second
				for (int ms = atoi(t + 2); ms > 0; ms -= 10) { radio_tick(10); ui_tick(10); }
				continue;
			}
			if (!strncmp(t, "rx:", 3)) { rv.rx = 1; rv.level = (uint8_t)atoi(t + 3); ui_redraw(); continue; }
			if (!strncmp(t, "p25call:", 8) || !strncmp(t, "nxdncall:", 9)) {	// a P25 / NXDN call from this ID, group 91
				extern p25_state_t p25; extern nxdn_state_t nxdn; int px = t[0] == 'p'; uint32_t id = (uint32_t)atoi(strchr(t, ':') + 1);
				rv.mode = px ? 2 : 3; rv.rx = 1; rv.level = 60;
				if (px) { p25.lc_ok = 1; p25.group = 1; p25.tg = 91; p25.src = id; p25.nac = 0x293; p25.ldus = 5; }
				else { nxdn.ids = 1; nxdn.group = 1; nxdn.dst = 91; nxdn.src = (uint16_t)id; nxdn.ran = 1; }
				ui_redraw(); continue;
			}
			int k = key_of(t);
			if (k) ui_key(k);
		}
	}
	FILE *f = fopen(argc > 2 ? argv[2] : "out.rgb565", "wb");
	fwrite(fb, sizeof fb, 1, f);
	fclose(f);
	return 0;
}
