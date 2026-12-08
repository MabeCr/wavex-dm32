// Element sets by sound: the Receive sound screen (0 in the Satellites list) hears a phone's AFSK at the microphone,
// puts the satellites in the radio's list by the rules (a satellite it has is updated if the epoch is later; new ones
// only while there is room), and saves when the screen is left. The frames and tones are checked against the shared
// vectors (tests/data/sat_sound_vectors.json) by tests/satsound_test.c and here by sound_sender.mjs.
// Pixels: sound_golden.json (UPDATE=1 rewrites it).
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { radio, region, png } from './harness.mjs';
import { build, audio } from './sound_sender.mjs';

const SAT = 200 + 8;
const goldenPath = new URL('./sound_golden.json', import.meta.url);
const golden = fs.existsSync(goldenPath) ? JSON.parse(fs.readFileSync(goldenPath, 'utf8')) : {};
const out = new URL('../../build/web-test/', import.meta.url);
fs.mkdirSync(out, { recursive: true });
function look(r, name, y0 = 30, y1 = 300) {
	const h = region(r.fb(), y0, y1);
	fs.writeFileSync(new URL(`sound_${name.replaceAll(' ', '_')}.png`, out), png(r.fb()));
	if (process.env.UPDATE) { golden[name] = h; fs.writeFileSync(goldenPath, JSON.stringify(golden, null, 1) + '\n'); return h; }
	assert.equal(h, golden[name], `the screen changed (${name}); see build/web-test/ (UPDATE=1 if intended)`);
	return h;
}
const jd = (y, mo, d, h, mi) => {
	if (mo <= 2) { y--; mo += 12; }
	const a = Math.floor(y / 100), b = 2 - a + Math.floor(a / 4);
	return Math.floor(365.25 * (y + 4716)) + Math.floor(30.6001 * (mo + 1)) + d + b - 1524.5 + (h + mi / 60) / 24;
};
const withCheck = (l) => l.slice(0, 68) + (([...l.slice(0, 68)].reduce((s, c) => s + (/\d/.test(c) ? +c : c === '-' ? 1 : 0), 0)) % 10);
const sat = (norad, epoch = '26339.00491399') => [
	withCheck(`1 ${String(norad).padStart(5, '0')}U 98067A   ${epoch}  .00008056  00000-0  15037-3 0  9990`),
	withCheck(`2 ${String(norad).padStart(5, '0')}  51.6302 174.7198 0007324  96.2338 263.9486 15.49722988598233`)];
const frame = (name, norad, o = {}) => { const [line1, line2] = sat(norad, o.epoch); return build({ id: 5, index: 0, count: 1, name, line1, line2, ...o }); };
const frames = (list, id = 5) => list.map(([name, norad, epoch], i) => { const [line1, line2] = sat(norad, epoch); return build({ id, index: i, count: list.length, name, line1, line2 }); });
// play samples at the microphone, a few hundredths of a second at a time as a phone speaker would
function play(r, samples) {
	const mem = new Int16Array(r.x.memory.buffer, r.x.micbuf(), 4096);
	for (let i = 0; i < samples.length; i += 80) {
		const n = Math.min(80, samples.length - i);
		mem.set(samples.subarray(i, i + n)); r.x.mic_feed(n); r.tick(10);
	}
	r.tick(300);
}
async function listening() {
	const r = await radio();
	r.x.gps_at(2026, 12, 6, 16, 30, 0); r.tick(1200);
	r.x.open(SAT); r.tick(2000);
	r.keys('0'); r.tick(200);
	return r;
}

test('0 in the list opens Receive sound, and a satellite played at the microphone is added when the screen is left', async () => {
	const r = await listening();
	look(r, 'waiting');
	assert.equal(r.x.sat_n(), 8);
	play(r, audio(frames([['TEST-1', 99001]]).concat(frames([['TEST-1', 99001]]))));
	look(r, 'heard one');
	r.keys('OK'); r.tick(300);
	assert.equal(r.x.sat_n(), 9, 'it joined the list');
	assert.equal(r.x.sats_from_web(), 1);
	look(r, 'list after');
});

test('a set played twice is counted once; a noisy line still gets through', async () => {
	const r = await listening();
	const f = frames([['AA', 99020], ['BB', 99021]]);
	play(r, audio([...f, ...f], { noise: 2500 }));
	r.keys('OK'); r.tick(300);
	assert.equal(r.x.sat_n(), 10);
});

test('a satellite the radio has is updated only by a later epoch; new ones stop when the list is full', async () => {
	const r = await listening();
	play(r, audio(frames([['A', 99030, '26339.00000000'], ['B', 99031]])));
	r.keys('OK'); r.tick(300);
	assert.equal(r.x.sat_n(), 10);
	const day340 = jd(2026, 12, 6, 0, 0);		// day 340.0 of 2026
	assert.ok(Math.abs(r.x.sat_age(8, day340) - 1.0) < 0.01, 'A: epoch 339.0');
	assert.ok(Math.abs(r.x.sat_age(9, day340) - 0.995) < 0.01, 'B: epoch 339.00491');
	r.keys('0'); r.tick(200);
	// A with the same epoch is kept (it is not a newer set); B with a later one is updated; C is new and there is no room
	play(r, audio(frames([['A', 99030, '26339.00000000'], ['B', 99031, '26340.00000000'], ['C', 99032]], 6)));
	look(r, 'full');
	r.keys('OK'); r.tick(300);
	assert.equal(r.x.sat_n(), 10, 'C did not fit');
	assert.ok(Math.abs(r.x.sat_age(8, day340) - 1.0) < 0.01, 'A kept its newer elements');
	assert.ok(Math.abs(r.x.sat_age(9, day340)) < 0.01, 'B took the later ones');
});

test('a frame with a wrong checksum is refused, and PTT stops listening and saves', async () => {
	const r = await listening();
	const good = frames([['OK1', 99040]])[0];
	const bad = Uint8Array.from(good); bad[6 + 3 + 68] = bad[6 + 3 + 68] === 0x30 ? 0x31 : 0x30;		// the check digit of line 1 is wrong
	play(r, audio([bad]));
	look(r, 'refused');
	r.keys('OK'); r.tick(300);
	assert.equal(r.x.sat_n(), 8, 'nothing stored');
	r.keys('0'); r.tick(200);
	play(r, audio([good]));
	r.x.ptt(1); r.tick(100); r.x.ptt(0); r.tick(300);
	assert.equal(r.x.sat_n(), 9, 'saved by the transmission that ended the listening');
});

test('on a digital channel the screen says the microphone is not heard', async () => {
	const r = await radio();
	r.setting(0, 1); r.tick(300);
	r.x.gps_at(2026, 12, 6, 16, 30, 0); r.tick(1200);
	r.x.open(SAT); r.tick(2000);
	r.keys('0'); r.tick(200);
	look(r, 'digital');
	r.keys('BACK'); r.tick(200);
});
