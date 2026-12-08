// Loads the web emulator (build/wavex-dm32.wasm, from `sh wasm/build.sh`) in plain Node: no browser needed.
// The firmware's own UI and radio code run in it; the test presses keys, feeds it made-up traffic and reads the
// 240 x 320 RGB565 framebuffer back.
import fs from 'node:fs';
import zlib from 'node:zlib';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';

export const W = 240, H = 320;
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
		// RGB565 framebuffer, a copy
		fb() { return new Uint8Array(x.memory.buffer.slice(x.fb(), x.fb() + W * H * 2)); },
	};
	x.start();
	return r;
}

// the rows y0..y1 of a framebuffer as a stable fingerprint
export function region(fb, y0, y1) {
	return crypto.createHash('sha256').update(fb.subarray(y0 * W * 2, y1 * W * 2)).digest('hex').slice(0, 16);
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
