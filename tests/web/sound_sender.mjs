// SPDX-License-Identifier: GPL-3.0-or-later
// The sender of element sets by sound, in JavaScript, for the tests: what a phone plays at the microphone
// (RadioFoundry's docs/spec/sound-transfer.md; tests/data/sat_sound_vectors.json holds the frames and tone bits it must give).
// Bell 202 AFSK at 1200 baud, mark 1200 Hz and space 2200 Hz, HDLC with bit stuffing and the 16-bit FCS, NRZI.

const enc = new TextEncoder();
export function build({ id = 1, index = 0, count = 1, name, line1, line2, prof }) {
	const n = enc.encode(name);
	const withProf = prof && Object.values(prof).some((v) => v);
	const out = new Uint8Array(6 + n.length + 138 + (withProf ? 16 : 0));
	out.set([0x54, withProf ? 2 : 1, id, index, count, n.length]);
	out.set(n, 6); out.set(enc.encode(line1), 6 + n.length); out.set(enc.encode(line2), 6 + n.length + 69);
	if (withProf) {
		const dv = new DataView(out.buffer), o = 6 + n.length + 138;
		dv.setUint32(o, prof.up_hz, true); dv.setUint32(o + 4, prof.down_hz, true);
		dv.setUint16(o + 8, prof.up_tone, true); dv.setUint16(o + 10, prof.arm_tone || 0, true);
		dv.setUint16(o + 12, prof.arm_ms || 0, true); dv.setUint16(o + 14, prof.armed_s || 0, true);
	}
	return out;
}
function fcs(b) {		// CRC-16/X-25
	let c = 0xFFFF;
	for (const x of b) { c ^= x; for (let i = 0; i < 8; i++) c = c & 1 ? (c >> 1) ^ 0x8408 : c >> 1; }
	return ~c & 0xFFFF;
}
// the tone bits of a frame: flags, the stuffed frame with its FCS, flags; NRZI (a 0 changes the tone, a 1 keeps it); true = mark
export function toneBits(frame, flagsBefore = 30, flagsAfter = 3) {
	const bits = [];
	const flag = () => { for (let i = 0; i < 8; i++) bits.push((0x7E >> i) & 1); };
	for (let i = 0; i < flagsBefore; i++) flag();
	const data = new Uint8Array(frame.length + 2); data.set(frame); const c = fcs(frame); data[frame.length] = c & 255; data[frame.length + 1] = c >> 8;
	let ones = 0;
	for (const byte of data) for (let i = 0; i < 8; i++) {
		const b = (byte >> i) & 1; bits.push(b);
		if (b) { if (++ones === 5) { bits.push(0); ones = 0; } } else ones = 0;
	}
	for (let i = 0; i < flagsAfter; i++) flag();
	let tone = 1; const out = [];		// NRZI
	for (const b of bits) { if (!b) tone ^= 1; out.push(tone); }
	return out;
}
// samples at 8 kHz: silence, then the frames in order, each followed by 100 ms of silence; amp is the tone's peak (16-bit full scale 32767)
export function audio(frames, { amp = 0.6 * 32767, lead = 500, gap = 100, noise = 0, seed = 1, rate = 8000 } = {}) {
	let s = seed; const rnd = () => ((s = (s * 1664525 + 1013904223) >>> 0) / 4294967296) * 2 - 1;
	const out = [];
	const silence = (ms) => { for (let i = 0; i < rate * ms / 1000; i++) out.push(0); };
	let phase = 0;
	silence(lead);
	for (const f of frames) {
		let due = 0;		// 6.67 samples a bit: the fraction carries on, so the bit clock does not drift
		for (const t of toneBits(f)) {
			const hz = t ? 1200 : 2200;
			due += rate / 1200;
			while (due >= 1) { out.push(Math.round(amp * Math.sin(phase))); phase += 2 * Math.PI * hz / rate; due--; }
		}
		silence(gap);
	}
	const a = Int16Array.from(out);
	if (noise) for (let i = 0; i < a.length; i++) a[i] = Math.max(-32768, Math.min(32767, a[i] + Math.round(noise * rnd())));
	return a;
}
