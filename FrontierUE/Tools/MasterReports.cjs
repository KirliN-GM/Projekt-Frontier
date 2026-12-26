// Input: private WAV masters in <root>/{Master,Extra}/<family> (48kHz PCM stereo).
// Run node Tools/MasterReports.cjs <root> [output]. No account/service needed in game.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const root=process.argv[2], rate=24000;
const target=process.argv[3]||path.resolve(__dirname,'../Content/FrontierData/Gunshots.bin');
const families=[
 ['Medic',[200,1800,3600],.30,1.04,119,.16],
 ['Assault',[0,1800,3600],.44,1,93,.19],
 ['Scout',[0,1800,3600],1.09,.98,70,.30],
 ['Taran',[0,1825,3635],.86,1,78,.28],
 ['Sidearm',[115,1830,3685],.48,1,141,.13],
 ['Titan',[0,1800,3600],.48,.96,68,.22],
 ['Launcher',[150,1875,3645],1.10,1,57,.26],
 ['Laser',[205,1865,3650],.27,1,210,.08],
 ['Tech',[0,1790,3580],.73,.92,95,.18]
];
function source([name,starts]){
 const dir=['Master','Extra'].map(folder=>path.join(root,folder,name)).find(p=>fs.existsSync(p));
 const waves=fs.readdirSync(dir).filter(p=>p.endsWith('.wav'));assert.equal(waves.length,1);
 const bytes=fs.readFileSync(path.join(dir,waves[0]));
 assert.equal(bytes.readUInt32LE(24),48000);assert.equal(bytes.readUInt16LE(22),2);
 assert.equal(bytes.readUInt16LE(34),16);assert.equal(bytes.toString('ascii',36,40),'data');
 const x=new Float64Array((bytes.length-44)/4);
 for(let i=0;i<x.length;i++)x[i]=(bytes.readInt16LE(44+4*i)+bytes.readInt16LE(46+4*i))/65536;
 // Windowed sinc anti-alias filter before repitching and downsampling.
 const kernel=Array.from({length:51},(_,j)=>{const a=j-25;
  return (a? Math.sin(.416*Math.PI*a)/(Math.PI*a):.416)*(.5+.5*Math.cos(Math.PI*a/25))});
 const y=x.map((_,i)=>kernel.reduce((s,k,j)=>s+(x[i+j-25]||0)*k,0));
 return starts.map(ms=>{let i=Math.max(0,ms*48-720);
  while(i<ms*48+960&&Math.abs(y[i])<.019)i++;
  assert(i<ms*48+960,name+' onset');
  return y.subarray(Math.max(0,i-26),i+Math.floor(1.48*48000))
 });
}
const masters=families.map(source);
const designs=[...fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/FrontierArsenal.h'),'utf8').matchAll(/\{"([A-Za-z0-9_-]+)",\s*(\d+),\s*(\d+),\s*\d+,\s*(?:true|false)/g)];
assert.equal(designs.length,89);
const word=n=>{const b=Buffer.alloc(4);b.writeUInt32LE(n);return b};
let bank=[Buffer.from('FGS1'),word(rate),word(designs.length),word(3)];
const frac=x=>x-Math.floor(x);
const distinct=new Set(), demo=[];
for(const [,id,kind0,style0] of designs){
 const kind=+kind0,style=+style0;
 const [name,,seconds,speed,bass,body]=families[kind];
 const weight=frac(.618033989*style+.33),steel=frac(.41421356*style+.5);
 const tail=seconds*(.89+.19*weight);
 bank.push(word(id.length),Buffer.from(id));
 for(let k=0;k<3;k++){
  const src=masters[kind][(k+style)%3];
  const ratio=2*speed*(1.076-.16*weight+[0,-.015,.013][k]);
  const n=Math.min(Math.floor(tail*rate),Math.floor((src.length-2)/ratio));
  const y=new Float64Array(n);
  let low=0,dc=0,edge=0,peak=0,early=0;
  // Per-model receiver colour, damped chamber resonance, metal return and reflections.
  const metal=1420+1850*steel,f=bass*(1.16-.31*weight),latch=.016+.023*steel;
  let p=0;for(let i=0;i<Math.min(6000,src.length);i++)p=Math.max(p,Math.abs(src[i]));
  assert(p>.04);
  for(let i=0;i<n;i++){
   const j=i*ratio,b=j|0,t=i/rate;
   let a=(src[b]+(j-b)*(src[b+1]-src[b]))/p;
   dc+=.010*(a-dc); a-=dc;
   low+=.072*(a-low); edge+=.56*(a-edge);
   const resonance=Math.sin(2*Math.PI*f*t+1.1*(1-Math.exp(-t*350)))*Math.exp(-t*36);
   const r=t-latch;
   const click=r>0?Math.exp(-r*230)*(Math.cos(r*6.283*metal)+.63*Math.cos(r*10.91*metal)):0;
   const dry=(a+(.47+weight*.61)*low+(steel-.46)*.84*(a-edge))*Math.exp(-t*.52/tail);
   const arc=kind===7 ? .118*Math.sin(6.283*(555*t+136*(1-Math.exp(-22*t))))*Math.exp(-t*27)
      :kind===8 ? .097*Math.sin(6.283*(134*t+39*(1-Math.exp(-18*t))))*Math.exp(-t*11) : 0;
   y[i]=dry+(kind===7?0:.027)*click+body*resonance+arc;
  }
  let aa=0;
  const pcm=Buffer.alloc(n*2);
  const a1=Math.round((.009+weight*.007)*rate),a2=Math.round((.039+.028*steel)*rate);
  for(let i=n-1;i>=0;i--){
   const mix=y[i]+.127*(y[i-a1]||0)-.091*(y[i-a2]||0);
   const fade=Math.min(1,i/7)*Math.min(1,(n-i-1)/(.22*n));
   y[i]=Math.tanh(mix*1.35)*fade;
   peak=Math.max(peak,Math.abs(y[i]));
   if(i<1920)aa+=y[i]*y[i];
  }
  const gain=Math.min(.87/peak,(kind===2||kind===3?.24:.19)/Math.sqrt(aa/1920));
  for(let i=0;i<n;i++)pcm.writeInt16LE(Math.round(y[i]*gain*32767),i*2);
  bank.push(word(n),pcm);
  distinct.add(pcm.toString('base64',0,1024));
  if(!style&&!k)demo.push(pcm,Buffer.alloc(12000));
 }
}
assert.equal(distinct.size,267);
const data=Buffer.concat(bank);
fs.writeFileSync(target,data);
const sound=Buffer.concat(demo);
fs.writeFileSync(path.join(root,'Preview.wav'),Buffer.concat([Buffer.from('RIFF'),word(sound.length+36),Buffer.from('WAVEfmt '),word(16),word(65537),word(rate),word(rate*2),word(1048578),Buffer.from('data'),word(sound.length),sound]));
console.log('PASS',distinct.size,'unique attacks from',masters.length*3,'takes. Bytes:',data.length);
