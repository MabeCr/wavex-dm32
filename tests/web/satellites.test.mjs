// The satellite app: the clock and the place (GPS, else typed), the next passes, and the Track / Sky / Passes pages.
// (The orbit and pass maths are checked on the host by tests/sat_test.c, against a brute-force search.)
// Pixels are compared with sat_golden.json; UPDATE=1 node --test tests/web/satellites.test.mjs rewrites it after an
// intended change, and the PNGs land in build/web-test/.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { radio, region, png } from './harness.mjs';

const SAT = 200 + 8;			// the app number of Satellites (ui.c: A_SAT)
const goldenPath = new URL('./sat_golden.json', import.meta.url);
const golden = fs.existsSync(goldenPath) ? JSON.parse(fs.readFileSync(goldenPath, 'utf8')) : {};
const out = new URL('../../build/web-test/', import.meta.url);
fs.mkdirSync(out, { recursive: true });
function look(r, name, y0 = 50, y1 = 270) {
	const h = region(r.fb(), y0, y1);
	fs.writeFileSync(new URL(`sat_${name.replaceAll(' ', '_')}.png`, out), png(r.fb()));
	if (process.env.UPDATE) { golden[name] = h; fs.writeFileSync(goldenPath, JSON.stringify(golden, null, 1) + '\n'); return h; }
	assert.equal(h, golden[name], `the screen changed (${name}); see build/web-test/ (UPDATE=1 if intended)`);
	return h;
}
const jd = (y, mo, d, h, mi, s = 0) => {		// Julian date of a UTC time
	if (mo <= 2) { y--; mo += 12; }
	const a = Math.floor(y / 100), b = 2 - a + Math.floor(a / 4);
	return Math.floor(365.25 * (y + 4716)) + Math.floor(30.6001 * (mo + 1)) + d + b - 1524.5 + (h + (mi + s / 60) / 60) / 24;
};
// New York, 6 December 2026 at the given UTC time, from the GPS. (Passes of the ISS over it: 16:39, 18:17, 19:53, 21:31 UTC)
async function sat(h, mi, s = 0) {
	const r = await radio();
	r.x.gps_at(2026, 12, 6, h, mi, s); r.tick(1200);
	r.x.open(SAT); r.tick(40000);
	return r;
}

test('before there is a time and a place, the list says so', async () => {
	const r = await radio();
	r.x.open(SAT); r.tick(2000);
	assert.equal(r.x.sat_src(), 0);
	assert.equal(r.x.sat_pass(0, 0, 3), 0, 'no search started');
});

test('the next four passes of each satellite are found, soonest first, and agree with the host search', async () => {
	const r = await sat(16, 30, 15);
	for (let i = 0; i < 4; i++) assert.ok(r.x.sat_pass(0, i, 0) > 0, `pass ${i} of the ISS found`);
	assert.equal(r.x.sat_pass(0, 0, 3), 2);
	const near = (a, b, min) => Math.abs(a - b) * 1440 <= min;
	assert.ok(near(r.x.sat_pass(0, 0, 0), jd(2026, 12, 6, 16, 39), 3), 'first rise about 16:39 UTC');
	assert.ok(near(r.x.sat_pass(0, 2, 0), jd(2026, 12, 6, 19, 53), 3), 'third rise about 19:53 UTC');
	assert.ok(Math.abs(r.x.sat_pass(0, 2, 2) - 78) < 1.5, 'the third pass peaks near 78 degrees');
	for (let i = 1; i < 4; i++) assert.ok(r.x.sat_pass(0, i, 0) > r.x.sat_pass(0, i - 1, 1), 'in order, none overlapping');
});

test('a time and a place typed in work without a GPS; the GPS then takes over both', async () => {
	const r = await radio();
	r.x.sat_time(2026, 12, 6, 16, 30, 0); r.x.sat_place(4071280, -7400600);
	assert.equal(r.x.sat_src(), 1 | 2 << 4, 'counted clock, typed place');
	r.x.open(SAT); r.tick(40000);
	assert.ok(r.x.sat_pass(0, 0, 0) > 0, 'passes are worked out');
	const typed = r.x.sat_pass(0, 0, 0);
	assert.ok(Math.abs(r.x.sat_jd() - jd(2026, 12, 6, 16, 30, 40)) * 86400 < 2, 'and the clock counts on');
	r.x.gps_at(2026, 12, 6, 16, 35, 0); r.tick(1200);
	assert.equal(r.x.sat_src(), 2 | 1 << 4, 'the GPS: clock and place');
	assert.ok(Math.abs(r.x.sat_jd() - jd(2026, 12, 6, 16, 35, 1)) * 86400 < 3, 'and the clock is the GPS one now');
	assert.ok(typed > 0);
});

