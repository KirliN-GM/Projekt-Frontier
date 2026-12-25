'use strict';
// Bake a tile of material data. R/G are tangent slopes, B encodes the
// variation of the coating and A the depth of cuts exposing the alloy.
// One linear sample supplies all four channels at every detail level.
const fs=require('node:fs'), path=require('node:path');
const size=1024, mask=size-1, count=size*size;
const address=(x,y)=>(y&mask)*size+(x&mask);
const sat=x=>Math.min(1,Math.max(0,x));
const lerp=(a,b,t)=>a+(b-a)*t, smooth=t=>t*t*(3-2*t);
let seed=0x5c71e6;
const rng=()=>{seed^=seed<<13;seed^=seed>>>17;seed^=seed<<5;return (seed>>>0)/4294967296};
function noise(cols,rows=cols){
    const tile=Float32Array.from({length:cols*rows},()=>rng()-.5);
    const at=(x,y)=>tile[(y&(rows-1))*cols+(x&(cols-1))];
    return (x,y)=>{
        const u=x*cols/size,v=y*rows/size,i=Math.floor(u),j=Math.floor(v);
        const s=smooth(u-i),t=smooth(v-j);
        return lerp(lerp(at(i,j),at(i+1,j),s),lerp(at(i,j+1),at(i+1,j+1),s),t);
    };
}
const broad=noise(8), patches=noise(32), grit=noise(128), pits=noise(512), brush=noise(32,512);
const height=new Float32Array(count), patina=new Float32Array(count), cuts=new Float32Array(count);
for(let y=0;y<size;y++)for(let x=0;x<size;x++){
    const i=address(x,y);
    const p=patches(x,y),g=grit(x,y),b=brush(x,y),f=pits(x,y);
    const coat=.5+.4*broad(x,y)+.41*p+.28*g+.3*f+.17*b+(rng()-.5)*.19;
    patina[i]=sat(coat);
    height[i]=.38*g+.26*f+.11*b+.25*p+.13*(rng()-.5);
    cuts[i]=sat((.16-coat)*5.5);
}
function scar(cx,cy,angle,len,radius,depth){
    const c=Math.cos(angle),s=Math.sin(angle);
    for(let k=0;k<len;k+=.64){
        const offset=(rng()-.5)*radius*.56;
        const x=cx+k*c+offset*s,y=cy+k*s-offset*c;
        const r=radius*(.24+.76*Math.sin(Math.PI*k/len)), d=depth*(.55+.45*rng());
        for(let v=Math.floor(y-r);v<=Math.ceil(y+r);v++)for(let u=Math.floor(x-r);u<=Math.ceil(x+r);u++){
            const i=address(u,v);
            const f=sat((r-Math.hypot(u-x,v-y))*.92+.28)*d;
            cuts[i]=Math.max(cuts[i],f);
        }
    }
}
for(let n=0;n<540;n++){
    const x=rng()*size,y=rng()*size,a=rng()*Math.PI*2;
    const length=3+Math.pow(rng(),4)*68;
    for(let k=0;k<1+Math.floor(rng()*4);k++)
        scar(x+(rng()-.5)*18,y+(rng()-.5)*18,a+.14*rng(),length*(.55+rng()),.7+rng()*1.25,.25+.75*rng());
}
for(let n=0;n<3600;n++){
    scar(rng()*size,rng()*size,rng()*Math.PI*2,1.3+rng()*4,.8+rng()*2,rng());
}
for(let i=0;i<count;i++)height[i]-=cuts[i]*.72;
const tga=Buffer.alloc(18+count*4);
tga[2]=2;tga.writeUInt16LE(size,12);tga.writeUInt16LE(size,14);tga[16]=32;tga[17]=40;
const toByte=v=>Math.round(sat(v)*255);
for(let y=0;y<size;y++)for(let x=0;x<size;x++){
    const i=address(x,y),p=18+i*4;
    const dx=height[address(x-1,y)]-height[address(x+1,y)];
    const dy=height[address(x,y-1)]-height[address(x,y+1)];
    tga[p]=toByte(patina[i]);tga[p+1]=toByte(.5+.81*dy);
    tga[p+2]=toByte(.5+.81*dx);tga[p+3]=toByte(cuts[i]);
}
const folder=path.join(__dirname,'..','Saved','PilotSurface');
fs.mkdirSync(folder,{recursive:true});
fs.writeFileSync(path.join(folder,'T_OperatorWear.tga'),tga);
console.log('T_OperatorWear',size,'edge samples',cuts.reduce((n,x)=>n+(x>.25),0));
