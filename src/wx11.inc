// SPDX-License-Identifier: GPL-3.0-or-later
// ---- WaveX DM-32 1.1: key actions and long presses, the channel editor, Find, your zones on the radio, the
// weather alert screen, the sleep timer, the satellite pass alarm, Tools > GPS track, Freq counter and VOR ident.
// Included by ui.c just before the key handling.

static void slist_add_from(int z, int i); static void voteopt_open(int z);
static int light_home; static void home_live(void); static void ched_draw(void);

// ---- key actions (Settings > Keys): what SK1, and SK1 / SK2 / P1 / P2 held, do ----
static void key_action(int a)
{
	switch (a) {
	case 1: fm_button(); return;
	case 2: light_home = screen == S_HOME; open_app(A_LIGHT); return;
	case 3: radio_monitor(!radio_monitoring()); toast(radio_monitoring() ? "Monitor on" : "Monitor off"); if (screen == S_HOME) home_pills(); return;
	case 4: if (screen != S_HOME) { screen = S_HOME; home_draw(); } radio_scan(!radio_scanning()); home_live(); return;
	case 5: open_app(A_CALL); return;
	case 6: open_app(A_SMETER); return;
	case 7: radio_toggle_vfo(); if (screen == S_HOME) home_draw(); return;
	case 8: { int z = radio_zone(), zc = zone_count();
		for (int k = 0; k < zc; k++) { z = (z + 1) % zc; if (zone_len(z)) break; }
		radio_select(z, 0); { char t[32], *p = put_s(t, "Zone "); strncpy(p, zone_name(z), 16); p[16] = 0; toast(t); }
		if (screen == S_HOME) home_draw();
		return; }
	case 9: settings[SET_POWER].v = (uint8_t)((settings[SET_POWER].v + 1) % 3); settings_apply(SET_POWER);
		{ char t[24], *p = put_s(t, "TX power "); put_s(p, v_pow[settings[SET_POWER].v]); toast(t); } return;
	case 10: key_lock = 1; toast("Keys locked: hold Back to unlock"); return;
	case 11: radio_dual(!radio_dual_on()); toast(radio_dual_on() ? "Dual watch on" : "Dual watch off"); if (screen == S_HOME) home_draw(); return;
	case 12: open_app(A_TEXT); return;
	case 13: open_app(A_GPS); return;
	case 14: open_app(A_WEATHER); return;
	case 15: open_app(A_FIND); return;
	case 16: settings[SET_FLIP].v = !settings[SET_FLIP].v; settings_apply(SET_FLIP); toast(settings[SET_FLIP].v ? "Screen flipped" : "Screen upright"); return;
	}
}
static int pend_key, pend_fired, k11_bypass;
static uint32_t pend_ms;
static int long_setting(int k)
{
	if (k == K_SK1) return SET_SK1L;
	if (k == K_SK2) return SET_SK2L;
	if (screen != S_HOME) return -1;	// P1 / P2 held: only on the home screen (lists use them)
	return k == K_P1 ? SET_P1L : k == K_P2 ? SET_P2L : -1;
}
static void ui_key2(int k);
static int keys11_key(int k)		// 1: this key is handled (or waits to see whether it is held)
{
	if (k11_bypass) return 0;
	if (pend_key) return k == pend_key;	// its auto-repeat while held
	int ls = long_setting(k);
	if (ls >= 0 && settings[ls].v) { pend_key = k; pend_fired = 0; pend_ms = 0; return 1; }
	if (k == K_SK1 && settings[SET_SK1K].v && screen == S_HOME) { key_action(settings[SET_SK1K].v); return 1; }
	return 0;
}
static void keys11_tick(uint32_t ms)
{
	if (!pend_key) return;
	if (raw_key == pend_key) {
		pend_ms += ms;
		if (pend_ms >= 700 && !pend_fired) { int ls = long_setting(pend_key); pend_fired = 1; if (ls >= 0) key_action(settings[ls].v); }
		return;
	}
	int k = pend_key; pend_key = 0;
	if (!pend_fired) { k11_bypass = 1; ui_key2(k); k11_bypass = 0; }	// let go quickly: the key's normal job
}

