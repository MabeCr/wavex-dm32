// Vote scan on a scan list: three sites of one system on three frequencies, the radio listens to the strongest.
// (The decisions are in vote.c, tested on their own by tests/vote_test.c; this is the radio and the screens around it.)
import test from 'node:test';
import assert from 'node:assert/strict';
import { radio, APP } from './harness.mjs';

const SITES = [{ name: 'North', rx: 147000000 }, { name: 'Hill', rx: 147200000 }, { name: 'South', rx: 147400000 }];
const openZone = (r, row) => { r.x.open(APP.ZONES); r.tick(50); for (let i = 0; i < row; i++) r.keys('DOWN'); r.keys('OK'); };

// a list "Scan 1" holding the three sites (linked from the zone "Sites"), the radio's signals set as given (dBm per site)
async function system(dbm) {
	const r = await radio();
	r.x.stations(3);
	dbm.forEach((d, i) => r.x.station(i, SITES[i].rx, d));
	r.setStore([{ name: 'Sites', ch: SITES }]);
	r.tick(100);
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');
	openZone(r, 3); r.keys('4', 'DOWN', '4', 'DOWN', '4');
	return r;
}
const setVote = (r) => { openZone(r, 4); r.keys('0', 'OK', 'BACK'); };	// the list's options: Vote on, save

test('the options screen turns Vote on and the list keeps it', async () => {
	const r = await system([-60, -80, -100]);
	setVote(r);
	const l = r.store().zones[1];
	assert.equal(l.list, true);
	assert.equal(l.opt[0] & 1, 1, 'Vote is on');
	assert.deepEqual(l.names, ['North', 'Hill', 'South'], 'the sites are untouched');
});

test('Vote needs two sites, and refuses a mixed list', async () => {
	const r = await radio();
	r.x.stations(0);
	r.setStore([{ name: 'Sites', ch: SITES.slice(0, 1) }]);
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');
	openZone(r, 3); r.keys('4');
	setVote(r);
	assert.equal(r.store().zones[1].opt[0] & 1, 0, 'one site: not turned on');
});

test('Vote refuses a list that mixes modes', async () => {
	const r = await radio();
	r.x.stations(0);
	r.setStore([{ name: 'Sites', ch: [{ name: 'Analog', rx: 147000000 }, { name: 'Digital', rx: 147200000, digital: 3 }] }]);
	r.x.open(APP.ZONES); r.tick(50); r.keys('STAR');
	openZone(r, 3); r.keys('4', 'DOWN', '4');
	setVote(r);
	assert.equal(r.store().zones[1].names.length, 2);
	assert.equal(r.store().zones[1].opt[0] & 1, 0, 'FM and P25 together: not turned on');
});

test('6 on a vote list votes the strongest site', async () => {
	const r = await system([-95, -60, -85]);			// Hill is strongest
	setVote(r);
	openZone(r, 4); r.keys('6');
	assert.equal(r.x.scanning(), 1);
	r.tick(4000);
	const v = r.x.vote();
	assert.equal(v >> 8, 3, 'three sites');
	assert.equal(v & 255, 2, 'the second site (Hill, -60 dBm) is voted');
	assert.equal(r.x.hz(), 147200000, 'and the radio is on it');
});

test('a different strongest site is voted when the signals change', async () => {
	const r = await system([-95, -85, -55]);
	setVote(r);
	openZone(r, 4); r.keys('6'); r.tick(4000);
	assert.equal(r.x.vote() & 255, 3);
	assert.equal(r.x.hz(), 147400000);
});

test('PTT transmits on the voted site and ends the vote', async () => {
	const r = await system([-95, -60, -85]);
	setVote(r);
	openZone(r, 4); r.keys('6'); r.tick(4000);
	r.x.ptt(1); r.tick(100);
	assert.equal(r.x.tx(), 1, 'transmitting');
	assert.equal(r.x.hz(), 147200000, 'on the voted site');
	r.x.ptt(0); r.tick(200);
	assert.equal(r.x.vote(), 0, 'the vote has ended, as a scan does');
});

test('a fixed transmit site takes PTT, whatever site is voted', async () => {
	const r = await system([-95, -60, -85]);			// Hill is voted
	openZone(r, 4); r.keys('0', 'OK', 'DOWN', 'DOWN', 'DOWN', 'DOWN', 'OK', 'OK', 'OK', 'BACK');	// Vote on; Transmit: voted, North, Hill, South
	const l = r.store().zones[1];
	assert.equal(l.opt[0] & 4, 4, 'a fixed transmit site is set');
	assert.equal(l.opt[0] >> 4, 2, 'the third site');
	openZone(r, 4); r.keys('6'); r.tick(4000);
	assert.equal(r.x.vote() & 255, 2, 'Hill is voted');
	r.x.ptt(1); r.tick(100);
	assert.equal(r.x.tx(), 1);
	assert.equal(r.x.hz(), 147400000, 'but South is where PTT transmits');
});

test('a plain scan list still scans, not votes', async () => {
	const r = await system([-95, -60, -85]);
	openZone(r, 4); r.keys('6');
	assert.equal(r.x.scanning(), 1);
	assert.equal(r.x.vote(), 0);
});
