'use strict';
// Visual comparison of source geometry only. No UE post effects or material detail.
const fs=require('node:fs'),path=require('node:path');
const {deflateSync,crc32}=require('node:zlib');
const {load,detail,render}=require('./CreatureCards.cjs');
const ids=[20,31,43,45,46,47],models=load();
const tile=576,width=tile*2,height=tile*ids.length;
const pixels=Buffer.alloc(width*height*4);
ids.forEach((id,row)=>{
    const view=row===4?[.71,.42,.76]:[1,.74,.38];
    const low=models[id],high=detail(low);
    const options={tile,width,across:2,samples:2,view};
    render({...high,id:row*2},pixels,options);
    render({...low,id:row*2+1},pixels,options);
});
const scanlines=Buffer.alloc((width*3+1)*height);
for(let y=0;y<height;y++)for(let x=0;x<width;x++){
    const i=(y*width+x)*4,a=pixels[i+3]/255;
    const d=Math.hypot((x%tile)/tile-.5,(y%tile)/tile-.46);
    const panel=(x%tile<1||y%tile<1)?0:Math.min(1,1.2-d*1.12);
    for(let k=0;k<3;k++){
        const hue=[44,61,75][k]*panel;
        scanlines[y*(width*3+1)+1+x*3+k]=Math.round(a*pixels[i+2-k]+(1-a)*hue);
    }
}
function chunk(type,data) {
    const b=Buffer.alloc(data.length+12);
    b.writeUInt32BE(data.length);b.write(type,4);
    data.copy(b,8);
    b.writeUInt32BE(crc32(b.subarray(4,-4)),data.length+8);
    return b;
}
const hdr=Buffer.alloc(13);hdr.writeUInt32BE(width);hdr.writeUInt32BE(height,4);hdr[8]=8;hdr[9]=2;
const dir=path.join(__dirname,'../Saved/Fauna');
fs.mkdirSync(dir,{recursive:true});
fs.writeFileSync(path.join(dir,'LOD-B7.png'),Buffer.concat([
    Buffer.from('89504e470d0a1a0a','hex'),chunk('IHDR',hdr),chunk('IDAT',deflateSync(scanlines)),chunk('IEND',Buffer.alloc(0))
]));
console.log('Left LOD0, right LOD1. From top: '+ids.join(', '));