// ---- multi-tap letters (names, Find) ----
static int mt_tap = -1, mt_i; static uint32_t mt_ms;
static void multitap(char *s, int max, int k)
{
	static const char *const nt[10] = { " 0", "-/1", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9" };
	int n = (int)strlen(s), d = k - K_0, m = (int)strlen(nt[d]);
	if (d == mt_tap && mt_ms < 1000 && n) { mt_i = (mt_i + 1) % m; s[n - 1] = nt[d][mt_i]; }
	else if (n < max) { mt_i = 0; s[n] = nt[d][0]; s[n + 1] = 0; }
	mt_tap = d; mt_ms = 0;
}

// ---- the channel editor (your zones): Up/Down field, P1 P2 / OK change, digits type, Back saves, * cancels ----
enum { EF_NAME, EF_RX, EF_TX, EF_MODE, EF_WIDE, EF_RXT, EF_TXT, EF_TG, EF_CC, EF_TS, EF_GRP, EF_N };
static const char *const ef_label[EF_N] = { "Name", "Receive", "Transmit", "Mode", "Width", "RX tone", "TX tone", "Talk group", "Color code", "Timeslot", "Call" };
static const uint8_t ed_modes[] = { 0, 1, 2, 3, 4, 6, 7, 8 };
static const char *const ed_mode_name[] = { "FM", "DMR", "NXDN", "P25", "NXDN96", "?", "YSF", "M17", "D-STAR" };
static chan_t ed_c; static int ed_mz, ed_i, ed_typing; static char ed_buf[16];
static int ed_back_app;
static char *put_tone(char *p, uint16_t t)
{
	if (!t) return put_s(p, "Off");
	if (t & 0x8000) { *p++ = 'D'; *p++ = (char)('0' + ((t >> 6) & 7)); *p++ = (char)('0' + ((t >> 3) & 7)); *p++ = (char)('0' + (t & 7)); *p++ = t & 0x4000 ? 'I' : 'N'; *p = 0; return p; }
	p = put_u(p, t / 10, 1, ' '); *p++ = '.'; return put_u(p, t % 10, 1, ' ');
}
static uint16_t tone_step(uint16_t t, int dir)	// Off, the 50 CTCSS tones, then the 208 DCS codes (normal, inverted)
{
	int i = 0;
	if (t & 0x8000) { for (int k = 0; k < 104; k++) if (dcs_codes[k] == (t & 0x1FF)) i = 51 + k + (t & 0x4000 ? 104 : 0); }
	else for (int k = 0; k < 51; k++) if (ctcss[k] == t) i = k;
	i = (i + dir + 259) % 259;
	if (i < 51) return ctcss[i];
	i -= 51; return (uint16_t)(0x8000 | (i >= 104 ? 0x4000 : 0) | dcs_codes[i % 104]);
}
static uint32_t ed_parse_mhz(const char *b)	// "14652" -> 146.520 MHz; "*" is the decimal point; 3 digits of MHz otherwise
{
	uint32_t mhz = 0, frac = 0; int fd = 0, dot = -1, nd = 0;
	for (int i = 0; b[i]; i++) if (b[i] == '.') dot = i;
	for (int i = 0; b[i]; i++) {
		if (b[i] == '.') continue;
		int d = b[i] - '0';
		int in_mhz = dot >= 0 ? i < dot : nd < 3;
		if (in_mhz) mhz = mhz * 10 + (uint32_t)d; else if (fd < 6) { frac = frac * 10 + (uint32_t)d; fd++; }
		nd++;
	}
	while (fd < 6) { frac *= 10; fd++; }
	return mhz * 1000000u + frac;
}
static void ed_row(int i, char *a, char *b)
{
	put_s(a, ef_label[i]);
	if (ed_typing && i == lst_i) { char *p = put_s(b, ed_buf); put_s(p, "_"); return; }
	switch (i) {
	case EF_NAME: put_s(b, ed_c.name); break;
	case EF_RX: put_freq(b, ed_c.rx, 4); break;
	case EF_TX: if (!ed_c.tx) put_s(b, "RX only"); else if (ed_c.tx == ed_c.rx) put_s(b, "Same"); else put_freq(b, ed_c.tx, 4); break;
	case EF_MODE: put_s(b, ed_mode_name[ed_c.digital <= 8 ? ed_c.digital : 0]); break;
	case EF_WIDE: put_s(b, ed_c.wide ? "Wide" : "Narrow"); break;
	case EF_RXT: put_tone(b, ed_c.rx_tone); break;
	case EF_TXT: put_tone(b, ed_c.tx_tone); break;
	case EF_TG: put_u(b, ed_c.tg, 1, ' '); break;
	case EF_CC: put_u(b, ed_c.cc, 1, ' '); break;
	case EF_TS: put_s(b, ed_c.ts == 2 ? "2" : "1"); break;
	case EF_GRP: put_s(b, ed_c.group ? "Group" : "Private"); break;
	}
}
static void ched_draw(void) { list_draw(ed_i < 0 ? "New channel" : "Edit channel", ed_typing ? "OK: done   Back: delete" : "OK: change  Back: save  *: cancel"); }
static void ched_open(int z, int i, const chan_t *src)		// i < 0: a new channel (src: what to start from)
{
	ed_mz = zone_mine_index(z); ed_i = i; ed_typing = 0;
	ed_c = *src;
	if (i < 0) { if (!ed_c.cc) ed_c.cc = 1; if (!ed_c.ts) ed_c.ts = 1; ed_c.group = 1; }
	open_app(A_CHEDIT);
	list_set(EF_N, 0, ed_row);
	ched_draw();
}
static void ched_commit_typing(void)
{
	if (!ed_typing) return;
	ed_typing = 0;
	int f = lst_i;
	if (f == EF_NAME) { if (ed_buf[0]) { memset(ed_c.name, 0, sizeof ed_c.name); strncpy(ed_c.name, ed_buf, 14); } return; }
	if (!ed_buf[0]) { if (f == EF_TX) ed_c.tx = ed_c.rx; return; }
	if (f == EF_RX || f == EF_TX) {
		uint32_t hz = ed_parse_mhz(ed_buf);
		if (hz < 16000000 || hz > 1300000000) { toast("Not a frequency"); return; }
		if (f == EF_RX) { int same = ed_c.tx == ed_c.rx; ed_c.rx = hz; if (same) ed_c.tx = hz; } else ed_c.tx = hz;
		return;
	}
	uint32_t v = 0; for (int i = 0; ed_buf[i]; i++) v = v * 10 + (uint32_t)(ed_buf[i] - '0');
	if (f == EF_TG) ed_c.tg = v > 16777215 ? 16777215 : v;
	if (f == EF_CC) ed_c.cc = (uint8_t)(v > 15 ? 15 : v);
}
static void ched_leave(int save)
{
	ched_commit_typing();
	int ok = 1, z = ed_mz + 3;
	if (save) {
		if (!ed_c.rx) { toast("No receive frequency: not saved"); save = 0; }
		else ok = ed_i < 0 ? chans_add(ed_mz, lst_n >= 0 ? ed_back_app : -1, &ed_c) : chans_set(ed_mz, ed_i, &ed_c);
	}
	channels_open(z);
	if (save && ed_i >= 0) { lst_i = ed_i; lst_top = lst_i >= LROWS ? lst_i - LROWS + 1 : 0; }
	if (save && ed_i < 0 && ok) { int n = zone_len(z), at = ed_back_app < 0 || ed_back_app > n - 1 ? n - 1 : ed_back_app; lst_i = at; lst_top = lst_i >= LROWS ? lst_i - LROWS + 1 : 0; }
	app_id = A_CHANNELS; channels_draw();
	if (save) toast(ok ? "Saved" : "Not saved: flash full or busy");
}
static void ched_key(int k)
{
	int f = lst_i;
	if (k == K_BACK) { if (ed_typing) { int n = (int)strlen(ed_buf); if (n) ed_buf[n - 1] = 0; else ed_typing = 0; list_row(f); return; } ched_leave(1); return; }
	if (k == K_STAR && !ed_typing) { ched_leave(0); toast("Not changed"); return; }
	if (k == K_UP || k == K_DOWN) { ched_commit_typing(); if (list_key(k)) ched_draw(); else list_row(f); return; }
	if (ed_typing && k == K_OK) { ched_commit_typing(); list_row(f); return; }
	if (k >= K_0 && k <= K_9) {
		if (f == EF_NAME) { if (!ed_typing) { ed_typing = 1; ed_buf[0] = 0; mt_tap = -1; } multitap(ed_buf, 13, k); list_row(f); return; }
		if (f == EF_RX || f == EF_TX || f == EF_TG || f == EF_CC) {
			if (!ed_typing) { ed_typing = 1; ed_buf[0] = 0; }
			int n = (int)strlen(ed_buf); if (n < 11) { ed_buf[n] = (char)('0' + k - K_0); ed_buf[n + 1] = 0; }
			list_row(f); return;
		}
	}
	if (k == K_STAR && ed_typing && (f == EF_RX || f == EF_TX)) { int n = (int)strlen(ed_buf); if (n < 11) { ed_buf[n] = '.'; ed_buf[n + 1] = 0; } list_row(f); return; }
	if (k == K_HASH && f == EF_TX) { ed_c.tx = ed_c.tx ? 0 : ed_c.rx; list_row(f); return; }	// #: receive only / back
	if (k == K_OK || k == K_P1 || k == K_P2) {
		int dir = k == K_P1 ? -1 : 1;
		switch (f) {
		case EF_MODE: { int i = 0; for (int m = 0; m < 8; m++) if (ed_modes[m] == ed_c.digital) i = m; ed_c.digital = ed_modes[(i + dir + 8) % 8]; break; }
		case EF_WIDE: ed_c.wide = !ed_c.wide; break;
		case EF_RXT: ed_c.rx_tone = tone_step(ed_c.rx_tone, dir); break;
		case EF_TXT: ed_c.tx_tone = tone_step(ed_c.tx_tone, dir); break;
		case EF_CC: ed_c.cc = (uint8_t)((ed_c.cc + dir + 16) % 16); break;
		case EF_TS: ed_c.ts = ed_c.ts == 2 ? 1 : 2; break;
		case EF_GRP: ed_c.group = !ed_c.group; break;
		case EF_NAME: case EF_RX: case EF_TX: case EF_TG: if (k == K_OK) { ed_typing = 1; ed_buf[0] = 0; mt_tap = -1; } break;
		}
		list_row(f);
	}
}

// ---- your zones in the channel list: # edit, * delete (twice), 2 / 8 move, 5 add here, 7 priority, 1 find, 3 / 9 page ----
static uint32_t del_ms = 999999; static int del_i = -1;
static int channels_key11(int k)	// 1: handled
{
	int mine = zone_is_mine(ch_zone);
	if (k == K_1) { open_app(A_FIND); return 1; }
	if ((k == K_3 || k == K_9) && lst_n) {	// a page up / down
		int step = k == K_9 ? LROWS : -LROWS;
		lst_i = lst_i + step < 0 ? 0 : lst_i + step >= lst_n ? lst_n - 1 : lst_i + step;
		lst_top = lst_i < lst_top ? lst_i : lst_i >= lst_top + LROWS ? lst_i - LROWS + 1 : lst_top;
		channels_draw(); return 1;
	}
	if (k == K_7 && lst_n) {
		int pz, pi; if (radio_prio(&pz, &pi) && pz == ch_zone && pi == lst_i) { radio_set_prio(-1, 0); toast("Priority channel off"); }
		else { radio_set_prio(ch_zone, lst_i); toast(settings[SET_PRIOW].v ? "Priority channel set" : "Priority set: turn on Settings > Scan > Priority ch."); }
		return 1;
	}
	if (k == K_6 && lst_n) {		// scan this zone (or this scan list) from its first channel
		radio_select(ch_zone, 0); radio_scan(1); screen = S_HOME; home_draw(); home_live(); return 1;
	}
	if (k == K_0 && zone_is_list(ch_zone)) { voteopt_open(ch_zone); return 1; }
	if (k == K_4 && lst_n && !zone_is_list(ch_zone)) { slist_add_from(ch_zone, lst_i); return 1; }
	if (!mine) return 0;
	if (k == K_HASH && lst_n) { ched_open(ch_zone, lst_i, zone_chan(ch_zone, lst_i)); return 1; }
	if (k == K_5) {				// a new channel after this one: what the radio is on now
		chan_t c; memset(&c, 0, sizeof c);
		if (radio_is_vfo()) { c.rx = rv.hz; c.tx = radio_tx_hz(); c.rx_tone = c.tx_tone = radio_tone(); c.wide = (uint8_t)radio_wide(); c.digital = rv.mode == 1 ? 1 : 0; strcpy(c.name, "New"); }
		else c = *zone_chan(radio_zone(), radio_index());
		c.cc = c.cc ? c.cc : 1; c.ts = c.ts ? c.ts : 1;
		ed_back_app = lst_n ? lst_i + 1 : 0;
		ched_open(ch_zone, -1, &c); return 1;
	}
	if (k == K_STAR && lst_n) {
		if (del_i == lst_i && del_ms < 2000) {
			del_i = -1;
			int ok = chans_remove(zone_mine_index(ch_zone), lst_i);
			int keep = lst_i; channels_open(ch_zone); lst_i = keep < lst_n ? keep : lst_n - 1; if (lst_i < 0) lst_i = 0; lst_top = lst_i >= LROWS ? lst_i - LROWS + 1 : 0;
			channels_draw(); toast(ok ? (zone_is_list(ch_zone) ? "Removed from the list" : "Deleted") : "Not deleted"); return 1;
		}
		del_i = lst_i; del_ms = 0; toast(zone_is_list(ch_zone) ? "Press * again to remove" : "Press * again to delete"); return 1;
	}
	if ((k == K_2 || k == K_8) && lst_n > 1) {
		int to = lst_i + (k == K_8 ? 1 : -1);
		if (to < 0 || to >= lst_n) return 1;
		if (chans_move(zone_mine_index(ch_zone), lst_i, to)) { lst_i = to; lst_top = lst_i < lst_top ? lst_i : lst_i >= lst_top + LROWS ? lst_i - LROWS + 1 : lst_top; channels_draw(); }
		else toast("Not moved");
		return 1;
	}
	return 0;
}
// ---- vote scan: the options of a scan list (chans.h has the bytes) ----
enum { VO_VOTE, VO_THR, VO_MARGIN, VO_PEEK, VO_TX, VO_N };
static int vo_z; static uint8_t vo[3], vo_dirty;
static int vo_thr(void) { return vo[1] ? (int8_t)vo[1] : VOTE_THR_DEFAULT; }
static int vo_margin(void) { return vo[2] ? vo[2] : VOTE_MARGIN_DEFAULT; }
static void vo_row(int i, char *a, char *b)
{
	static const char *const lab[VO_N] = { "Vote", "Threshold", "Margin", "Peek in calls", "Transmit" };
	char *p;
	put_s(a, lab[i]);
	switch (i) {
	case VO_VOTE: put_s(b, vo[0] & 1 ? "On" : "Off"); break;
	case VO_THR: p = put_s(b, "-"); p = put_u(p, (uint32_t)-vo_thr(), 1, ' '); put_s(p, " dBm"); break;
	case VO_MARGIN: p = put_u(b, (uint32_t)vo_margin(), 1, ' '); put_s(p, " dB"); break;
	case VO_PEEK: put_s(b, vo[0] & 2 ? "Off" : "On"); break;
	case VO_TX: if (vo[0] & 4) { strncpy(b, zone_chan(vo_z, vo[0] >> 4)->name, 11); b[11] = 0; } else put_s(b, "Voted site"); break;
	}
}
static void voteopt_draw(void) { list_draw(zone_name(vo_z), "OK: change   Back: save"); }
static void voteopt_open(int z)
{
	vo_z = z; vo_dirty = 0; chans_list_opts(zone_mine_index(z), vo);
	open_app(A_VOTEOPT);
	list_set(VO_N, 0, vo_row);
	voteopt_draw();
}
static void voteopt_close(void)
{
	if (vo_dirty) { toast(chans_list_set_opts(zone_mine_index(vo_z), vo) ? "Saved" : "Not saved"); }
	channels_open(vo_z); app_id = A_CHANNELS; channels_draw();
}
static void voteopt_key(int k)
{
	if (k == K_OK) {
		static const uint8_t mar[] = { 2, 3, 4, 5, 6, 8, 10, 12, 15, 20 };
		int n = zone_len(vo_z);
		switch (lst_i) {
		case VO_VOTE:
			if (!(vo[0] & 1)) {			// turning it on: 2 to 16 sites, all of one mode (their signals then compare)
				if (n < 2 || n > VOTE_MAX) { toast("Vote needs 2 to 16 sites"); return; }
				for (int i = 1; i < n; i++) if (zone_chan(vo_z, i)->digital != zone_chan(vo_z, 0)->digital) { toast("Vote: one mode only"); return; }
			}
			vo[0] ^= 1; break;
		case VO_THR: { int t = vo_thr() + 5; vo[1] = (uint8_t)(int8_t)(t > -50 ? -120 : t); break; }
		case VO_MARGIN: { int m = vo_margin(), j = 0; while (j < (int)sizeof mar && mar[j] <= m) j++; vo[2] = j < (int)sizeof mar ? mar[j] : mar[0]; break; }
		case VO_PEEK: vo[0] ^= 2; break;
		case VO_TX: {				// the voted site, then each site in turn
			int cur = vo[0] & 4 ? (vo[0] >> 4) + 1 : 0, nx = cur + 1;
			vo[0] &= 3;
			if (nx <= n && nx <= VOTE_MAX) vo[0] = (uint8_t)(vo[0] | 4 | ((nx - 1) << 4));
			break;
		}
		}
		vo_dirty = 1; list_row(lst_i); return;
	}
	if (list_key(k)) voteopt_draw();
}

// ---- scan lists: a zone of links to channels kept in your other zones ----
static int pick_src_z = -1, pick_src_i, pick_n; static uint8_t pick_z[CH_ZONES];	// adding a channel: which list?
static void pick_row(int i, char *a, char *b)
{
	strncpy(a, zone_name(pick_z[i]), 14); a[14] = 0;
	char *p = put_u(b, (uint32_t)zone_len(pick_z[i]), 1, ' '); put_s(p, " ch");
}
static void slist_add(int list_z, int src_z, int src_i)		// the channel goes in the list: shared when it is one of yours, else a copy
{
	int rc = 0, ok;
	if (zone_is_mine(src_z) && chans_rec_of(zone_mine_index(src_z), src_i) >= 0)
		rc = chans_link(zone_mine_index(list_z), -1, chans_rec_of(zone_mine_index(src_z), src_i));
	else rc = chans_add(zone_mine_index(list_z), -1, zone_chan(src_z, src_i)) ? 1 : 0;
	ok = rc == 1;
	radio_channels_reload();
	toast(rc == 2 ? "Already in the list" : ok ? "Added to the scan list" : "No room for it");
}
static void slist_add_from(int z, int i)
{
	pick_n = 0;
	for (int k = 0; k < zone_count() && pick_n < CH_ZONES; k++) if (zone_is_list(k)) pick_z[pick_n++] = (uint8_t)k;
	if (!pick_n) { toast("No scan list yet: * in Zones"); return; }
	if (pick_n == 1) { slist_add(pick_z[0], z, i); return; }	// one list: no question
	pick_src_z = z; pick_src_i = i;
	list_set(pick_n, 0, pick_row);
	app_id = A_ZONES; list_draw("Add to which list?", "OK: add   Back: cancel");
}
static int pick_key(int k)		// 1: handled (the picker is the Zones screen showing only the lists)
{
	if (pick_src_z < 0) return 0;
	if (k == K_OK && lst_n) { int z = pick_z[lst_i], sz = pick_src_z, si = pick_src_i; pick_src_z = -1; slist_add(z, sz, si); channels_open(sz); lst_i = si < lst_n ? si : 0; lst_top = lst_i >= LROWS ? lst_i - LROWS + 1 : 0; app_id = A_CHANNELS; channels_draw(); return 1; }
	if (k == K_BACK) { int sz = pick_src_z, si = pick_src_i; pick_src_z = -1; channels_open(sz); lst_i = si < lst_n ? si : 0; lst_top = lst_i >= LROWS ? lst_i - LROWS + 1 : 0; app_id = A_CHANNELS; channels_draw(); return 1; }
	if (list_key(k)) list_draw("Add to which list?", "OK: add   Back: cancel");
	return 1;
}
static int zones_key11(int k)
{
	if (k != K_HASH && k != K_STAR) return 0;
	int list = k == K_STAR;
	char nm[17]; int n = chans_zones(), nl = 0;
	for (int z = 0; z < n; z++) if (chans_zone_is_list(z)) nl++;
	char *p = put_s(nm, list ? "Scan " : "Zone "); put_u(p, (uint32_t)(list ? nl : n - nl) + 1, 1, ' ');
	int z = list ? chans_new_list(nm) : chans_new_zone(nm);
	if (z < 0) { toast("No room for another zone"); return 1; }
	radio_channels_reload();
	channels_open(3 + z); app_id = A_CHANNELS; channels_draw();
	toast(list ? "New scan list: 4 on a channel adds it" : "New zone: 5 adds a channel"); return 1;
}

// ---- Find: type part of a name (letters on 2-9); every zone is searched ----
#define NFOUND 40
static char fd_q[13]; static int fd_n; static uint8_t fd_z[NFOUND]; static uint16_t fd_i[NFOUND]; static int fd_dirty;
static int has_text(const char *s, const char *q)
{
	for (; *s; s++) {
		int i = 0;
		while (q[i] && s[i]) { char a = s[i], b = q[i]; if (a >= 'a' && a <= 'z') a = (char)(a - 32); if (a != b) break; i++; }
		if (!q[i]) return 1;
	}
	return 0;
}
static void find_run(void)
{
	fd_n = 0;
	if (!fd_q[0]) return;
	for (int z = 0; z < zone_count() && fd_n < NFOUND; z++) if (!zone_is_list(z))	// (a list only holds channels from other zones)
		for (int i = 0, n = zone_len(z); i < n && fd_n < NFOUND; i++)
			if (has_text(zone_chan(z, i)->name, fd_q)) { fd_z[fd_n] = (uint8_t)z; fd_i[fd_n] = (uint16_t)i; fd_n++; }
}
static void find_row(int i, char *a, char *b)
{
	const chan_t *c = zone_chan(fd_z[i], fd_i[i]);
	strncpy(a, c->name, 12); a[12] = 0;
	put_freq(b, c->rx, 3);
}
static void find_draw(void)
{
	app_title("Find");
	gfx_round(CARD_X, LIST_Y - 6, CARD_W, 30, 10, C_CARD, C_BG);
	gfx_fill(16, LIST_Y, 190, 18, C_CARD);
	gfx_text(&f_small, 16, LIST_Y, fd_q[0] ? fd_q : "Type a name: letters on 2-9", fd_q[0] ? C_TEXT : C_DIM, C_CARD);
	gfx_fill(0, LIST_Y + 30, SAFE_W, LROWS * LROW_H - 30 + 30, C_BG);
	int save_top = lst_top;
	// the results under the search box: four rows
	int rows = fd_n - lst_top < 4 ? fd_n - lst_top : 4;
	for (int r = 0; r < rows; r++) {
		int i = lst_top + r, y = LIST_Y + 32 + r * 40, sel = i == lst_i;
		char a[24] = "", b[24] = "";
		find_row(i, a, b);
		gfx_round(6, y, 208, 38, 10, sel ? C_SEP : C_CARD, C_BG);
		gfx_text(&f_small, 16, y + 10, a, C_TEXT, sel ? C_SEP : C_CARD);
		gfx_text_r(&f_small, 204, y + 10, b, sel ? C_TEXT : C_DIM, sel ? C_SEP : C_CARD);
	}
	if (fd_q[0] && !fd_n) gfx_text_c(&f_small, SAFE_W / 2, LIST_Y + 60, "Nothing found", C_DIM, C_BG);
	lst_top = save_top;
	gfx_text_c(&f_tiny, SAFE_W / 2, 276, "OK: listen   Up/Down   Back: delete", C_DIM, C_BG);
}
static void find_open(void) { fd_q[0] = 0; fd_n = 0; lst_i = lst_top = 0; lst_n = 0; mt_tap = -1; }
static void find_key(int k)
{
	if (k >= K_0 && k <= K_9) { multitap(fd_q, 12, k); fd_dirty = 1; find_run(); lst_i = lst_top = 0; find_draw(); return; }
	if (k == K_OK && fd_n) { radio_select(fd_z[lst_i], fd_i[lst_i]); screen = S_HOME; home_draw(); return; }
	if ((k == K_UP || k == K_DOWN) && fd_n) {
		lst_i = (lst_i + (k == K_DOWN ? 1 : fd_n - 1)) % fd_n;
		if (lst_i < lst_top) lst_top = lst_i;
		if (lst_i >= lst_top + 4) lst_top = lst_i - 3;
		find_draw();
	}
}
static int find_back(void) { int n = (int)strlen(fd_q); if (!n) return 0; fd_q[n - 1] = 0; mt_tap = -1; find_run(); lst_i = lst_top = 0; find_draw(); return 1; }

// ---- the weather alert: a full screen, a chime every 3 s, any key ends it ----
static uint32_t wxa_chime;
static void wxalert_draw(void)
{
	gfx_clear(C_BG);
	gfx_round(CARD_X, 40, CARD_W, 210, 18, C_ORANGE, C_BG);
	gfx_icon(SAFE_W / 2 - 15, 56, icons[IC_WEATHER], ICON_SIZE, C_WHITE, C_ORANGE);
	gfx_text_c(&f_big, SAFE_W / 2, 100, "WEATHER", C_WHITE, C_ORANGE);
	gfx_text_c(&f_big, SAFE_W / 2, 134, "ALERT", C_WHITE, C_ORANGE);
	char t[24], *p = put_s(t, "NOAA "); p = put_freq(p, radio_wx_alert_hz(), 3);
	gfx_text_c(&f_small, SAFE_W / 2, 178, t, C_WHITE, C_ORANGE);
	gfx_text_c(&f_small, SAFE_W / 2, 204, "1050 Hz alert tone heard", C_WHITE, C_ORANGE);
	gfx_text_c(&f_tiny, SAFE_W / 2, 270, "Listening now. Any key: back", C_DIM, C_BG);
}
static void wxalert_tick(uint32_t ms)
{
	static int was;
	int on = radio_wx_alert();
	if (on && !was) { backlight(1); screen = S_APP; app_id = A_WXALERT; wxalert_draw(); wxa_chime = 3000; }
	was = on;
	if (on && (wxa_chime += ms) >= 3000) { wxa_chime = 0; beep_tone(1050, 300); beep_tone(0, 100); beep_tone(1050, 300); beep_done(); }
}

// ---- the sleep timer: the radio turns itself off after the time set (main.c asks ui_sleep_due) ----
static uint32_t sleep_ms, sleep_left_ms;
static void sleep11_set(int v) { static const uint32_t m[] = { 0, 15, 30, 60, 120 }; sleep_left_ms = m[v % 5] * 60000u; sleep_ms = 0; if (v && !restoring) toast("Sleep timer on"); }
static void sleep11_tick(uint32_t ms)
{
	if (!sleep_left_ms) return;
	uint32_t was = sleep_left_ms;
	sleep_left_ms = sleep_left_ms > ms ? sleep_left_ms - ms : 1;
	if (was > 60000 && sleep_left_ms <= 60000) toast("Sleep: off in 1 minute");
}
int ui_sleep_due(void) { return sleep_left_ms == 1; }

// ---- the satellite pass alarm: a chime and a note this long before a marked pass begins ----
// A pass is marked on the Passes page (5-8), or its satellite for every pass (9); Settings > Pass alarm is how long before.
static int alarm_n;			// how many alarms have sounded (the web test reads it)
int ui_alarm_count(void) { return alarm_n; }
static void pass_alarm_tick(uint32_t ms)
{
	static uint32_t t;
	if (!settings[SET_SATALARM].v || !sat_ready() || (t += ms) < 200) return;
	t = 0;
	if (!(screen == S_APP && app_id == A_SAT)) sats_step(jd_now(), obs_lat(), obs_lon(), 1);
	double now = jd_now(), now_s = (now - 2440587.5) * 86400.0;
	uint32_t lead_s = settings[SET_SATALARM].v == 1 ? 300 : 600;
	for (int i = 0; i < NSATS; i++)
		for (int k = 0; k < SAT_NP && plist[i][k].set_jd; k++) {
			const pass_t *ps = &plist[i][k];
			uint32_t nr = sat_norad(i), aos = pass_aos(ps);
			if (ps->max_el < 10.0 && !satalert_marked(&sat_al, nr, aos)) continue;	// a low pass of an every-pass satellite is skipped
			if (!satalert_due(&sat_al, now_s, lead_s, nr, aos)) continue;
			char t2[32], *p = put_s(t2, satdefs[i].name); p = put_s(p, " pass in "); put_u(p, (uint32_t)((ps->rise_jd - now) * 1440.0 + 0.5), 1, ' '); p = t2 + strlen(t2); put_s(p, " min");
			alarm_n++; backlight(1); toast(t2); beep_tone(880, 120); beep_tone(0, 60); beep_tone(1175, 160); beep_done();
			return;
		}
}

// ---- Tools > GPS track ----
static uint32_t tr_clear_ms = 999999;
static void trackapp_draw(void)
{
	char t[40], *p;
	app_title("GPS track");
	gfx_round(CARD_X, 56, CARD_W, 150, 14, C_CARD, C_BG);
	uint32_t ev = track_every();
	p = put_s(t, ev ? "Logging every " : "Not logging");
	if (ev) { if (ev >= 60) { p = put_u(p, ev / 60, 1, ' '); put_s(p, " min"); } else { p = put_u(p, ev, 1, ' '); put_s(p, " s"); } }
	gfx_text(&f_small, 16, 66, t, ev ? C_GREEN : C_DIM, C_CARD);
	p = put_u(t, track_points(), 1, ' '); put_s(p, " points saved");
	gfx_text(&f_med, 16, 96, t, C_TEXT, C_CARD);
	gfx_text(&f_small, 16, 130, gps.fix ? "GPS: fix" : "GPS: no fix yet", gps.fix ? C_GREEN : C_ORANGE, C_CARD);
	gfx_text(&f_tiny, 16, 160, "GPX file: on the cable, at", C_DIM, C_CARD);
	gfx_text(&f_tiny, 16, 178, "wavexradio.com/dm32 > Track", C_DIM, C_CARD);
	gfx_text_c(&f_tiny, SAFE_W / 2, 262, "OK: start / stop   * twice: clear", C_DIM, C_BG);
	gfx_text_c(&f_tiny, SAFE_W / 2, 278, "Settings > Scan & more: how often", C_DIM, C_BG);
}
static void trackapp_key(int k)
{
	if (k == K_OK) { settings[SET_TRACK].v = track_every() ? 0 : (settings[SET_TRACK].v ? settings[SET_TRACK].v : 2); if (!track_every() && !settings[SET_TRACK].v) settings[SET_TRACK].v = 2; settings_apply(SET_TRACK); trackapp_draw(); return; }
	if (k == K_STAR) { if (tr_clear_ms < 2000) { track_clear(); toast("Track cleared"); trackapp_draw(); tr_clear_ms = 999999; } else { tr_clear_ms = 0; toast("Press * again to clear"); } }
}

// ---- Tools > Freq counter (experimental): the receiver chip's own counter finds a strong nearby transmitter ----
static uint32_t fc_last, fc_same;
static void fcount_draw(int full)
{
	char t[32], *p;
	if (full) { app_title("Freq counter"); gfx_text_c(&f_tiny, SAFE_W / 2, 262, "Key up a radio close to this one", C_DIM, C_BG); gfx_text_c(&f_tiny, SAFE_W / 2, 278, "Experimental: OK tunes to it", C_DIM, C_BG); }
	gfx_round(CARD_X, 70, CARD_W, 120, 14, C_CARD, C_BG);
	uint32_t raw0d = 0, raw0e = 0; int v = rf_counter_read(&raw0d, &raw0e);
	if (v > 0 && (uint32_t)v == fc_last) fc_same++; else fc_same = 0;
	if (v > 0) fc_last = (uint32_t)v;
	if (fc_last) { p = put_freq(t, fc_last * 10u, 4); put_s(p, " MHz"); } else put_s(t, "Listening...");
	gfx_text_c(&f_big, SAFE_W / 2, 100, t, fc_same >= 2 ? C_GREEN : C_DIM, C_CARD);
	p = put_s(t, "0D "); for (int i = 12; i >= 0; i -= 4) *p++ = "0123456789ABCDEF"[(raw0d >> i) & 15];
	p = put_s(p, "  0E "); for (int i = 12; i >= 0; i -= 4) *p++ = "0123456789ABCDEF"[(raw0e >> i) & 15]; *p = 0;
	gfx_text_c(&f_tiny, SAFE_W / 2, 160, t, C_DIM, C_CARD);
}

// ---- Tools > VOR ident: tune a VOR (108-118 MHz) on the home screen; its Morse identifier, decoded ----
static uint32_t vor_seq;
static void vor_draw(int full)
{
	char t[40], *p;
	if (full) { app_title("VOR ident"); vor_seq = 0xFFFFFFFF; gfx_text_c(&f_tiny, SAFE_W / 2, 246, "Tune 108.00-117.95 MHz on home", C_DIM, C_BG);
		gfx_text_c(&f_tiny, SAFE_W / 2, 262, "The station's 3-letter Morse ID", C_DIM, C_BG); gfx_text_c(&f_tiny, SAFE_W / 2, 278, "shows here (the radial needs gear", C_DIM, C_BG); gfx_text_c(&f_tiny, SAFE_W / 2, 294, "this radio's audio can't sample)", C_DIM, C_BG); }
	if (!full && an_heard.seq == vor_seq) return;
	vor_seq = an_heard.seq;
	gfx_round(CARD_X, 56, CARD_W, 170, 14, C_CARD, C_BG);
	p = put_freq(t, rv.hz, 3); put_s(p, " MHz");
	int in = rv.hz >= 108000000 && rv.hz < 118000000;
	gfx_text(&f_med, 16, 66, t, in ? C_TEXT : C_ORANGE, C_CARD);
	gfx_text(&f_small, 16, 96, in ? (rv.rx ? "Signal" : "No signal") : "Not a VOR frequency", in && rv.rx ? C_GREEN : C_DIM, C_CARD);
	gfx_text(&f_tiny, 16, 126, "IDENT HEARD", C_DIM, C_CARD);
	int n = (int)strlen(an_heard.cw); const char *s = n > 14 ? an_heard.cw + n - 14 : an_heard.cw;
	gfx_text(&f_big, 16, 146, s[0] ? s : "-", C_CYAN, C_CARD);
}

// ---- 1.1: typing a custom repeater offset (kHz, # for + / -) or a custom DMR talk group, from Settings ----
static int ne_kind; static uint32_t ne_val; static int ne_neg;
static void nument_draw(void)
{
	char t[32], *p;
	app_title(ne_kind == 1 ? "Custom offset" : "Talk group");
	gfx_round(CARD_X, 70, CARD_W, 110, 14, C_CARD, C_BG);
	p = t;
	if (ne_kind == 1) { *p++ = ne_neg ? '-' : '+'; p = put_u(p, ne_val / 1000, 1, ' '); *p++ = '.'; p = put_u(p, ne_val % 1000, 3, '0'); put_s(p, " MHz"); }
	else { if (ne_val) put_u(p, ne_val, 1, ' '); else put_s(p, "_"); }
	gfx_text_c(&f_big, SAFE_W / 2, 104, t, C_TEXT, C_CARD);
	gfx_text_c(&f_tiny, SAFE_W / 2, 150, ne_kind == 1 ? "Type kHz: 7600 = 7.6 MHz" : "Any DMR talk group number", C_DIM, C_CARD);
	gfx_text_c(&f_tiny, SAFE_W / 2, 262, ne_kind == 1 ? "#: + / -   OK: save   Back: delete" : "OK: save   Back: delete", C_DIM, C_BG);
}
static void nument_open(int kind)
{
	ne_kind = kind;
	if (kind == 1) { int32_t o = custom_offs(); ne_neg = o < 0; ne_val = (uint32_t)(o < 0 ? -o : o) / 1000; }
	else ne_val = custom_tg();
	screen = S_APP; app_id = A_NUMENT; nument_draw();
}
static void nument_key(int k)
{
	if (k >= K_0 && k <= K_9) { uint32_t m = ne_kind == 1 ? 99999 : 16777215; uint32_t v = ne_val * 10 + (uint32_t)(k - K_0); if (v <= m) ne_val = v; nument_draw(); return; }
	if (k == K_HASH && ne_kind == 1) { ne_neg = !ne_neg; nument_draw(); return; }
	if (k == K_BACK && ne_val) { ne_val /= 10; nument_draw(); return; }
	if (k == K_OK || k == K_BACK) {
		if (k == K_OK) {
			if (ne_kind == 1) { int32_t o = (int32_t)ne_val * 1000 * (ne_neg ? -1 : 1); memcpy(&saved.x[126], &o, 4); settings_dirty(); settings_apply(SET_OFFS); nument_want = 0; toast("Offset saved"); }
			else if (ne_val) { memcpy(&saved.x[130], &ne_val, 4); settings_dirty(); settings_apply(SET_TG); nument_want = 0; toast("Talk group saved"); }
		}
		screen = S_SETTINGS; settings_draw();
	}
}