test('the clock keeps counting between GPS times, and the GPS puts it right', async () => {
	const r = await radio();
	r.x.gps_at(2026, 12, 6, 12, 0, 0); r.tick(1200);
	r.tick(30000);					// no new GPS sentence for half a minute
	assert.equal(r.x.sat_src() & 15, 1, 'counted');
	assert.ok(Math.abs(r.x.sat_jd() - jd(2026, 12, 6, 12, 0, 31.2)) * 86400 < 2, 'about 31 s on');
	r.x.gps_at(2026, 12, 6, 12, 5, 0); r.tick(100);
	assert.equal(r.x.sat_src() & 15, 2);
	assert.ok(Math.abs(r.x.sat_jd() - jd(2026, 12, 6, 12, 5, 0.1)) * 86400 < 1, 'put right by the GPS');
});

test('the pages: Track, Sky, Passes and Chart, by Up / Down and by 1 2 3 4', async () => {
	const r = await sat(19, 56);
	r.keys('OK');
	const dots = () => region(r.fb(), 254, 264);		// which of the four page dots is lit
	const pages = [];
	pages.push(look(r, 'track page')); const d0 = dots();
	r.keys('DOWN'); r.tick(500); pages.push(look(r, 'sky page up now')); const d1 = dots();
	r.keys('DOWN'); r.tick(500); pages.push(look(r, 'passes page')); const d2 = dots();
	r.keys('DOWN'); r.tick(500); pages.push(look(r, 'chart page')); const d3 = dots();
	assert.equal(new Set(pages).size, 4, 'four different pages');
	assert.equal(new Set([d0, d1, d2, d3]).size, 4, 'with a dot for each');
	r.keys('DOWN'); r.tick(500); assert.equal(dots(), d0, 'Down from the last wraps to the first');
	r.keys('UP'); r.tick(500); assert.equal(dots(), d3, 'Up goes back, round the other way');
	r.keys('2'); r.tick(500); assert.equal(dots(), d1, '2 is the sky');
	r.keys('3'); r.tick(500); assert.equal(dots(), d2, '3 is the passes');
	r.keys('4'); r.tick(500); assert.equal(dots(), d3, '4 is the chart');
	r.keys('1'); r.tick(500); assert.equal(dots(), d0, '1 is the track');
	r.keys('2'); r.tick(500);
	assert.notEqual(region(r.fb(), 54, 250), pages[1], 'the sky has moved on from when it was first looked at');
});

test('the sky plot follows the satellite while it is up', async () => {
	const r = await sat(19, 56);
	r.keys('OK', 'DOWN'); r.tick(500);
	const a = region(r.fb(), 50, 270);
	r.tick(60000);
	assert.notEqual(region(r.fb(), 50, 270), a, 'a minute later the dot has moved');
});

test('a pass that is not up yet: the plot shows its path and the rise', async () => {
	const r = await sat(16, 30, 15);
	r.keys('OK', 'DOWN'); r.tick(500);
	look(r, 'sky page waiting');
});

