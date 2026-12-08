// Home "heard lately": the last callers of the channel or scan list, newest first, each once, kept per scope.
// (The list itself is tested on the host by tests/heard_test.c; this is the radio and the card around it.)
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { radio, region, png, APP } from './harness.mjs';

const CARD = [205, 275];
// the card's pixels are kept in heard_golden.json; after an intended change to how it looks,
// UPDATE=1 node --test tests/web/heard_lately.test.mjs rewrites it (the PNGs land in build/web-test/ for a look)
const goldenPath = new URL('./heard_golden.json', import.meta.url);
const golden = fs.existsSync(goldenPath) ? JSON.parse(fs.readFileSync(goldenPath, 'utf8')) : {};
function look(r, name) {
	const h = region(r.fb(), ...CARD);
	fs.writeFileSync(new URL(`heard_${name.replaceAll(' ', '_')}.png`, out), png(r.fb()));
	if (process.env.UPDATE) { golden[name] = h; fs.writeFileSync(goldenPath, JSON.stringify(golden, null, 1) + '\n'); return; }
	assert.equal(h, golden[name], `the card changed (${name}); see build/web-test/ (UPDATE=1 if intended)`);
}
const out = new URL('../../build/web-test/', import.meta.url);
fs.mkdirSync(out, { recursive: true });
// channel i of the zone "Local" (Zones, the zone, the channel, OK)
const pick = (r, i) => { r.x.open(APP.ZONES); r.tick(50); r.keys('DOWN', 'DOWN', 'DOWN', 'OK'); for (let k = 0; k < i; k++) r.keys('DOWN'); r.keys('OK'); r.tick(300); };
const heard = (r) => Array.from({ length: r.x.heard_n() }, (_, i) => r.x.heard_src(i));

// P25 on the VFO (Settings > Mode: DMR 1, NXDN 2, P25 3); each call is heard, then ends
async function p25() {
	const r = await radio();
	r.x.stations(0);
	r.iddb(1234, 'W1ABC', 'Alice Smith');
	r.iddb(31001, 'K2XYZ', 'Bob');
	r.setting(0, 3);
	r.x.signal(60); r.tick(1100);
	return r;
}
const hear = (r, src, tg = 91) => { r.x.demo_p25(0x293, tg, src, 1); r.tick(1100); r.x.demo_p25(0x293, tg, src, 0); r.tick(1100); };

test('a call heard is listed, newest first, each caller once', async () => {
	const r = await p25();
	assert.deepEqual(heard(r), []);
	hear(r, 1234); hear(r, 31001);
	assert.deepEqual(heard(r), [31001, 1234]);
	hear(r, 1234);
	assert.deepEqual(heard(r), [1234, 31001], 'a caller heard again moves up, it is not listed twice');
});

test('the same caller on another talk group has a line of its own', async () => {
	const r = await p25();
	hear(r, 1234, 91); hear(r, 1234, 92);
	assert.equal(r.x.heard_n(), 2);
	assert.deepEqual([r.x.heard_dst(0), r.x.heard_dst(1)], [92, 91]);
});

test('our own ID is left out', async () => {
	const r = await p25();
	r.x.demo_id(777);
	hear(r, 777); hear(r, 1234);
	assert.deepEqual(heard(r), [1234]);
});

test('only a call that was heard is kept, not the idle channel', async () => {
	const r = await p25();
	r.x.demo_p25(0x293, 91, 1234, 0); r.tick(2000);
	assert.deepEqual(heard(r), []);
});

test('the list is drawn on Home when nothing is received, and each caller changes it', async () => {
	const r = await p25();
	const none = region(r.fb(), ...CARD);
	hear(r, 1234);
	const one = region(r.fb(), ...CARD);
	look(r, 'one caller idle');
	hear(r, 31001);
	const two = region(r.fb(), ...CARD);
	look(r, 'two callers idle');
	assert.notEqual(none, one); assert.notEqual(one, two); assert.notEqual(none, two);
	hear(r, 1234);
	assert.notEqual(region(r.fb(), ...CARD), two, 'the order changed, so the card did');
});

test('while a call is being received the card shows the call, not the list', async () => {
	const r = await p25();
	hear(r, 1234);
	const idle = region(r.fb(), ...CARD);
	r.x.demo_p25(0x293, 91, 31001, 1); r.tick(1100);
	assert.notEqual(region(r.fb(), ...CARD), idle);
	look(r, 'receiving with a list');
	assert.equal(heard(r)[0], 31001, 'and the call is on the list as it begins');
});

test('DMR, NXDN and dPMR callers are kept too', async () => {
	const r = await radio();
	r.x.stations(0);
	r.setting(0, 1); r.x.signal(60); r.tick(1100);
	r.x.demo_dmr(2001, 91, 1, 1); r.tick(1100); r.x.demo_dmr(2001, 91, 1, 0); r.tick(1100);
	assert.deepEqual(heard(r), [2001], 'DMR');
	r.setting(0, 2); r.tick(1100);
	r.x.demo_nxdn(1, 91, 3001, 1); r.tick(1100); r.x.demo_nxdn(1, 91, 3001, 0); r.tick(1100);
	assert.ok(heard(r).includes(3001), 'NXDN');
	r.setting(0, 5); r.tick(1100);
	r.x.demo_dpmr(4001, 1); r.tick(1100); r.x.demo_dpmr(4001, 0); r.tick(1100);
	assert.ok(heard(r).includes(4001), 'dPMR');
});

// (stored channels are FM or DMR)
const hearD = (r, src) => { r.x.demo_dmr(src, 91, 1, 1); r.tick(1100); r.x.demo_dmr(src, 91, 1, 0); r.tick(1100); };
test('each channel keeps its own callers, and finds them again', async () => {
	const r = await radio();
	r.x.stations(0);
	r.iddb(1234, 'W1ABC', ''); r.iddb(31001, 'K2XYZ', '');
	r.x.demo_codec(1);							// (the simulator's pretend DMR caller only comes without it)
	r.setStore([{ name: 'Local', ch: [{ name: 'One', rx: 146520000, digital: 1 }, { name: 'Two', rx: 147000000, digital: 1 }] }]);
	r.tick(100); r.x.signal(60); pick(r, 0); r.keys('BACK', 'BACK', 'BACK'); r.tick(1100);		// off the VFO, onto channel One, back on Home (Up and Down step channels)
	const was = r.x.hz();
	assert.equal(r.x.mode(), 1, 'on a DMR channel');
	hearD(r, 1234);
	assert.deepEqual(heard(r), [1234]);
	r.keys('UP'); r.tick(1100);
	assert.notEqual(r.x.hz(), was, 'the channel changed');
	assert.deepEqual(heard(r), [], 'the other channel has heard no one');
	hearD(r, 31001);
	assert.deepEqual(heard(r), [31001]);
	r.keys('DOWN'); r.tick(1100);
	assert.equal(r.x.hz(), was);
	assert.deepEqual(heard(r), [1234], 'back on the first channel: its caller is still there');
});
