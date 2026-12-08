// P25, NXDN and dPMR callers on Home: callsign and name from the ID database, the bare ID when the database lacks it.
// Needs build/wavex-dm32.wasm (`sh wasm/build.sh`). Run: node --test tests/web/
// The card's pixels are compared with tests/web/golden.json; after an intended change to how it looks,
// UPDATE=1 node --test tests/web/ rewrites it, and the PNGs of each case land in build/web-test/ for a look.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { radio, region, png } from './harness.mjs';

const goldenPath = new URL('./golden.json', import.meta.url);
const golden = fs.existsSync(goldenPath) ? JSON.parse(fs.readFileSync(goldenPath, 'utf8')) : {};
const out = new URL('../../build/web-test/', import.meta.url);
fs.mkdirSync(out, { recursive: true });
const CARD = [205, 275];		// the rows of Home's lower card (side B / the digital call)

async function call(mode, setup) {
	const r = await radio();
	r.iddb(1234, 'W1ABC', 'Alice Smith');
	r.iddb(31001, 'K2XYZ', 'Bob');
	r.iddb(40000, 'N0CALL', '');			// a callsign with no name
	r.setting(0, mode);
	setup(r);
	r.x.signal(60);
	r.tick(1100);
	return r;
}
const p25 = (src) => (r) => r.x.demo_p25(0x293, 91, src, 1);
const dpmr = (src) => (r) => r.x.demo_dpmr(src, 1);
const nxdn = (src) => (r) => r.x.demo_nxdn(1, 91, src, 1);

const cases = {
	'p25 known id with name': [3, p25(1234)],
	'p25 known id without name': [3, p25(40000)],
	'p25 unknown id': [3, p25(999)],
	'nxdn known id with name': [2, nxdn(1234)],
	'nxdn unknown id': [2, nxdn(999)],
	'dpmr known id with name': [5, dpmr(1234)],
	'dpmr known id without name': [5, dpmr(40000)],
	'dpmr unknown id': [5, dpmr(999)],
};
const seen = {};
for (const [name, [mode, setup]] of Object.entries(cases)) {
	test(name, async () => {
		const r = await call(mode, setup);
		assert.equal(r.x.mode(), mode === 3 ? 2 : mode === 2 ? 3 : 5, 'the radio is on the digital mode');
		const fb = r.fb();
		fs.writeFileSync(new URL(name.replaceAll(' ', '_') + '.png', out), png(fb));
		const h = seen[name] = region(fb, ...CARD);
		if (process.env.UPDATE) { golden[name] = h; fs.writeFileSync(goldenPath, JSON.stringify(golden, null, 1) + '\n'); return; }
		assert.equal(h, golden[name], `the card changed; see build/web-test/${name.replaceAll(' ', '_')}.png (UPDATE=1 if intended)`);
	});
}
test('a known caller does not look like an unknown one', () => {
	if (process.env.UPDATE) return;
	assert.notEqual(golden['p25 known id with name'], golden['p25 unknown id']);
	assert.notEqual(golden['nxdn known id with name'], golden['nxdn unknown id']);
	assert.notEqual(golden['dpmr known id with name'], golden['dpmr unknown id']);
});