// ---- following the Doppler: the receiver moves quietly (no full retune: the audio, squelch and tone are left alone) ----
const RPTR = 1;				// "ISS rptr", 437.800 MHz down
async function follow() {
	const r = await sat(19, 53, 30);		// the third ISS pass is just beginning
	r.keys('DOWN');				// the second row
	r.keys('OK');				// its screen
	return r;
}
test('OK tunes the radio to the satellite, and it follows the Doppler without a full retune', async () => {
	const r = await follow();
	const idle = r.x.hz();
	r.keys('OK'); r.tick(500);
	const full = r.x.tunes(0), quick = r.x.tunes(1);
	assert.ok(Math.abs(r.x.hz() - r.x.sat_want(RPTR, 0)) < 600, 'on the corrected frequency at once');
	assert.notEqual(r.x.hz(), idle);
	let worst = 0;
	for (let s = 0; s < 360; s++) { r.tick(1000); worst = Math.max(worst, Math.abs(r.x.hz() - r.x.sat_want(RPTR, 0))); }
	assert.ok(worst < 1000, `never more than 1 kHz behind (worst ${worst} Hz)`);
	assert.equal(r.x.tunes(0), full, 'no full retune after the first');
	const n = r.x.tunes(1) - quick;
	assert.ok(n > 15 && n <= 120, `quiet retunes: ${n}`);
});
test('it goes on following when the screen is left', async () => {
	const r = await follow();
	r.keys('OK'); r.tick(500);
	r.keys('BACK', 'BACK', 'BACK'); r.tick(500);
	const was = r.x.hz(); const q = r.x.tunes(1);
	r.tick(300000);
	assert.notEqual(r.x.hz(), was, 'the frequency moved with the satellite');
	assert.ok(Math.abs(r.x.hz() - r.x.sat_want(RPTR, 0)) < 1000);
	assert.ok(r.x.tunes(1) > q);
});
test('turning the dial stops it', async () => {
	const r = await follow();
	r.keys('OK'); r.tick(500);
	r.keys('BACK', 'BACK', 'BACK'); r.tick(300);
	for (const k of ['1', '4', '6', '5', '2', '0', 'OK']) r.keys(k);
	r.tick(2000);
	assert.ok(Math.abs(r.x.hz() - 146520000) < 20000, `the typed frequency is on (${r.x.hz()})`);
	const keyed = () => { r.x.ptt(1); r.tick(300); const t = r.x.hz(); r.x.ptt(0); r.tick(300); return t; };
	const q = r.x.tunes(1), hz = r.x.hz(), txhz = keyed();
	r.tick(60000);
	assert.equal(r.x.hz(), hz, 'and it stays there');
	assert.equal(keyed(), txhz, 'its transmit frequency is left as it was, not moved on with the satellite');
	assert.equal(r.x.tunes(1), q);
});

// ---- typing a place and a time ----
const type = (r, ...ks) => r.keys(...ks);
test('a grid square is typed with the phone-style keys and saved as the place', async () => {
	const r = await radio();
	r.x.open(SAT); r.tick(100);
	r.keys('STAR');
	// F N 2 0: 3 = D E F (three presses), 6 = M N O (two), then the digit 2 is the fourth press of 2 (A B C 2); a pause between keys
	r.keys('3', '3', '3'); r.tick(1300);
	r.keys('6', '6'); r.tick(1300);
	r.keys('2', '2', '2', '2'); r.tick(1300);
	r.keys('0'); r.tick(100);
	look(r, 'place typed grid');
	r.keys('OK');
	assert.equal(r.x.sat_src() >> 4, 2, 'the typed place is the place now');
	r.x.sat_time(2026, 12, 6, 16, 30, 0); r.tick(40000);
	assert.ok(r.x.sat_pass(0, 0, 0) > 0);
});
test('a latitude and longitude are typed as digits', async () => {
	const r = await radio();
	r.x.open(SAT); r.tick(100);
	r.keys('STAR', 'P2');
	for (const k of ['4', '0', 'STAR', '7', '1', '2', '8']) r.keys(k);
	r.keys('DOWN');
	for (const k of ['HASH', '7', '4', 'STAR', '0', '0', '6']) r.keys(k);
	look(r, 'place typed latlon');
	r.keys('OK');
	assert.equal(r.x.sat_src() >> 4, 2);
	r.x.sat_time(2026, 12, 6, 16, 30, 0); r.tick(40000);
	assert.ok(r.x.sat_pass(0, 0, 0) > 0, 'passes are worked out for it');
	assert.ok(Math.abs(r.x.sat_pass(0, 0, 0) - jd(2026, 12, 6, 16, 39)) * 1440 < 3, 'the same ones as for New York');
});
test('a place that makes no sense is refused, and Back leaves without saving', async () => {
	const r = await radio();
	r.x.open(SAT); r.tick(100);
	r.keys('STAR', 'P2', '9', '5', 'DOWN', '2', '0', '0', 'OK');
	assert.equal(r.x.sat_src() >> 4, 0, '95 degrees north is not a place');
	r.keys('BACK', 'BACK', 'BACK', 'BACK', 'BACK', 'BACK', 'BACK', 'BACK');
	assert.equal(r.x.sat_src() >> 4, 0);
});
test('a typed time starts the counted clock; P1 forgets a typed place', async () => {
	const r = await radio();
	r.x.open(SAT); r.tick(100);
	r.keys('HASH');
	for (const k of ['2', '0', '2', '6', '1', '2', '0', '6', '1', '6', '3', '0']) r.keys(k);
	look(r, 'time typed');
	r.keys('OK');
	assert.equal(r.x.sat_src() & 15, 1);
	assert.ok(Math.abs(r.x.sat_jd() - jd(2026, 12, 6, 16, 30, 0)) * 86400 < 2);
	r.keys('HASH', '1', '2', 'OK');
	assert.ok(Math.abs(r.x.sat_jd() - jd(2026, 12, 6, 16, 30, 0)) * 86400 < 2, 'a short entry is refused: the clock is as it was');
	r.x.sat_place(4071280, -7400600);
	assert.equal(r.x.sat_src() >> 4, 2);
	r.keys('BACK', 'BACK', 'BACK', 'STAR', 'P1');
	assert.equal(r.x.sat_src() >> 4, 0, 'forgotten');
});

