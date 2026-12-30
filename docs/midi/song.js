// SPDX-License-Identifier: GPL-3.0-only
// MIDI files <-> SEIZE songs (app/song.c's bytes).
import { INST, KIT, GM, TO_GM, V1 } from "./insts.js";
const PPQ = 192, NTRK = 16, MAX_EV = 12000, MAGIC = 0x31455a53, SLOT_BYTES = 65520;
function parseMidi(bytes) {
  let p = 0;
  const u8 = () => { if (p >= bytes.length) throw new Error("cut short"); return bytes[p++]; };
  const u16 = () => u8() << 8 | u8(), u32 = () => u16() * 65536 + u16();
  const tag = () => String.fromCharCode(u8(), u8(), u8(), u8());
  const vlq = () => { let v = 0, b; do { b = u8(); v = v * 128 + (b & 127); } while (b & 128); return v; };
  if (tag() !== "MThd") throw new Error("not a MIDI file");
  const hl = u32(), h0 = p;
  u16();
  const n = u16(), div = u16();
  if (div & 0x8000) throw new Error("SMPTE time");
  p = h0 + hl;
  const notes = [], ctl = [], tempos = [], prog = {};
  let end = 0;
  for (let t = 0; t < n && p + 8 <= bytes.length; t++) {
    const id = tag(), len = u32(), stop = Math.min(p + len, bytes.length);
    if (id !== "MTrk") { p = stop; t--; continue; }
    let at = 0, run = 0, name = "";
    const on = new Map();
    while (p < stop) {
      at += vlq();
      const tick = Math.round(at * PPQ / div);
      let s = bytes[p];
      if (s & 128) p++; else s = run;
      if (s === 0xff) {
        const type = u8(), l = vlq(), d = bytes.subarray(p, p + l);
        p += l;
        if (type === 0x51 && l === 3) tempos.push([tick, 60e6 / (d[0] << 16 | d[1] << 8 | d[2])]);
        else if (type === 3) name = new TextDecoder("latin1").decode(d);
        else if (type === 0x2f) break;
        continue;
      }
      if (s === 0xf0 || s === 0xf7) { p += vlq(); continue; }
      if (s < 0x80) throw new Error("damaged");
      run = s;
      const k = s >> 4, c = s & 15, a = u8() & 127, b = k === 12 || k === 13 ? 0 : u8() & 127, key = c * 128 + a;
      if (k === 9 && b) { if (!on.has(key)) on.set(key, []); on.get(key).push([tick, b, prog[c] || 0]); }
      else if (k === 8 || k === 9) {
        const q = on.get(key);
        if (q && q.length) { const [t0, v, pg] = q.shift(); notes.push({ t: t0, n: a, v, len: Math.max(1, tick - t0), c, pg, trk: t, name }); }
      } else if (k === 12) prog[c] = a;
      else if (k === 11 && (a === 11 || a === 64)) ctl.push({ t: tick, kind: 1, n: a, v: b, len: 0, c, trk: t });
      else if (k === 14) ctl.push({ t: tick, kind: 2, n: 0, v: 0, len: a | b << 7, c, trk: t });
      end = Math.max(end, tick);
    }
    p = stop;
  }
  // one tempo: the song keeps its length
  tempos.sort((x, y) => x[0] - y[0]);
  // (map: its real seconds and ticks, for a voice recorded over it)
  let min = 0, last = 0, bpm = 120;
  const map = [[0, 0]];
  for (const [t, b] of tempos) { min += (t - last) / PPQ / bpm; if (t > last) map.push([min * 60, t]); last = t; bpm = b; }
  map.push([min * 60 + 600, last + 600 * PPQ * bpm / 60]);
  min += Math.max(0, end - last) / PPQ / bpm;
  return { notes, ctl, bpm: min > 0 ? end / PPQ / min : bpm, varies: tempos.length > 1 && tempos.some(([, b]) => Math.abs(b - tempos[0][1]) > 0.5), end, map };
}

