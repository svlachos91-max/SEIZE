// SPDX-License-Identifier: GPL-3.0-only
// The web page's frames through an .rfm1, as the RemoteFM1 app passes them: node tests/rfm1_page.mjs FILE.rfm1
import { readFileSync } from "node:fs";
import { host } from "./rfm1_host.mjs";
import { frame, to7, from7, unpackSong, count, getVoice } from "../docs/midi/song.js";
const D = new URL("../docs/midi/songs/", import.meta.url), rd = (f) => new Uint8Array(readFileSync(new URL(f, D)));
let bad = 0; const ok = (c, t) => { console.log(`  ${c ? "ok  " : "FAIL"} ${t}`); if (!c) bad++; };
const wasm = readFileSync(process.argv[2]), h = host(wasm); h.run(1500);
const ask = (cmd, v, more = []) => { h.send(frame(cmd, v, more)); h.run(2); const r = h.take().filter((f) => f[1] === 0x7d && f[2] === 0x53 && f[3] === 0x5a); if (r.length !== 1) throw new Error(`command ${cmd}: ${r.length} answers`); const d = r[0]; return { cmd: d[4], v: d[5] | d[6] << 7 | d[7] << 14, d: from7(Uint8Array.from(d.slice(8, -1))) }; };
const song = (p, slot) => { let g = ask(2, p.length, [slot]).v === 1; for (let i = 0; i * 224 < p.length; i++) g = ask(3, i, to7(p.subarray(i * 224, i * 224 + 224))).v === i && g; return ask(4, 0).v === 1 && g; };
ok(ask(1, 0).cmd === 0x41, "SEIZE answers");
const w0 = h.dirty(), a = rd("khered-pen.song"), b = rd("just-to-be.song"), v = rd("just-to-be.voice");
ok(song(a, 1), "a song sent to number 2"); ok(song(b, 0), "a song sent to number 1");
let g = ask(6, v.length).v === 1; for (let i = 0; i * 224 < v.length; i++) g = ask(7, i, to7(v.subarray(i * 224, i * 224 + 224))).v === i && g;
ok(g && ask(8, 0).v === 1, "its voice, saved"); ok(h.dirty() > w0, "the memory is marked to keep");
const n = ask(1, 0).d; ok(n[0] === 1 && n[17] === 1 && !n[34], "two songs in the list");
const back = new Uint8Array(65536 + 224); for (let k = 0; k * 224 < 65300; k++) back.set(ask(5, 1 | k << 2).d.subarray(0, 224), k * 224);
ok(count(unpackSong(back)) === count(unpackSong(a.slice())), "read back with all its notes");
const img = h.flash(), h2 = host(wasm, img); h2.run(1500); h2.send(frame(1, 0, [])); h2.run(2); const r = h2.take()[0];
ok(r && from7(Uint8Array.from(r.slice(8, -1)))[17] === 1, "still there after a restart"); ok(!!getVoice(img, 0), "with the voice");
h.send([0xf0, 0x7d, 0x53, 0x52, 1, 1, 0xf7]); h.run(100); ok(h.take().some((f) => f[1] === 0x7d && f[3] === 0x52), "the screen reader still answers");
ok(!h.halted(), "running"); process.exit(bad ? 1 : 0);