test('the status bar clock follows the counted clock when the GPS has not given a time', async () => {
	const gps = await radio();
	gps.x.gps_at(2026, 12, 6, 16, 30, 0); gps.tick(1200);
	const typed = await radio();
	const none = region(typed.fb(), 0, 22, 0, 120);
	typed.x.sat_time(2026, 12, 6, 16, 29, 50); typed.tick(1200);
	const TIME = [0, 22, 0, 120];				// the clock, left of the GPS and battery icons
	assert.notEqual(region(typed.fb(), ...TIME), none, 'a clock where there was "--:--"');
	typed.tick(10000);
	assert.equal(region(typed.fb(), ...TIME), region(gps.fb(), ...TIME), 'the same local time as the GPS gives (16:30 UTC)');
	typed.tick(60000);
	assert.notEqual(region(typed.fb(), ...TIME), region(gps.fb(), ...TIME), 'and it counts on');
});

// ---- the signal over the pass ----
test('while following, the signal is charted every 2 s; viewing alone charts nothing', async () => {
	const r = await follow();
	r.x.stations(1); r.x.station(0, 437800000, -80);
	r.tick(20000);
	assert.equal(r.x.sat_sig(0), 0, 'not following: no readings');
	r.keys('4'); r.tick(300);
	const empty = look(r, 'chart empty');
	r.keys('1', 'OK'); r.tick(180000);
	assert.ok(Math.abs(r.x.sat_sig(0) - 90) <= 3, `a reading every 2 s: ${r.x.sat_sig(0)}`);
	assert.ok(r.x.sat_sig(1) <= -80 && r.x.sat_sig(1) > -95, `the highest is the station's level: ${r.x.sat_sig(1)}`);
	assert.ok(r.x.sat_sig(2) <= r.x.sat_sig(1));
	r.keys('4'); r.tick(300);
	const chart = look(r, 'chart after 3 min');
	assert.notEqual(chart, empty);
	r.tick(120000);
	r.keys('4'); r.keys('4'); r.tick(300);					// off the page and back: the line goes on
	assert.ok(r.x.sat_sig(0) > 120);
});
test('a gap in the following leaves a gap in the chart', async () => {
	const r = await follow();
	r.x.stations(1); r.x.station(0, 437800000, -80);
	r.keys('OK'); r.tick(60000);
	const a = r.x.sat_sig(0);
	r.keys('BACK', 'BACK', 'BACK');
	for (const k of ['1', '4', '6', '5', '2', '0', 'OK']) r.keys(k);	// the dial is turned: following stops
	r.tick(60000);
	assert.equal(r.x.sat_sig(0), a, 'nothing read while not following');
});

test('the chart shows a gap where the radio was not following', async () => {
	const r = await follow();
	r.x.stations(1); r.x.station(0, 437800000, -80);
	r.keys('OK'); r.tick(60000);
	r.keys('BACK', 'BACK', 'BACK');
	for (const k of ['1', '4', '6', '5', '2', '0', 'OK']) r.keys(k);	// the dial is turned: following stops
	r.tick(60000);
	r.x.open(SAT); r.tick(100); r.keys('DOWN', 'OK', 'OK'); r.tick(60000);	// and starts again
	r.keys('4'); r.tick(300);
	const n = r.x.sat_sig(0);
	assert.ok(n > 40 && n < 80, `readings from the two stretches only: ${n}`);
	look(r, 'chart with a gap');
});

