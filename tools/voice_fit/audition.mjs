// Render each 128-byte voice as a two-note phrase (f32 files) for the audition page.
// node audition.mjs simulator.wasm voices.bin outdir
import fs from 'node:fs';
const x=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2])),{}).exports;
const bin=fs.readFileSync(process.argv[3]);const N=bin.length/128;
x._initialize&&x._initialize();x.sim_boot(1);
const R=n=>{for(let i=0;i<n;i++)x.sim_render();};
R(300);x.sim_preset(1);R(50);x.sim_select(0,0);R(20);
const fr=x.sim_block_frames();const bl=s=>Math.round(s*44100/fr);
for(let v=0;v<N;v++){
  new Uint8Array(x.memory.buffer,x.sim_file(),128).set(bin.subarray(v*128,v*128+128));
  x.sim_fm_import(0);R(10);const buf=[];
  const rd=b=>{for(let i=0;i<b;i++){const f=new Float32Array(x.memory.buffer,x.sim_render(),fr*2);for(let j=0;j<f.length;j+=2)buf.push(f[j]);}};
  x.sim_control(1,0,1);rd(bl(0.9));x.sim_control(1,0,0);x.sim_control(1,4,1);rd(bl(1.1));x.sim_control(1,4,0);rd(bl(1.0));R(150);
  fs.writeFileSync(`${process.argv[4]}/v${v}.f32`,Buffer.from(Float32Array.from(buf).buffer));
}
console.log('done',N,fr);
