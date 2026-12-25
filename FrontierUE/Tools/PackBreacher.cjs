'use strict';
// Process the six existing studio recordings. No voice synthesis.
// node PackBreacher.cjs <parent of PLNova, PLAtlas, PLEcho, ENNova, ENAtlas, ENEcho>
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const script=require('./PilotVoice.json')[5];
const rate=22050,sr=48000,step=3.3;
const actions=['power','reload','kill','dodge','hurt','fire'];
function number(n,size=4){const b=Buffer.alloc(size);b.writeUIntLE(n,0,size);return b}
function split(key){
 const dir=path.resolve(process.argv[2],key);
 const wav=fs.readdirSync(dir).filter(x=>x.endsWith('.wav'));assert.equal(wav.length,1);
 const src=fs.readFileSync(path.join(dir,wav[0]));
 assert.equal(src.readUInt16LE(20),1);assert.equal(src.readUInt16LE(22),2);
 assert.equal(src.readUInt32LE(24),sr);assert.equal(src.readUInt16LE(34),16);
 assert.equal(src.readUInt32LE(40),sr*4*12*step);
 const mono=Float64Array.from({length:(src.length-44)/4},(_,i)=>(src.readInt16LE(44+4*i)+src.readInt16LE(46+4*i))/2);
 const energy=Array.from({length:3960},(_,i)=>{let sum=0;for(let j=i*480;j<(i+1)*480;++j)sum+=mono[j]**2;return Math.sqrt(sum/480)});
 const cuts=[0];for(let i=1;i<12;i++){
   let best=Infinity,at=-1; for(let j=330*i-34;j<=330*i+30;j++){
     let cost=Math.abs(j-330*i)*.6; for(let k=j-8;k<=j+8;k++)cost+=energy[k];
     if(cost<best){at=j;best=cost}
   }
   cuts.push(at);
 }
 cuts.push(3960);
 const regions=[];
 let clips=Array.from({length:12},(_,i)=>{
   const a=cuts[i],b=cuts[i+1];let left=a,right=b;
   const gate=Math.max(80,Math.max(...energy.slice(a,b))*.018);
   while(left<b&&energy[left]<gate)left++;
   while(right>a&&energy[right-1]<gate)right--;
   regions.push((left-a)+'/'+(right-left)+'/'+(b-right));
   assert.ok(right-left>22,key+' '+i+' missing');
   left=Math.max(a,left-11);right=Math.min(b,right+16);
   const length=Math.floor((right-left)*rate/100);
   const data=new Float64Array(length);
   let peak=0,sum=0,active=0;
   // Windowed-sinc lowpass and sample-rate conversion for the UE mono mixer.
   for(let j=0;j<length;j++){
     const x=left*480+j*sr/rate;let y=0,w=0;
     for(let k=Math.floor(x)-15;k<=Math.floor(x)+16;++k){
       const d=k-x,h=.43*Math.PI*d;
       const t=(.5+.5*Math.cos(Math.PI*d/16))*(h===0?1:Math.sin(h)/h);
       y+=t*(mono[k]||0);w+=t;
     }
     y=y/w*Math.min(1,j/150,(length-j-1)/265);
     peak=Math.max(peak,Math.abs(y));data[j]=y;
     if(energy[Math.floor(x/480)]>=gate){sum+=y*y;++active}
   }
   assert.ok(peak>100&&active>2000);
   const gain=Math.min(24480/peak,3800/Math.sqrt(sum/active));
   const pcm=Buffer.alloc(2*length);
   for(let j=0;j<length;j++)pcm.writeInt16LE(Math.round(data[j]*gain),2*j);
   // Recordings use a fixed time slot. Shorten only long internal pauses,
   // keeping word onsets, tails and pitch, with 8 ms fades into silence.
   const slices=[];
   let last=0;
   for(let j=left+10;j<right-10;){
    if(energy[j]>gate*.66){++j;continue}
    const begin=j;
    while(j<right-10&&energy[j]<=gate*.66)++j;
    if(j-begin<29)continue;
    const end=Math.round((begin+9-left)*rate/100);
    const start=Math.round((j-10-left)*rate/100);
    const fade=Math.round(rate*.008);
    for(let n=0;n<fade;n++){
     for(const pos of [end-1-n,start+n])pcm.writeInt16LE(Math.round(pcm.readInt16LE(pos*2)*n/fade),pos*2);
    }
    slices.push(pcm.subarray(2*last,2*end));last=start;
   }
   slices.push(pcm.subarray(2*last));
   const part=Buffer.concat(slices);
   assert.ok(part.length>=rate/2 && part.length<=rate*8);
   return part;
 });
 console.log(key,regions.join(' '));
 return clips;
}
for(const [lang,prefix] of ['PL','EN'].entries()){
 const banks=['Nova','Atlas','Echo'].map(v=>split(prefix+v));
 const parts=[Buffer.from('PVA1'),Buffer.from([5,lang,3,12])];
 actions.flatMap(a=>script[a]).forEach((lines,i)=>{
  const txt=Buffer.from(lines[lang],'utf8');
  parts.push(number(txt.length,2),txt);
  for(const bank of banks)parts.push(number(bank[i].length),bank[i]);
 });
 fs.writeFileSync(path.join(__dirname,'../Content/FrontierData/Pilot'+prefix+'5.bin'),Buffer.concat(parts));
}
