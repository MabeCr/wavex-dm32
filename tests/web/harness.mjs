// Loads the web emulator (build/wavex-dm32.wasm, from `sh wasm/build.sh`) in plain Node: no browser needed.
// The firmware's own UI and radio code run in it; the test presses keys, feeds it made-up traffic and reads the
// 240 x 320 RGB565 framebuffer back.
import fs from 'node:fs';
import zlib from 'node:zlib';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';

export const W = 240, H = 320;
// key numbers, as in src/ui.h
export const K = { 0: 1, 1: 2, 2: 3, 3: 4, 4: 5, 5: 6, 6: 7, 7: 8, 8: 9, 9: 10, STAR: 11, HASH: 12, OK: 13, BACK: 14, UP: 15, DOWN: 16, P1: 17, P2: 18, SK1: 19, SK2: 20 };
// the Apps by number (ui_demo_open(200 + n)): the order of the A_ enum in src/ui.c
export const APP = { ZONES: 204, CHANNELS: 205 };
const wasmPath = fileURLToPath(new URL('../../build/wavex-dm32.wasm', import.meta.url));

export async function radio() {
	const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasmPath), {});
	const x = instance.exports;
	const enc = new TextEncoder();
	const r = {
		x,
		// strings reach the firmware through its 64-byte "sbuf"
		str(s) { const b = enc.encode(s + '\0'); new Uint8Array(x.memory.buffer, x.sbuf(), 64).set(b.subarray(0, 64)); },
		tick(ms) { x.tick(ms); },
		// a Settings row by number (Mode is 0): FM 0, DMR 1, NXDN 2, P25 3 ...
		setting(i, v) { x.setting(i, v); },
		key(k) { x.key(k); },
		iddb(id, call, name) { r.str(`${call}|${name}`); x.demo_iddb(id); },
		keys(...ks) { for (const k of ks) { x.key(K[k]); x.tick(30); } },
		// your channel store (src/chans.h): read it back, or replace it with zones = [{ name, ch: [{ name, rx }] }]
		store() { return readStore(new Uint8Array(x.memory.buffer, x.chmem(), 0x30000)); },
		setStore(zones) { writeStore(new Uint8Array(x.memory.buffer, x.chmem(), 0x30000), zones); x.chreload(); },
		// RGB565 framebuffer, a copy
		fb() { return new Uint8Array(x.memory.buffer.slice(x.fb(), x.fb() + W * H * 2)); },
	};
	x.start();
	return r;
}

// the rows y0..y1 of a framebuffer as a stable fingerprint
export function region(fb, y0, y1, x0 = 0, x1 = W) {
	if (x0 === 0 && x1 === W) return crypto.createHash('sha256').update(fb.subarray(y0 * W * 2, y1 * W * 2)).digest('hex').slice(0, 16);
	const h = crypto.createHash('sha256');
	for (let y = y0; y < y1; y++) h.update(fb.subarray((y * W + x0) * 2, (y * W + x1) * 2));
	return h.digest('hex').slice(0, 16);
}

// a PNG of the screen, for looking at a failure (zlib only)
export function png(fb, scale = 2) {
	const w = W * scale, h = H * scale, raw = Buffer.alloc((w * 3 + 1) * h);
	for (let y = 0; y < h; y++) for (let xx = 0; xx < w; xx++) {
		const i = ((Math.floor(y / scale) * W) + Math.floor(xx / scale)) * 2, v = fb[i] | (fb[i + 1] << 8);
		const o = y * (w * 3 + 1) + 1 + xx * 3;
		raw[o] = (v >> 11) << 3; raw[o + 1] = ((v >> 5) & 63) << 2; raw[o + 2] = (v & 31) << 3;
	}
	const crcT = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
	const crc = (b) => { let c = 0xFFFFFFFF; for (const v of b) c = crcT[(c ^ v) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; };
	const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
	const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 2;
	return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}

// ---- the channel store at FLASH_CH: "WXC1", 128 zone entries, a member list, 40-byte records (src/chans.h) ----
const u16 = (b, o) => b[o] | (b[o + 1] << 8), u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;
const str = (b, o, n) => { let s = ''; for (let i = 0; i < n && b[o + i] && b[o + i] !== 0xFF; i++) s += String.fromCharCode(b[o + i]); return s; };
export function readStore(m) {
	if (str(m, 0, 4) !== 'WXC1') return { zones: [], records: 0 };
	const zones = [];
	for (let z = 0; z < u16(m, 4); z++) {
		const e = 16 + 24 * z, first = u16(m, e + 16), n = u16(m, e + 18), recs = [];
		for (let i = 0; i < n; i++) recs.push(u16(m, 4096 + 2 * (first + i)));
		zones.push({ name: str(m, e, 16), list: m[e + 20] === 0x4C, opt: [m[e + 21], m[e + 22], m[e + 23]], recs, names: recs.map((r) => str(m, 3 * 4096 + 40 * r, 14)), rx: recs.map((r) => u32(m, 3 * 4096 + 40 * r + 14)) });
	}
	let records = 0;
	for (let r = 0; r < 4000; r++) if (u32(m, 3 * 4096 + 40 * r + 14) !== 0xFFFFFFFF || m[3 * 4096 + 40 * r] !== 0xFF) records++;
	return { zones, records };
}
export function writeStore(m, zones) {
	m.fill(0xFF);
	m.set(Buffer.from('WXC1'), 0); m[4] = zones.length; m[5] = 0;
	let member = 0, rec = 0;
	zones.forEach((zn, z) => {
		const e = 16 + 24 * z; m.fill(0, e, e + 24); m.set(Buffer.from(zn.name), e);
		m[e + 16] = member & 255; m[e + 17] = member >> 8; m[e + 18] = zn.ch.length; m[e + 19] = 0;
		for (const c of zn.ch) {
			const o = 3 * 4096 + 40 * rec; m.fill(0, o, o + 40); m.set(Buffer.from(c.name), o);
			m[o + 27] = c.digital ?? 0;
			for (let i = 0; i < 4; i++) { m[o + 14 + i] = (c.rx >>> (8 * i)) & 255; m[o + 18 + i] = (c.rx >>> (8 * i)) & 255; }
			m[4096 + 2 * member] = rec & 255; m[4096 + 2 * member + 1] = rec >> 8; member++; rec++;
		}
	});
}
