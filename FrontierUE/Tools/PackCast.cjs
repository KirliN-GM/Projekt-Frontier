// Offline processing for four additional pilots. Inputs: raw stereo studio WAV
// with timed dialogue JSON per reel. Outputs: read-only, localized PVA1 banks.
// node PackCast.cjs <reel-directory>   or   node PackCast.cjs --verify
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const script=require('./PilotVoice.json'),hash=require('node:crypto');
const folder=path.join(__dirname,'../Content/FrontierData');
const actions=['power','reload','kill','dodge','hurt','fire'];
const rate=22050, sourceRate=48000;
const voices=['Grom','Luz','Lila','Major'];
const rows=(id,en)=>actions.flatMap(k=>script[id][k].map(row=>row[en]));
const number=(n,b=4)=>{const a=Buffer.alloc(b);a.writeUIntLE(n,0,b);return a};
const caption=(raw,v)=>v>=2?raw.replace('Oberwałem!','Oberwałam!'):raw;
const digest=new Set();
let total=0,lo=4,hi=0,quiet=1e5,max=0;
function check(pcm,key) {
  assert.ok(pcm.length>=rate/2 && pcm.length<=rate*8 && pcm.length%2===0,key+' length');
  let power=0,peak=0,active=0;
  for(let i=0;i<pcm.length;i+=2){
    let x=Math.abs(pcm.readInt16LE(i));
    peak=Math.max(peak,x);power+=x*x;if(x>220)++active;
  }
  const rms=Math.sqrt(power*2/pcm.length),sec=pcm.length/(2*rate);
  assert.ok(peak<=30000 && rms>=1600 && rms<=5000 && active>=pcm.length/16,key+' levels '+[sec,peak,rms,active]);
  lo=Math.min(lo,sec);hi=Math.max(hi,sec);quiet=Math.min(quiet,rms);max=Math.max(max,peak);total+=sec;
  const sha=hash.createHash('sha256').update(pcm).digest('hex');
  assert.ok(!digest.has(sha),key+' duplicate');digest.add(sha);
}
function encode(dir,v,en,group) {
  const name=((v===1&&!en)?'w':'v')+v+en+group;
  const reel=path.join(dir,name);
  const cues=JSON.parse(fs.readFileSync(path.join(reel,'timing.json'),'utf8'));
  assert.equal(cues.length,36);
  const wav=fs.readFileSync(path.join(reel,'pilot.wav'));
  assert.equal(wav.readUInt16LE(20),1);assert.equal(wav.readUInt16LE(22),2);
  assert.equal(wav.readUInt32LE(24),sourceRate);assert.equal(wav.readUInt16LE(34),16);
  assert.equal(wav.readUInt32LE(40),wav.length-44);
  const n=(wav.length-44)/4;
  const mono=new Float32Array(n);
  for(let j=0;j<n;++j)mono[j]=(wav.readInt16LE(44+4*j)+wav.readInt16LE(46+4*j))*.5;
  const env=Array.from({length:Math.floor(n/480)},(_,i)=>{
    let e=0;for(let j=i*480;j<(i+1)*480;++j)e+=mono[j]**2;return Math.sqrt(e/480)
  });
  const cuts=[0];
  for(let i=1;i<cues.length;++i){
    const mid=Math.round(50*(cues[i-1].end+cues[i].start));
    let best=Infinity,at=-1;
    for(let j=mid-35;j<=mid+35;j++){
      let loss=Math.abs(j-mid)*.75;
      for(let d=-7;d<=7;d++)loss+=env[j+d]*(8-Math.abs(d))/8;
      if(loss<best){best=loss;at=j}
    }
    if(best>500)console.warn(name,i,'inspect gap',at,best.toFixed());
    cuts.push(at);
  }
  cuts.push(env.length);
  return cues.map(({text},i)=>{
    const key=name+'-'+i;
    assert.equal(text,caption(rows(group*3+Math.floor(i/12),en)[i%12],v));
    const a=cuts[i],b=cuts[i+1],peak=Math.max(...env.slice(a,b));
    const gate=Math.max(42,peak*.012);
    let l=a,r=b;
    while(l<b&&env[l]<gate)l++;
    while(r>a&&env[r-1]<gate)r--;
    if(r-l<32||l-a<4||b-r<5||r-l>344||peak<330)console.warn('inspect',key,text,l-a,r-l,b-r,peak.toFixed());
    assert.ok(r-l>=17 && peak>=120,key+' missing '+text);
    l=Math.max(a,l-8);r=Math.min(b,r+13);
    // Gentle timbre shaping. Avoid the historic synthetic helmet echo.
    const speed=Math.max([.929,1.005,1.018,.955][v],(r-l)/393);
    const length=Math.floor((r-l)*rate/(100*speed));
    const wave=new Float32Array(length);
    let bass=0,dc=0,sum=0;
    for(let j=0;j<length;j++){
      const x=l*480+j*sourceRate*speed/rate;
      let y=0,w=0;
      for(let k=Math.floor(x)-11;k<=Math.floor(x)+12;k++){
        const d=k-x,h=.415*Math.PI*d;
        const t=(.5+.5*Math.cos(Math.PI*d/12))*(h===0?1:Math.sin(h)/h);
        y+=t*(mono[k]||0);w+=t;
      }
      y/=w;dc+=.018*(y-dc);y-=dc;bass+=.083*(y-bass);
      y=(y+[.31,.03,-.05,.10][v]*bass)*Math.min(1,j/140,(length-j-1)/220);
      wave[j]=y;sum+=y*y;
    }
    const gain=3600/Math.sqrt(sum/length);
    const pcm=Buffer.alloc(length*2);
    for(let j=0;j<length;j++)pcm.writeInt16LE(Math.round(28500*Math.tanh(gain*wave[j]/28500)),j*2);
    return pcm;
  })
}
function verify(data,role,en,name){
  assert.equal(data.toString('ascii',0,4),'PVA1');
  assert.deepEqual([...data.subarray(4,8)],[role,en,4,12]);let offset=8;
  for(const [i,t] of rows(role,en).entries()){
    const n=data.readUInt16LE(offset);offset+=2;
    assert.equal(data.toString('utf8',offset,offset+n),t);offset+=n;
    for(let v=0;v<4;v++){
      const size=data.readUInt32LE(offset);offset+=4;
      check(data.subarray(offset,offset+size),name+'-'+i+'-'+voices[v]);offset+=size;
    }
  }
  assert.equal(offset,data.length);
}
assert.ok(process.argv[2],'Supply reel directory or --verify');
const files=new Map();
for(let en=0;en<2;++en)for(let g=0;g<2;++g){
  const audio=process.argv[2]==='--verify'?null:voices.map((_,v)=>encode(process.argv[2],v,en,g));
  for(let idx=0;idx<3;++idx){
    const role=g*3+idx,name='Cast'+(en?'EN':'PL')+role+'.bin',out=path.join(folder,name);
    if(audio){
      const parts=[Buffer.from('PVA1'),Buffer.from([role,en,4,12])];
      rows(role,en).forEach((line,i)=>{
        const title=Buffer.from(line);parts.push(number(title.length,2),title);
        for(const clips of audio){const pcm=clips[idx*12+i];parts.push(number(pcm.length),pcm)}
      });
      files.set(out,Buffer.concat(parts));
    }
    verify(files.get(out)??fs.readFileSync(out),role,en,name);
  }
}
assert.equal(digest.size,576);
for(const [out,buf] of files)fs.writeFileSync(out,buf);
console.log('PASS 12 banks, 576 distinct clips, '+total.toFixed(2)+'s, '+lo.toFixed(2)+'..'+hi.toFixed(2)+'s, min RMS '+quiet.toFixed()+', peak '+max);
