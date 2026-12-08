// The radio's own list of satellites: element sets added, replaced and removed on the radio (they are written to the
// flash sector the website's list uses), how old they are, and the alerts that need a catalog number.
// (The element-set checks and the list's sector format are tested on the host by tests/satset_test.c.)
// Pixels: elements_golden.json (UPDATE=1 rewrites it).
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { radio, region, png } from './harness.mjs';

const SAT = 200 + 8;
const goldenPath = new URL('./elements_golden.json', import.meta.url);
const golden = fs.existsSync(goldenPath) ? JSON.parse(fs.readFileSync(goldenPath, 'utf8')) : {};
const out = new URL('../../build/web-test/', import.meta.url);
fs.mkdirSync(out, { recursive: true });
function look(r, name, y0 = 50, y1 = 270) {
	const h = region(r.fb(), y0, y1);
	fs.writeFileSync(new URL(`elements_${name.replaceAll(' ', '_')}.png`, out), png(r.fb()));
	if (process.env.UPDATE) { golden[name] = h; fs.writeFileSync(goldenPath, JSON.stringify(golden, null, 1) + '\n'); return h; }
	assert.equal(h, golden[name], `the screen changed (${name}); see build/web-test/ (UPDATE=1 if intended)`);
	return h;
}
const jd = (y, mo, d, h, mi, s = 0) => {
	if (mo <= 2) { y--; mo += 12; }
	const a = Math.floor(y / 100), b = 2 - a + Math.floor(a / 4);
	return Math.floor(365.25 * (y + 4716)) + Math.floor(30.6001 * (mo + 1)) + d + b - 1524.5 + (h + (mi + s / 60) / 60) / 24;
};
// an element line with its check digit made right
const withCheck = (l) => l.slice(0, 68) + (([...l.slice(0, 68)].reduce((s, c) => s + (/\d/.test(c) ? +c : c === '-' ? 1 : 0), 0)) % 10);
const L1 = '1 25544U 98067A   26339.00491399  .00008056  00000-0  15037-3 0  9996';
const L2 = '2 25544  51.6302 174.7198 0007324  96.2338 263.9486 15.49722988598233';
const sat = (norad, epoch = '26339.00491399') => [
	withCheck(`1 ${String(norad).padStart(5, '0')}U 98067A   ${epoch}  .00008056  00000-0  15037-3 0  9990`),
	withCheck(`2 ${String(norad).padStart(5, '0')}  51.6302 174.7198 0007324  96.2338 263.9486 15.49722988598233`)];
function put(r, name, [l1, l2], down = 145900000, up = 145850000, tone = 670, note = 'mine') {
	const b = new TextEncoder().encode([name, l1, l2, note].join('|') + '\0');
	new Uint8Array(r.x.memory.buffer, r.x.tlebuf(), 256).set(b);
	return r.x.sat_put(down, up, tone);
}

test('a satellite added on the radio joins the list; the same number and name replaces it', async () => {
	const r = await radio();
	const n0 = r.x.sat_n();
	assert.equal(n0, 8, 'the built-in list to start with');
	assert.equal(put(r, 'TEST-1', sat(99001), 145900000), 1);
	assert.equal(r.x.sat_n(), n0 + 1);
	assert.equal(r.x.sats_from_web(), 1, 'it is the radio\'s own list now, kept in the flash');
	assert.equal(put(r, 'TEST-1', sat(99001), 145925000), 1);
	assert.equal(r.x.sat_n(), n0 + 1, 'replaced, not added again');
	assert.equal(put(r, 'TEST-1 rptr', sat(99001), 437000000), 1, 'the same orbit under another name is a satellite of its own');
	assert.equal(r.x.sat_n(), n0 + 2);
	assert.equal(r.x.sat_down(n0), 145925000, 'with the new frequency');
	assert.equal(r.x.sat_down(0) > 0, true, 'the ones that were there stay');
});

test('an element set with a wrong check digit, or two lines that do not belong together, is refused', async () => {
	const r = await radio();
	const [a, b] = sat(99002);
	const x = a.slice(0, 30) + (a[30] === '1' ? '2' : '1') + a.slice(31);
	assert.equal(put(r, 'BAD', [x, b]), 0, 'a digit changed');
	assert.equal(put(r, 'BAD', [a, sat(99003)[1]]), 0, 'two satellites');
	assert.equal(put(r, 'BAD', [b, a]), 0, 'the lines the wrong way round');
	assert.equal(put(r, 'BAD', [a.slice(0, 60), b]), 0, 'cut short');
	assert.equal(r.x.sat_n(), 8);
	assert.equal(r.x.sats_from_web(), 0, 'and nothing was written');
});

