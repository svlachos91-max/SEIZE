// SPDX-License-Identifier: GPL-3.0-only
// The web page's side: the demo's MIDI files -> a song -> MIDI -> the same notes; and a script that sends it to the simulator.
import { readFileSync, readdirSync, writeFileSync } from "node:fs";
import { putVoice, getVoice, buildSong, packSong, unpackSong, writeMidi, parseMidi, count, to7, frame } from "../docs/midi/song.js";
const dir = new URL("../assets/just-to-be/", import.meta.url), out = new URL("out/", import.meta.url);
let bad = 0;
const ok = (c, w) => { console.log(c ? "  ok  " : "  FAIL", w); bad += !c; };
const files = readdirSync(dir).filter((f) => /\.mid$/.test(f) && !/sung/.test(f)).sort().map((f) => ({ name: f, bytes: new Uint8Array(readFileSync(new URL(f, dir))) }));
const s = buildSong(files, "Just to be"), p = packSong(s);
ok(s.trk.length <= 16 && count(s) === 8002, `${files.length} files: ${s.trk.length} tracks, ${count(s)} notes, ${s.bpm.toFixed(1)} bpm, ${p.length} bytes`);
const u = unpackSong(p);
ok(count(u) === 8002 && u.name === "JUST TO BE" && u.trk[0].name === s.trk[0].name, "packed and read back");
const m = parseMidi(writeMidi(u));
const key = (l) => l.map((e) => `${e.t}:${e.n}:${e.v}`).sort().join();
ok(m.notes.length === 8002 && key(m.notes) === key(u.trk.flatMap((t) => t.ev)) && Math.abs(m.bpm - u.bpm) < 0.2, "as one MIDI file and back: the same notes");
ok(buildSong([{ name: "x.mid", bytes: writeMidi(u) }], "x").trk.length === u.trk.filter((t) => t.ev.length).length, "that file alone: its tracks again");
for (const b of [new Uint8Array(4), files[0].bytes.subarray(0, 12)]) { try { parseMidi(b); ok(false, "a damaged file"); } catch { ok(true, "a damaged file is refused"); } }
writeFileSync(new URL("song.bin", out), p);
const hex = (f) => "sysex " + f.map((x) => x.toString(16).padStart(2, "0")).join(" ");
const l = ["wait 900", hex(frame(1, 0)), "wait 20", hex(frame(2, p.length, [2])), "wait 50", "expect_sysex F0 7D 53 5A 42 01 00 00 F7", "sysex_out"];
for (let i = 0; i * 224 < p.length; i++) l.push(hex(frame(3, i, to7(p.subarray(i * 224, i * 224 + 224)))), "wait 4");
l.push(hex(frame(4, 0)), "wait 200", "expect_sysex F0 7D 53 5A 44 01 00 00 F7", "expect slot 2", "expect notes 8002", "reboot", "wait 900", "expect notes 8002", "expect slot 2", "tap PLAY", "wait 300", "expect playing 1");
// then its voice, into the song and the flash
const v = new Uint8Array(readFileSync(new URL("vocals.vce", dir)));
l.push("tap PLAY", "wait 100", hex(frame(6, v.length)), "wait 50", "expect_sysex F0 7D 53 5A 46 01 00 00 F7");
for (let i = 0; i * 224 < v.length; i++) l.push(hex(frame(7, i, to7(v.subarray(i * 224, i * 224 + 224)))), "wait 3");
l.push(hex(frame(8, 0)), "wait 600", "expect_sysex F0 7D 53 5A 48 01 00 00 F7", "expect voice 4443", "reboot", "wait 900", "expect voice 4443", "expect slot 2", "expect notes 8002");
{ const img = new Uint8Array(0x100000).fill(255), q = packSong({ ...s, trk: s.trk.slice(0, 3) }); img.set(q, 0x97000); putVoice(img, 0, q, v); img.set(p, 0xa7000); putVoice(img, 1, p, v); writeFileSync(new URL("image.bin", out), img);
  ok(Buffer.from(img.subarray(0x97000, 0xa7000)).includes("SZV1") && Buffer.from(img.subarray(0xe5000)).includes("SZV1"), "a voice goes behind a short song, or into a bank");
  const same = (x) => x && x.length === v.length && x.every((b, i) => b === v[i] || (i > 3 && i < 8));
  ok(same(getVoice(img, 0)) && same(getVoice(img, 1)) && !getVoice(img, 2), "and is found again");
  }
writeFileSync(new URL("sysex.txt", out), l.join("\n") + "\n");
process.exit(bad ? 1 : 0);