// files: [{name, bytes}] -> a song of at most 16 tracks: a track an instrument of each file
function buildSong(files, title) {
  const parts = new Map();
  let bpm = 120, varies = false, end = -1, map = null;
  for (const f of files) {
    const m = parseMidi(f.bytes), base = f.name.replace(/\.midi?$/i, "").replace(/^.*\(([^()]*)\)$/, "$1");
    if (m.end > end) { end = m.end; bpm = m.bpm; map = m.map; }
    varies = varies || m.varies;
    const mine = new Map();
    for (const e of m.notes) {
      const drum = e.c === 9, key = f.name + "|" + (drum ? "k" : e.pg) + (files.length === 1 ? "|" + (drum ? 9 : e.c) + "|" + e.trk : "");
      if (!parts.has(key)) { const x = { name: files.length === 1 && e.name ? e.name : base, inst: drum ? KIT : GM[e.pg], ev: [], c: e.c, trk: e.trk }; parts.set(key, x); }
      parts.get(key).ev.push({ t: e.t, kind: 0, n: e.n, v: e.v, len: Math.min(e.len, 65535) });
      mine.set(e.trk * 16 + e.c, parts.get(key));
    }
    for (const e of m.ctl) { const x = mine.get(e.trk * 16 + e.c); if (x && files.length === 1) x.ev.push(e); }
  }
  let trk = [...parts.values()];
  let merged = 0;
  while (trk.length > NTRK) {           // the smallest joins one with its sound, or the next smallest of its kind
    trk.sort((a, b) => b.ev.length - a.ev.length);
    const x = trk.pop(), y = trk.filter((q) => q.inst === x.inst).pop() || trk.filter((q) => (q.inst >= KIT) === (x.inst >= KIT)).pop() || trk[trk.length - 1];
    y.ev = y.ev.concat(x.ev);
    merged++;
  }
  const seen = {};
  for (const t of trk) {
    let s = t.name.normalize("NFD").replace(/[^\x20-\x7e]/g, "").trim().toUpperCase();
    if (seen[s]) s = INST[t.inst];
    seen[s] = 1;
    t.name = s.slice(0, 8);
    Object.assign(t, { vol: t.inst >= KIT ? 90 : 68, pan: 50, rev: t.inst >= KIT || (t.inst > 5 && t.inst < 9) ? 8 : 26, dly: 0, cho: 0, bright: 56, atk: 50, rel: 50, out: 0, tight: 0, mute: 0 });
  }
  return { name: title.normalize("NFD").replace(/[^\x20-\x7e]/g, "").toUpperCase().slice(0, 16), bpm: Math.min(300, Math.max(30, bpm)), loop: 0, grid: 5, click: 1, room: 55, dtime: 3, dfb: 35, loopA: 0, loopN: 4 * PPQ * 4, trk, varies, merged, map };
}

const count = (s) => s.trk.reduce((n, t) => n + t.ev.length, 0);

function packSong(s) {
  const b = [];
  const o32 = (v) => b.push(v & 255, v >>> 8 & 255, v >>> 16 & 255, v >>> 24 & 255);
  const ovar = (v) => { while (v >= 128) { b.push(v & 127 | 128); v >>= 7; } b.push(v); };
  const str = (t, n) => { for (let i = 0; i < n; i++) b.push(i < t.length ? t.charCodeAt(i) & 127 : 0); };
  o32(MAGIC); b.push(2); str(s.name, 16);
  const q = Math.round(s.bpm * 10);
  b.push(q & 255, q >> 8, s.loop, s.grid, s.click, s.room, s.dtime, s.dfb);
  o32(s.loopA); o32(s.loopN);
  b.push(...(s.voice || [0, 60, 12, 0, 0, 0, 0]));
  const none = { name: "", inst: 0, vol: 75, pan: 50, rev: 20, dly: 0, cho: 0, bright: 50, atk: 50, rel: 50, out: 0, tight: 0, mute: 0 };
  for (let i = 0; i < NTRK; i++) {
    const t = s.trk[i] || none;
    str(t.name.slice(0, 8), 9);
    b.push(t.inst, t.vol, t.pan, t.rev, t.dly, t.cho, t.bright, t.atk, t.rel, t.out, t.tight, t.mute, t.sing || 0, t.own || 0, ...(t.p || new Array(20).fill(0)));
    const drm = t.drm || [];            // [which of 16 sounds, 4 bytes]
    const m = drm.reduce((x, d) => x | 1 << d[0], 0);
    b.push(m & 255, m >> 8);
    for (const d of drm) b.push(...d[1]);
  }
  const ev = [];
  s.trk.forEach((t, i) => t.ev.forEach((e) => ev.push([e, i])));
  ev.sort((x, y) => x[0].t - y[0].t);
  o32(ev.length);
  let last = 0;
  for (const [e, i] of ev) { b.push(i | e.kind << 4); ovar(e.t - last); last = e.t; b.push(e.n, e.v); ovar(e.len); }
  let h = 2166136261;
  for (const x of b) h = Math.imul(h ^ x, 16777619) >>> 0;
  o32(h);
  return Uint8Array.from(b);
}