// ---- the satellite uplink tone, and arming SO-50 ----
async function so50() {
	const r = await sat(19, 53, 30);
	r.keys('DOWN', 'DOWN', 'OK');		// SO-50, the third row
	return r;
}
test('a satellite: no tone on the receiver, the uplink tone on the transmitter', async () => {
	const r = await so50();
	assert.equal(r.x.txtone(), 0);
	r.keys('OK'); r.tick(500);
	assert.equal(r.x.rxtone(), 0, 'the downlink carries no tone: nothing to decode');
	assert.equal(r.x.txtone(), 670, 'the uplink is sent with 67.0 Hz');
	r.keys('BACK', 'BACK', 'BACK');
	for (const k of ['1', '4', '6', '5', '2', '0', 'OK']) r.keys(k);	// the dial is turned: the satellite's tone goes
	r.tick(1000);
	assert.equal(r.x.txtone(), 0);
});
test('5 sends the arming carrier with 74.4 Hz for 2 s, then the contact tone is back', async () => {
	const r = await so50();
	r.keys('OK'); r.tick(500);
	assert.equal(r.x.tx(), 0);
	r.keys('5'); r.tick(300);
	assert.equal(r.x.tx(), 1, 'the carrier is on the air');
	assert.equal(r.x.airtone(), 744, 'with the arming tone');
	look(r, 'arming');
	r.tick(1000); assert.equal(r.x.tx(), 1, 'still on at 1.3 s');
	r.tick(1000); assert.equal(r.x.tx(), 0, 'off after 2 s');
	assert.equal(r.x.txtone(), 670, 'and contacts use 67.0 Hz again');
	r.tick(10000);
	look(r, 'armed');
	r.tick(600000);
	look(r, 'arming expired');
	r.keys('5'); r.tick(300);
	assert.equal(r.x.tx(), 1, 'arming again works');
});
test('5 does nothing before the radio is tuned, and a satellite that needs no arming says so', async () => {
	const r = await so50();
	r.keys('5'); r.tick(300);
	assert.equal(r.x.tx(), 0, 'not tuned: no carrier');
	look(r, 'arming needs tuning first', 0, 320);
	const iss = await sat(19, 53, 30);
	iss.keys('OK', 'OK'); iss.keys('5'); iss.tick(300);
	assert.equal(iss.x.tx(), 0, 'the ISS needs none');
	look(iss, 'arming not needed', 0, 320);
});
test('letting go of PTT during the carrier ends it, and the repeater is not counted as armed', async () => {
	const r = await so50();
	r.keys('OK'); r.tick(500); r.keys('5'); r.tick(300);
	assert.equal(r.x.tx(), 1);
	r.x.ptt(0); r.tick(500);
	assert.equal(r.x.tx(), 0, 'PTT let go: carrier ends');
	r.tick(5000);
	assert.equal(r.x.tx(), 0, 'and it is not keyed again');
	look(r, 'arming cut short');		// not armed: the repeater did not hear its 2 s
});

// ---- alerts: a chime a few minutes before a marked pass (the ISS rises 16:39, 18:17, 19:53, 21:31 UTC over New York) ----
import { K } from './harness.mjs';
const names = fs.readFileSync(new URL('../../src/ui.c', import.meta.url), 'utf8').match(/enum \{ SET_MODE,[^}]*\}/s)[0].replace(/enum \{|\}/g, '').split(',').map((s) => s.trim());
const ALARM = names.indexOf('SET_SATALARM');
const passesPage = (r) => { r.keys('OK'); r.tick(300); r.keys('3'); r.tick(500); };	// ISS, then its Passes page
const minutes = (r, m) => { for (let i = 0; i < m * 60; i++) r.tick(1000); };

test('with nothing marked there is no alarm, whatever Pass alarm says', async () => {
	const r = await sat(16, 30, 15);
	r.setting(ALARM, 1);
	minutes(r, 12);
	assert.equal(r.x.alarms(), 0, 'the 16:39 pass came and nothing chimed');
});

