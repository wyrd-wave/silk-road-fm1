// Render 128-byte DX7 voices through the Silk Road engine (simulator build).
// node rend.mjs simulator.wasm voices.bin out.f32 [hold_blocks] [tail_blocks]
// Plays key 7 (A4 = 440 Hz in TANGIER) on track 0 of the TANGIER scene.
import fs from 'node:fs';
const x = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2])), {}).exports;
const bin = fs.readFileSync(process.argv[3]); const N = bin.length / 128;
const hold = +process.argv[5] || 300, tailb = +process.argv[6] || 100;
x._initialize && x._initialize(); x.sim_boot(1);
const R = n => { for (let i = 0; i < n; i++) x.sim_render(); };
R(300); x.sim_preset(1); R(50); x.sim_select(0, 0); R(20);
const fr = x.sim_block_frames(); const out = [];
for (let v = 0; v < N; v++) {
  new Uint8Array(x.memory.buffer, x.sim_file(), 128).set(bin.subarray(v * 128, v * 128 + 128));
  x.sim_fm_import(0); R(10);
  const buf = []; const rd = b => { for (let i = 0; i < b; i++) { const f = new Float32Array(x.memory.buffer, x.sim_render(), fr * 2); for (let j = 0; j < f.length; j += 2) buf.push(f[j]); } };
  x.sim_control(1, 7, 1); rd(hold); x.sim_control(1, 7, 0); rd(tailb); R(100);
  out.push(Float32Array.from(buf));
}
const all = new Float32Array(out.reduce((a, b) => a + b.length, 0)); let o = 0;
for (const b of out) { all.set(b, o); o += b.length; }
fs.writeFileSync(process.argv[4], Buffer.from(all.buffer)); console.log(JSON.stringify({ fr, n: N, len: out[0].length }));
