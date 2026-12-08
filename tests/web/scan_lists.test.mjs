// Scan lists: a zone flagged as one, whose members are links to channels kept in your other zones.
// Needs build/wavex-dm32.wasm (`sh wasm/build.sh`). Run: node --test 'tests/web/*.test.mjs'
import test from 'node:test';
import assert from 'node:assert/strict';
import { radio, APP } from './harness.mjs';

const LOCAL = { name: 'Local', ch: [{ name: 'Simplex', rx: 146520000 }, { name: 'Repeater', rx: 146940000 }, { name: 'Fire', rx: 154280000 }] };

async function withLocal() {
	const r = await radio();
	r.x.stations(0);				// no made-up signals: a scan never stops
	r.setStore([LOCAL]);
	r.tick(100);
	return r;
}
// Zones: WaveX, Memories, Repeaters, Local, then the lists; Up/Down from the top reach row n
const openZone = (r, row) => { r.x.open(APP.ZONES); r.tick(50); for (let i = 0; i < row; i++) r.keys('DOWN'); r.keys('OK'); };

test('* in Zones makes a scan list, stored flagged, and it is a zone like the others', async () => {
	const r = await withLocal();
	r.x.open(APP.ZONES); r.tick(50);
	r.keys('STAR');
	const s = r.store();
	assert.equal(s.zones.length, 2);
	assert.equal(s.zones[1].name, 'Scan 1');
	assert.equal(s.zones[1].list, true, 'byte 20 marks a scan list');
	assert.equal(s.zones[0].list, false, 'the ordinary zone is not one');
});

test('4 on a channel links it: the list holds the same record, nothing is copied', async () => {
	const r = await withLocal();
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');		// the new list, then back to Zones
	openZone(r, 3);							// Local's channels
	r.keys('DOWN', '4');						// Repeater -> the only list, no question
	r.keys('DOWN', '4');						// Fire
	const s = r.store();
	assert.deepEqual(s.zones[1].names, ['Repeater', 'Fire']);
	assert.deepEqual(s.zones[1].recs, [s.zones[0].recs[1], s.zones[0].recs[2]], 'the same record numbers as in Local');
	assert.equal(s.records, 3, 'no channel was copied');
	assert.equal(s.zones[0].recs.length, 3, 'Local is untouched');
});

test('adding the same channel twice does not duplicate it', async () => {
	const r = await withLocal();
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');
	openZone(r, 3);
	r.keys('4', '4');
	assert.equal(r.store().zones[1].recs.length, 1);
});

test('removing a channel from a list leaves it in its zone', async () => {
	const r = await withLocal();
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');
	openZone(r, 3); r.keys('DOWN', '4');
	openZone(r, 4);							// the list's channels
	r.keys('STAR', 'STAR');					// * twice removes
	const s = r.store();
	assert.equal(s.zones[1].recs.length, 0);
	assert.equal(s.zones[0].recs.length, 3);
	assert.equal(s.records, 3, 'the record lives on in Local');
});

test('6 in a list scans only its channels', async () => {
	const r = await withLocal();
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');
	openZone(r, 3); r.keys('DOWN', '4', 'DOWN', '4');		// Repeater and Fire
	openZone(r, 4);
	r.keys('6');
	assert.equal(r.x.scanning(), 1, 'scanning');
	const seen = new Set();
	for (let i = 0; i < 400; i++) { r.tick(20); seen.add(r.x.hz()); }
	assert.deepEqual([...seen].sort(), [146940000, 154280000], 'only the list\'s two channels, never Simplex');
});

// the Settings row "Scan" (this zone / all zones), by its place in the SET_ enum of src/ui.c
const SET_SCANALL = 46;
test('scan all zones does not walk a list a second time', async () => {
	const r = await withLocal();
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');
	openZone(r, 3); r.keys('DOWN', '4');			// the list holds Repeater, which Local holds too
	r.setting(SET_SCANALL, 1);
	openZone(r, 3); r.keys('OK');				// OK on Simplex: the radio is on it, Home shows
	r.keys('HASH');						// # scans
	assert.equal(r.x.scanning(), 1);
	const order = [];
	for (let i = 0; i < 3000 && order.filter((h) => h === 146520000).length < 2; i++) { r.tick(20); const h = r.x.hz(); if (order.at(-1) !== h) order.push(h); }
	const again = order.indexOf(146520000, 1);
	assert.ok(again > 0, 'the scan came round to Simplex again');
	assert.deepEqual(order.slice(0, again), [146520000, 146940000, 154280000], 'one visit each per round');
});