test('the radio holds ten satellites, and says no to an eleventh', async () => {
	const r = await radio();
	assert.equal(put(r, 'A', sat(99010)), 1); assert.equal(put(r, 'B', sat(99011)), 1);
	assert.equal(r.x.sat_n(), 10);
	assert.equal(put(r, 'C', sat(99012)), 0);
	assert.equal(r.x.sat_n(), 10);
	assert.equal(put(r, 'A', sat(99010), 145999000), 1, 'one it has is still updated');
});

test('a satellite can be removed, and removing them all brings the built-in list back', async () => {
	const r = await radio();
	const first = r.x.sat_down(0), second = r.x.sat_down(1);
	assert.equal(r.x.sat_del(0), 1);
	assert.equal(r.x.sat_n(), 7);
	assert.equal(r.x.sat_down(0), second, 'the others close up');
	assert.equal(r.x.sat_del(99), 0); assert.equal(r.x.sat_del(-1), 0);
	assert.equal(r.x.sat_n(), 7);
	for (let i = 0; i < 7; i++) assert.equal(r.x.sat_del(0), 1);
	assert.equal(r.x.sat_n(), 8, 'an empty list is the built-in one');
	assert.equal(r.x.sat_down(0), first);
});

test('P1 in the list removes the satellite, but only when pressed twice on it', async () => {
	const r = await radio();
	r.x.gps_at(2026, 12, 6, 16, 30, 0); r.tick(1200);
	r.x.open(SAT); r.tick(2000);
	r.keys('P1'); r.tick(100);
	assert.equal(r.x.sat_n(), 8, 'once: only asks');
	r.keys('DOWN'); r.keys('P1'); r.tick(100);
	assert.equal(r.x.sat_n(), 8, 'Down in between: asks again, on the other one');
	const was = r.x.sat_down(1);
	r.keys('P1'); r.tick(300);
	assert.equal(r.x.sat_n(), 7, 'twice on the same: removed');
	assert.notEqual(r.x.sat_down(1), was, 'the second satellite went');
	look(r, 'list after removing');
});

test('the Track page says how old the elements are, and the app warns when they pass two weeks', async () => {
	const r = await radio();
	r.x.gps_at(2026, 12, 6, 16, 30, 0); r.tick(1200);
	assert.ok(Math.abs(r.x.sat_age(0, jd(2026, 12, 6, 16, 30)) - 1.69) < 0.02, 'the ISS elements are from 5 December');
	r.x.open(SAT); r.tick(2000);
	r.keys('OK'); r.tick(500);
	look(r, 'track fresh');
	const q = await radio();
	q.x.gps_at(2026, 12, 26, 12, 0, 0); q.tick(1200);		// three weeks on
	q.x.open(SAT); q.tick(1000);
	look(q, 'list stale warning');
	q.tick(4000); q.keys('OK'); q.tick(500);
	look(q, 'track stale');
});

test('pass alerts still work for a satellite in the radio\'s own list (its element lines are no longer kept)', async () => {
	const r = await radio();
	const ALARM = fs.readFileSync(new URL('../../src/ui.c', import.meta.url), 'utf8').match(/enum \{ SET_MODE,[^}]*\}/s)[0].replace(/enum \{|\}/g, '').split(',').map((s) => s.trim()).indexOf('SET_SATALARM');
	assert.equal(put(r, 'ISS', [L1, L2], 145800000, 145800000, 0), 1);
	r.x.gps_at(2026, 12, 6, 16, 30, 15); r.tick(1200);
	r.x.open(SAT); r.tick(40000);
	r.setting(ALARM, 1);
	r.keys('OK'); r.tick(300); r.keys('3'); r.tick(500); r.keys('5'); r.tick(300);
	for (let i = 0; i < 5 * 60; i++) r.tick(1000);
	assert.equal(r.x.alarms(), 1);
});

test('each satellite has its own element age', async () => {
	const r = await radio();
	assert.equal(put(r, 'OLD', sat(99020, '26320.50000000')), 1);
	assert.ok(Math.abs(r.x.sat_age(8, jd(2026, 12, 6, 16, 30)) - 20.19) < 0.02, 'epoch 16 November 12:00');
	assert.ok(Math.abs(r.x.sat_age(0, jd(2026, 12, 6, 16, 30)) - 1.69) < 0.02, 'and the ISS 5 December');
});
