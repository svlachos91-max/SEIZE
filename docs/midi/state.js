// SPDX-License-Identifier: GPL-3.0-only
// The RemoteFM1 app's state files (.rfm1state): "RFM1STAT", the length of a JSON, the JSON, the memory packed with LZFSE.
import { STATE_WASM } from "./statewasm.js";
const APP_VERSION = "0.2.5", APP_SHA = "a483e15a9a8e6be4e3a287c3708ab425cabe96127d7e154ff9ecd5a16d5980df";    // SEIZE's .rfm1
let packer = null;
async function lz() {
  if (!packer) packer = (await WebAssembly.instantiate(Uint8Array.from(atob(STATE_WASM), (c) => c.charCodeAt(0)), new Proxy({}, { get: () => new Proxy({}, { get: () => () => 0 }) }))).instance.exports;
  return packer;
}
const hex = (b) => [...new Uint8Array(b)].map((x) => x.toString(16).padStart(2, "0")).join("");
async function packState(img, name, date = Date.now() / 1000, id = crypto.randomUUID().toUpperCase()) {
  const z = await lz();
  new Uint8Array(z.memory.buffer, z.za(), img.length).set(img);
  const n = z.zpack(img.length), body = new Uint8Array(z.memory.buffer, z.zb(), n).slice();
  if (!n) throw new Error("pack");
  const json = new TextEncoder().encode(JSON.stringify({ flashBytes: n, flashEncoding: "lzfse", format: 1, state: { date, firmwareID: "seize", firmwareName: "SEIZE",
    flashSHA256: hex(await crypto.subtle.digest("SHA-256", img)), flashSize: img.length, id, kind: "wasm", name, note: "", origin: "app", sha256: APP_SHA, version: APP_VERSION } }, null, 2));
  const out = new Uint8Array(12 + json.length + n);
  out.set(new TextEncoder().encode("RFM1STAT")); new DataView(out.buffer).setUint32(8, json.length, true); out.set(json, 12); out.set(body, 12 + json.length);
  return out;
}
const isState = (u) => String.fromCharCode(...u.subarray(0, 8)) === "RFM1STAT";
async function openState(u) {
  const n = new DataView(u.buffer, u.byteOffset).getUint32(8, true), j = JSON.parse(new TextDecoder().decode(u.subarray(12, 12 + n)));
  if (j.state.firmwareID !== "seize" || j.flashEncoding !== "lzfse") throw new Error("state");
  const z = await lz(), b = u.subarray(12 + n, 12 + n + j.flashBytes);
  new Uint8Array(z.memory.buffer, z.zb(), b.length).set(b);
  const m = z.zopen(b.length);
  if (m !== 0x100000) throw new Error("state");
  return { name: j.state.name, img: new Uint8Array(z.memory.buffer, z.za(), m).slice() };
}
export { packState, openState, isState };
