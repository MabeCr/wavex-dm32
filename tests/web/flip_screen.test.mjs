// Flip screen: the picture turned 180 degrees for a radio worn upside down. Up and Down swap with it; the rest stay.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { radio, W, H, APP } from './harness.mjs';

// the number of a Settings row: its place in the SET_* list of ui.c
const src = fs.readFileSync(new URL('../../src/ui.c', import.meta.url), 'utf8');
const names = src.match(/enum \{ SET_MODE,[^}]*\}/s)[0].replace(/enum \{|\}/g, '').split(',').map((s) => s.trim());
const SET = (n) => names.indexOf(n);
const px = (fb) => new Uint16Array(fb.buffer, fb.byteOffset, W * H);
// the first pixel of a that is not where a half turn puts b's; the status bar (clock, icons) lives on its own and is left out
const BAR = 28;
const turned = (a, b) => { const x = px(a), y = px(b); for (let i = 0; i < x.length; i++) { const j = x.length - 1 - i; if (Math.floor(i / W) < BAR || Math.floor(j / W) < BAR) continue; if (x[i] !== y[j]) return i; } return -1; };

test('with Flip screen on the whole picture is turned 180 degrees, and off turns it back', async () => {
	const r = await radio();
	r.x.gps_at(2026, 12, 6, 16, 30, 0); r.tick(1200);
	const upright = r.fb();
	r.setting(SET('SET_FLIP'), 1); r.tick(300);
	const flipped = r.fb();
	assert.equal(turned(upright, flipped), -1, 'every pixel is where a half turn puts it');
	assert.notDeepEqual(upright, flipped);
	r.setting(SET('SET_FLIP'), 0); r.tick(300);
	assert.deepEqual(r.fb(), upright, 'and back to the first picture');
});

test('the apps and their pages are turned too', async () => {
	const r = await radio();
	r.setting(SET('SET_FLIP'), 1);
	r.x.open(APP.ZONES); r.tick(2500);
	const a = r.fb();
	r.setting(SET('SET_FLIP'), 0); r.tick(2500);
	assert.equal(turned(r.fb(), a), -1, 'the same screen, half a turn apart');
});

test('Up and Down swap with the screen flipped, and the other keys do not', async () => {
	const r = await radio();
	r.x.stations(0);
	r.setStore([{ name: 'Local', ch: [{ name: 'One', rx: 146520000 }, { name: 'Two', rx: 147000000 }, { name: 'Three', rx: 147500000 }] }]);
	r.tick(100);
	const pick = () => { r.x.open(APP.ZONES); r.tick(50); r.keys('DOWN', 'DOWN', 'DOWN', 'OK', 'OK'); r.keys('BACK', 'BACK', 'BACK'); r.tick(300); };
	pick();
	const one = r.x.hz();
	r.keys('UP'); r.tick(300);
	const two = r.x.hz();
	assert.notEqual(two, one, 'upright: Up steps on');
	r.keys('DOWN'); r.tick(300);
	assert.equal(r.x.hz(), one, 'and Down steps back');
	r.setting(SET('SET_FLIP'), 1); r.tick(100);
	r.keys('DOWN'); r.tick(300);
	assert.equal(r.x.hz(), two, 'flipped: Down does what Up did');
	r.keys('UP'); r.tick(300);
	assert.equal(r.x.hz(), one, 'flipped: Up does what Down did');
});

test('a side key can flip the screen', async () => {
	const r = await radio();
	r.tick(2500);
	const upright = r.fb();
	r.setting(SET('SET_SK1K'), 16); r.tick(100);			// the last of the key functions: Flip screen
	r.keys('SK1'); r.tick(2500);
	assert.equal(turned(upright, r.fb()), -1, 'flipped by SK1');
	r.keys('SK1'); r.tick(2500);
	assert.deepEqual(r.fb(), upright, 'and back by SK1');
});