function unpackSong(p) {
  let at = 0;
  const u8 = () => p[at++], u32 = () => (u8() | u8() << 8 | u8() << 16 | u8() << 24) >>> 0;
  const str = (n) => { let t = "", z = 0; for (let i = 0; i < n; i++) { const c = u8(); if (!c) z = 1; if (!z) t += String.fromCharCode(c); } return t; };
  const rvar = () => { let v = 0, s = 0, b; do { b = u8(); v |= (b & 127) << s; s += 7; } while (b & 128 && s < 28); return v; };
  const magic = u32(), v2 = u8() === 2;
  if (magic !== MAGIC || (!v2 && p[4] !== 1)) throw new Error("no song here");
  const s = { name: str(16), bpm: (u8() | u8() << 8) / 10, loop: u8(), grid: u8(), click: u8(), room: u8(), dtime: u8(), dfb: u8(), loopA: u32(), loopN: u32(), trk: [] };
  if (v2) s.voice = Array.from({ length: 7 }, u8);
  for (let i = 0; i < NTRK; i++) {
    const t = { name: str(9) };
    for (const k of ["inst", "vol", "pan", "rev", "dly", "cho", "bright", "atk", "rel", "out", "tight", "mute"]) t[k] = u8();
    if (v2) {
      t.sing = u8(); t.own = u8(); t.p = Array.from({ length: 20 }, u8); t.drm = [];
      const m = u8() | u8() << 8;
      for (let k = 0; k < 16; k++) if (m >> k & 1) t.drm.push([k, [u8(), u8(), u8(), u8()]]);
    } else t.inst = V1[t.inst] ?? 0;
    t.ev = [];
    s.trk.push(t);
  }
  const n = u32();
  let t = 0;
  for (let i = 0; i < n; i++) { const h = u8(); t += rvar(); const nt = u8(), v = u8(), len = rvar(); s.trk[h & 15].ev.push({ t, kind: h >> 4, n: nt, v, len }); }
  let h = 2166136261;
  for (let i = 0; i < at; i++) h = Math.imul(h ^ p[i], 16777619) >>> 0;
  if (u32() !== h) throw new Error("damaged song");
  s.size = at;
  return s;
}

function writeMidi(s) {
  const vlq = (v) => { const b = [v & 127]; while (v >>= 7) b.unshift(v & 127 | 128); return b; };
  const chunk = (id, d) => [...id].map((c) => c.charCodeAt(0)).concat([d.length >>> 24 & 255, d.length >>> 16 & 255, d.length >>> 8 & 255, d.length & 255], d);
  const us = Math.round(60e6 / s.bpm), txt = (k, t) => [0, 0xff, k, t.length, ...[...t].map((c) => c.charCodeAt(0) & 127)];
  const used = s.trk.map((t, i) => [t, i]).filter(([t]) => t.ev.length);
  let out = chunk("MThd", [0, 1, 0, used.length + 1, 0, PPQ]);
  out = out.concat(chunk("MTrk", [...txt(3, s.name), 0, 0xff, 0x51, 3, us >> 16, us >> 8 & 255, us & 255, 0, 0xff, 0x2f, 0]));
  let ch = 0;
  for (const [t] of used) {
    const drum = t.inst >= KIT;
    if (ch === 9) ch++;
    const c = drum ? 9 : ch++ % 16;
    const m = [];
    for (const e of t.ev) {
      if (e.kind === 0) { m.push([e.t, 1, 0x90 | c, e.n, e.v]); m.push([e.t + e.len, 0, 0x80 | c, e.n, 0]); }
      else if (e.kind === 1) m.push([e.t, 0, 0xb0 | c, e.n, e.v]);
      else m.push([e.t, 0, 0xe0 | c, e.len & 127, e.len >> 7]);
    }
    m.sort((x, y) => x[0] - y[0] || x[1] - y[1]);
    const d = [...txt(3, t.name || INST[t.inst]), 0, 0xb0 | c, 7, Math.round(t.vol * 1.27), 0, 0xb0 | c, 10, Math.round(t.pan * 1.27)];
    if (!drum) d.push(0, 0xc0 | c, TO_GM[t.inst]);
    let last = 0;
    for (const e of m) { for (const b of vlq(e[0] - last)) d.push(b); d.push(e[2], e[3], e[4]); last = e[0]; }
    d.push(0, 0xff, 0x2f, 0);
    const k = chunk("MTrk", d);
    for (const b of k) out.push(b);
  }
  return Uint8Array.from(out);
}

