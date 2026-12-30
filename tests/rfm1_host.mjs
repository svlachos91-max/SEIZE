// SPDX-License-Identifier: GPL-3.0-only
// SEIZE's .rfm1 run as a host app runs it, with its SysEx both ways: for tests/rfm1_page.mjs (and a browser)
export function host(bytes, image) {
  const mod = new WebAssembly.Module(bytes); let mem;
  const wasi = { fd_write: (f, iov, n, nw) => { const v = new DataView(mem.buffer); let t = 0; for (let i = 0; i < n; i++) t += v.getUint32(iov + 8 * i + 4, true); v.setUint32(nw, t, true); return 0; },
    fd_read: () => 8, fd_close: () => 8, fd_seek: () => 8, clock_time_get: (a, b, o) => { new DataView(mem.buffer).setBigUint64(o, BigInt(Math.round(performance.now() * 1e6)), true); return 0; }, proc_exit: (c) => { throw new Error(`exit ${c}`); } };
  const x = new WebAssembly.Instance(mod, { wasi_snapshot_preview1: wasi }).exports; mem = x.memory; if (x._initialize) x._initialize();
  const u8 = () => new Uint8Array(mem.buffer), dv = () => new DataView(mem.buffer), L = (i) => x.rfm1_layout(i);
  const panel = dv().getUint32(x.rfm1_get(6) + L(30), true);
  if (image) { const p = x.rfm1_alloc(image.length); u8().set(image, p); x.rfm1_flash_stage(p, image.length); x.rfm1_free(p); } else x.rfm1_flash_stage(0, 0);
  const s = x.rfm1_alloc(32); u8().set(new TextEncoder().encode("fm1core:staged\0"), s);
  x.rfm1_options(s, 0, 0, 1); x.rfm1_boot_options(-1, 0, -1); u8()[panel + L(16)] = 2; x.rfm1_init(0);
  const audio = x.rfm1_alloc(512), pk = x.rfm1_alloc(4); let now = 0, due = 0, sx = [];
  const run = (n) => { for (let i = 0; i < n; i++, now++) { x.rfm1_tick(now); if (now % 15 === 0) x.rfm1_frame(); else x.rfm1_idle(); while (due <= now) { x.rfm1_audio(audio, 128); due += 128000 / 44100; } } };
  const send = (b) => { for (let i = 0; i < b.length; i += 3) { const n = b.length - i, c = n > 3 ? 4 : 4 + n; while (!x.rfm1_midi_in((c | b[i] << 8 | (b[i + 1] || 0) << 16 | (b[i + 2] || 0) << 24) >>> 0)) run(1); } };
  const take = () => { const r = []; while (x.rfm1_midi_out_take(pk)) { const p = dv().getUint32(pk, true), c = p & 15; if (c < 4 || c > 7) continue; for (let i = 0; i < (c === 4 ? 3 : c - 4); i++) sx.push(p >>> 8 + 8 * i & 255); if (c > 4) { r.push(sx); sx = []; } } return r; };
  return { run, send, take, dirty: () => x.rfm1_flash_dirty(), halted: () => x.rfm1_halted(), flash: () => { x.rfm1_flash_sync(); return new Uint8Array(mem.buffer, x.rfm1_flash(), 0x100000).slice(); } };
}
