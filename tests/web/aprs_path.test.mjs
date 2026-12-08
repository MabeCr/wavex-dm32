// APRS: the frequency (a region, or the ISS's packet digipeater) and the digipeater path (with ARISS for the ISS)
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { radio, K, region, png } from './harness.mjs';

const APRS = 200 + 7;			// the app number of APRS (ui.c: A_APRS)
const src = fs.readFileSync(new URL('../../src/ui.c', import.meta.url), 'utf8');
const names = src.match(/enum \{ SET_MODE,[^}]*\}/s)[0].replace(/enum \{|\}/g, '').split(',').map((s) => s.trim());
const FREQ = names.indexOf('SET_APRSFREQ'), PATH = names.indexOf('SET_APRSPATH');
const HZ = [144390000, 144800000, 145175000, 144575000, 144660000, 144640000, 145825000, 437550000];

// the frame's address field as text: destination, source, digipeaters
function addresses(r) {
	const n = r.x.aprs_len(), b = [];
	for (let i = 0; i < n; i++) b.push(r.x.aprs_byte(i));
	const out = [];
	for (let o = 0; o + 7 <= n; o += 7) {
		const call = String.fromCharCode(...b.slice(o, o + 6).map((c) => c >> 1)).trim(), ssid = (b[o + 6] >> 1) & 15;
		out.push(ssid ? `${call}-${ssid}` : call);
		if (b[o + 6] & 1) return { addr: out, info: String.fromCharCode(...b.slice(o + 9)) };
	}
	return { addr: out, info: '' };
}
async function beacon(setup) {
	const r = await radio();
	r.x.gps(); r.tick(500);
	r.str('K2ABC'); r.x.demo_call();
	if (setup) setup(r);
	r.x.open(APRS); r.tick(300);
	r.keys('P2'); r.tick(3000);
	return r;
}

test('every region tunes the APRS app to its own frequency', async () => {
	for (let i = 0; i < HZ.length; i++) {
		const r = await radio();
		r.setting(FREQ, i);
		r.x.open(APRS); r.tick(300);
		assert.equal(r.x.hz(), HZ[i], `region ${i}`);
	}
});

test('a beacon goes out on that frequency', async () => {
	for (const i of [0, 1, 6, 7]) {
		const r = await beacon((q) => q.setting(FREQ, i));
		assert.equal(r.x.air_hz(), HZ[i], `region ${i}`);
	}
});

test('the default path is WIDE1-1,WIDE2-1 and the others are what their names say', async () => {
	const want = [[], ['WIDE1-1'], ['WIDE1-1', 'WIDE2-1'], ['WIDE2-1'], ['WIDE2-2'], ['ARISS']];
	let r = await beacon();
	assert.deepEqual(addresses(r).addr, ['APWVX1', 'K2ABC-7', 'WIDE1-1', 'WIDE2-1'], 'as before the setting existed');
	for (let p = 0; p < want.length; p++) {
		r = await beacon((q) => q.setting(PATH, p));
		const a = addresses(r);
		assert.deepEqual(a.addr, ['APWVX1', 'K2ABC-7', ...want[p]], `path ${p}`);
		assert.match(a.info, /^!\d{4}\.\d\d[NS]\/\d{5}\.\d\d[EW]/, 'the position follows the addresses');
	}
});

test('ARISS on the ISS frequency: the settings are in Settings and the app says where it listens', async () => {
	const r = await radio();
	r.setting(FREQ, 6); r.setting(PATH, 5);
	r.x.open(APRS); r.tick(300);
	const h = region(r.fb(), 100, 260);
	fs.mkdirSync(new URL('../../build/web-test/', import.meta.url), { recursive: true });
	fs.writeFileSync(new URL('../../build/web-test/aprs_iss.png', import.meta.url), png(r.fb()));
	const g = JSON.parse(fs.readFileSync(new URL('./aprs_golden.json', import.meta.url), 'utf8'));
	if (process.env.UPDATE) { g.iss = h; fs.writeFileSync(new URL('./aprs_golden.json', import.meta.url), JSON.stringify(g, null, 1) + '\n'); }
	else assert.equal(h, g.iss, 'the screen changed (UPDATE=1 if intended)');
});