// SysEx: 7 bytes as 8, their top bits first
const to7 = (d) => { const o = []; for (let i = 0; i < d.length; i += 7) { let h = 0; for (let j = 0; j < 7 && i + j < d.length; j++) h |= d[i + j] >> 7 << j; o.push(h); for (let j = 0; j < 7 && i + j < d.length; j++) o.push(d[i + j] & 127); } return o; };
// A voice into the flash's picture (app/app.c voice_save): behind its song in the slot's 64 KiB, or in a bank of its own,
// tagged with the song's checksum.
function putVoice(img, slot, song, voice) {
  const base = 0x97000 + 0x10000 * slot, at = (song.length + 4095) & ~4095, v = voice.slice();
  v.set(song.subarray(song.length - 4), 4);
  if (at + v.length <= 65536) { img.set(v, base + at); return true; }
  const b = [0, 1].find((b) => ![0, 1, 2, 3].some((i) => i !== slot && inBank(img, b, tagOf(img, i))));
  if (b === undefined) return false;    // both keep another song's voice
  for (let i = 0; i < v.length; i += 3840) img.set(v.subarray(i, i + 3840), bankAt(b) + i / 3840 * 4096);
  return true;
}
const bankAt = (b) => 0xe5000 + b * 45056;
const magicAt = (u, o) => String.fromCharCode(...u.subarray(o, o + 4)) === "SZV1";
const inBank = (img, b, tag) => !!tag && magicAt(img, bankAt(b)) && tag.every((x, i) => img[bankAt(b) + 4 + i] === x);
const slotOf = (img, i) => img.subarray(0x97000 + 0x10000 * i, 0xa7000 + 0x10000 * i);
function tagOf(img, i) { try { const n = unpackSong(slotOf(img, i)).size; return slotOf(img, i).slice(n - 4, n); } catch { return null; } }
// the voice that a song of the picture has, or null
function getVoice(img, slot) {
  const tag = tagOf(img, slot);
  if (!tag) return null;
  const u = slotOf(img, slot), at = (unpackSong(u).size + 4095) & ~4095, len = (o) => 784 + ((img[o + 14] | img[o + 15] << 8) * 9 + 3 & ~3);
  if (at + 784 <= 65536 && magicAt(u, at) && tag.every((x, i) => u[at + 4 + i] === x)) return u.slice(at, at + len(0x97000 + 0x10000 * slot + at));
  for (const b of [0, 1]) if (inBank(img, b, tag)) {
    const v = new Uint8Array(len(bankAt(b)));
    for (let i = 0; i < v.length; i += 3840) v.set(img.subarray(bankAt(b) + i / 3840 * 4096, bankAt(b) + i / 3840 * 4096 + Math.min(3840, v.length - i)), i);
    return v;
  }
  return null;
}
const from7 = (d) => { const o = []; for (let i = 0; i < d.length; i += 8) for (let j = 1; j < 8 && i + j < d.length; j++) o.push(d[i + j] | (d[i] >> (j - 1) & 1) << 7); return Uint8Array.from(o); };
const frame = (cmd, v, more = []) => [0xf0, 0x7d, 0x53, 0x5a, cmd, v & 127, v >> 7 & 127, v >> 14 & 127, ...more, 0xf7];

export { PPQ, putVoice, getVoice, SLOT_BYTES, MAX_EV, parseMidi, buildSong, packSong, unpackSong, writeMidi, count, to7, from7, frame };