test('a marked pass chimes once, 5 or 10 minutes before it rises, and only that pass', async () => {
	const r = await sat(16, 30, 15);
	r.setting(ALARM, 1);
	passesPage(r);
	r.keys('5'); r.tick(300);				// the first pass
	minutes(r, 3); assert.equal(r.x.alarms(), 0, '16:34 is not here yet');
	minutes(r, 2); assert.equal(r.x.alarms(), 1, '5 minutes before 16:39');
	minutes(r, 10); assert.equal(r.x.alarms(), 1, 'once, and the unmarked pass at 18:17 stays quiet');
	const q = await sat(16, 30, 15);
	q.setting(ALARM, 2);
	passesPage(q); q.keys('5'); q.tick(300);
	minutes(q, 1); assert.equal(q.x.alarms(), 1, '10 minutes before is 16:29 and it is 16:31: due as soon as it is marked');
});

test('Pass alarm off keeps a marked pass quiet', async () => {
	const r = await sat(16, 30, 15);
	r.setting(ALARM, 0);
	passesPage(r); r.keys('5'); r.tick(300);
	minutes(r, 12);
	assert.equal(r.x.alarms(), 0);
});

test('9 marks the satellite for every pass; 9 again takes it off; a marked pass can be unmarked with its key', async () => {
	const r = await sat(16, 30, 15);
	r.setting(ALARM, 1);
	passesPage(r);
	r.keys('5'); r.tick(300); r.keys('5'); r.tick(300);	// marked and unmarked again
	r.keys('9'); r.tick(300);
	minutes(r, 6); assert.equal(r.x.alarms(), 1, '16:39');
	minutes(r, 100); assert.equal(r.x.alarms(), 2, '18:17 too, without being marked');
	r.keys('9'); r.tick(300);
	minutes(r, 96); assert.equal(r.x.alarms(), 2, 'off again: 19:53 is quiet');
});

test('the Passes page shows which passes will alert', async () => {
	const r = await sat(16, 30, 15);
	r.setting(ALARM, 1);
	passesPage(r);
	const plain = look(r, 'passes plain');
	r.keys('6'); r.tick(300);
	const one = look(r, 'passes second marked');
	assert.notEqual(one, plain);
	r.keys('6'); r.tick(300);
	assert.equal(look(r, 'passes plain'), plain, 'unmarked again');
	r.keys('9'); r.tick(300);
	const all = look(r, 'passes every pass');
	assert.notEqual(all, plain); assert.notEqual(all, one);
});

test('a low pass (under 10 degrees) of an every-pass satellite is skipped, unless that pass is marked itself', async () => {
	const r = await sat(16, 30, 15);
	r.setting(ALARM, 1);
	minutes(r, 3);
	let low = null;
	for (let i = 0; i < r.x.sat_n() && !low; i++) for (let k = 0; k < 4; k++) if (r.x.sat_pass(i, k, 3) === 2 && r.x.sat_pass(i, k, 0) > 0 && r.x.sat_pass(i, k, 2) < 10) { low = { i, k, rise: r.x.sat_pass(i, k, 0) }; break; }
	assert.ok(low, 'one of the satellites has a low pass in the next day and a half');
	r.keys('BACK'); r.tick(100); r.x.open(SAT); r.tick(300);
	for (let i = 0; i < low.i; i++) r.keys('DOWN');
	passesPage(r); r.keys('9'); r.tick(300);
	const at = low.rise - 4 / 1440;				// four minutes before it rises: inside the 5 minute lead
	let n = Math.floor(at + 0.5) , rest = (at + 0.5 - n) * 24, h = Math.floor(rest), mi = Math.floor((rest - h) * 60), s = Math.floor(((rest - h) * 60 - mi) * 60);
	// Julian date to calendar date
	let a = n + 32044, b = Math.floor((4 * a + 3) / 146097), c = a - Math.floor(146097 * b / 4), d = Math.floor((4 * c + 3) / 1461), e = c - Math.floor(1461 * d / 4), m = Math.floor((5 * e + 2) / 153);
	r.x.sat_time(100 * b + d - 4800 + Math.floor(m / 10), m + 3 - 12 * Math.floor(m / 10), e - Math.floor((153 * m + 2) / 5) + 1, h, mi, s);
	const before = r.x.alarms();
	minutes(r, 1);
	assert.equal(r.x.alarms(), before, 'a low pass: not even with the satellite on every pass');
	r.keys('5', '6', '7', '8'); r.tick(300);
	assert.equal(r.x.alarms() > before, true, 'marked on its own it chimes');
});
