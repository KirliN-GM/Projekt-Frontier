// Run from FrontierUE with node Tools/ColonyRender.cjs (Node 22.2 or newer).
// Software preview of the staged triangle packets. No editor, renderer, GPU,
// player state or image inputs. The colour model is a Lambert approximation,
// not Unreal's material system, shadowing, exposure or post-processing.
'use strict';
const fs=require('node:fs');
const path=require('node:path');
const zlib=require('node:zlib');
const assert=require('node:assert/strict');
const {PI,sin,cos,min,max,ceil,floor,round,abs,pow}=Math;
const root=path.resolve(__dirname,'..');
const data=name=>fs.readFileSync(path.join(root,'Content','FrontierData',name));
const source=fs.readFileSync(path.join(root,'Source','Frontier','FrontierColony.cpp'),'utf8');
const colors=[...source.matchAll(/\{(0x\w+),(0x\w+),(0x\w+),0x\w+,([.\d]+)f,[.\d]+f\},? +\/\/ (.+)/g)];
assert.equal(colors.length,14,'expected climate table');
const lamps=source.match(/constexpr uint32 RGB\[\]=\{(.+?)\};/)[1].split(',').map(Number);
const width=448,height=252,gutter=6;
const W=(width+gutter)*4+gutter*3,H=(height+gutter)*7+gutter;
const rgb=Buffer.alloc((3*W+1)*H,0);
const channel=(value,i)=>(Number(value)>>(16-i*8))&255;
const [key,fill]=[[-63,-31],[-28,148]].map(([p,y])=>{
    p*=PI/180;y*=PI/180;
    return [-cos(p)*cos(y),-cos(p)*sin(y),-sin(p)];
});
const pitch=55*PI/180,cp=cos(pitch),sp=sin(pitch);
const lens=height/(.5808462198080815*2),near=.08;
const cameraSamples=[
    [15,123],[34,225],[22,136],[11,211],[18,167],[18,233],[13,197],
    [16,277],[12,345],[18,314],[6,172],[118,304],[64,305],[63,327]
];

function routes(){
    const b=data('ColonyRoutes.bin'), result={};
    assert.equal(b.toString('ascii',0,4),'FCR5');
    let at=4;
    const int=()=>b.readUInt32LE((at+=4)-4);
    for(let id=2;id<=16;id++){
        assert.equal(int(),id);int();
        result[id]=Array.from({length:int()},()=>[b.readInt16LE((at+=2)-2)*.01,b.readInt16LE((at+=2)-2)*.01]);
        for(let n=int();n>0;n--){
            at+=12;
            const pl=int();at+=pl;
            const en=int();at+=en+4;
        }
        const side=int();at+=side*12;
        const posts=int();at+=posts*12;
    }
    assert.equal(at,b.length);return result;
}

// Homogeneous clipping of the projected deck slabs against the camera plane
// is needed on several maps where a single face spans an entire sector.
function raster(target,depth,a,b,c){
    const x0=width/2+lens*a.x/a.d,y0=height/2+lens*a.y/a.d;
    const x1=width/2+lens*b.x/b.d,y1=height/2+lens*b.y/b.d;
    const x2=width/2+lens*c.x/c.d,y2=height/2+lens*c.y/c.d;
    const area=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0);
    // Negative signed area in screen space is front-facing in Unreal.
    if(area>=-1.e-6)return;
    const left=max(0,ceil(min(x0,x1,x2))),right=min(width-1,floor(max(x0,x1,x2)));
    const top=max(0,ceil(min(y0,y1,y2))),bottom=min(height-1,floor(max(y0,y1,y2)));
    if(left>right||top>bottom)return;
    for(let y=top;y<=bottom;y++)for(let x=left;x<=right;x++){
        const s=((x1-x)*(y2-y)-(x2-x)*(y1-y))/area;
        const t=((x2-x)*(y0-y)-(x0-x)*(y2-y))/area;
        const k=1-t-s;
        if(s<-.00001||t<-.00001||k<-.00001)continue;
        const i=x+y*width,aa=s/a.d,bb=t/b.d,cc=k/c.d,di=aa+bb+cc;
        if(di<=depth[i])continue;
        depth[i]=di;
        target[3*i]=round((a.r*aa+b.r*bb+c.r*cc)/di);
        target[3*i+1]=round((a.g*aa+b.g*bb+c.g*cc)/di);
        target[3*i+2]=round((a.b*aa+b.b*bb+c.b*cc)/di);
    }
}
function clip(target,depth,a,b,c){
    if(a.d<near&&b.d<near&&c.d<near)return;
    if(a.d>=near&&b.d>=near&&c.d>=near)return raster(target,depth,a,b,c);
    const out=[];
    let prev=c;
    for(const v of [a,b,c]){
        if((prev.d<near)!==(v.d<near)){
            const f=(near-prev.d)/(v.d-prev.d),g=1-f;
            out.push({x:g*prev.x+f*v.x,y:g*prev.y+f*v.y,d:near,r:g*prev.r+f*v.r,g:g*prev.g+f*v.g,b:g*prev.b+f*v.b});
        }
        if(v.d>=near)out.push(v);
        prev=v;
    }
    for(let i=2;i<out.length;i++)raster(target,depth,out[0],out[i-1],out[i]);
}

function shot(b,id,route,position){
    const [,sun,bounce,fog,intensity]=colors[id-2];
    const [lateral,floorZ]=route[round(position*2)];
    const pixels=new Uint8ClampedArray(width*height*3),depth=new Float32Array(width*height);
    let at=0;
    const int=()=>b.readUInt32LE((at+=4)-4);
    const solids=int();at+=36*solids;
    for(let n=int();n>0;n--){
        const sector=b[at++],cut=b[at++],light=b[at++];at++;
        const v=int(),k=int();
        const under=floorZ<2.35&&abs(lateral)<7.3&&abs(position-50*sector-25)<13.3;
        const start=at;at+=18*v;
        const index=at;at+=2*k;
        if(cut===1||cut===2&&under)continue;
        const vertices=Array(v);
        for(let i=0;i<v;i++){
            const p=start+18*i;
            const forward=b.readInt32LE(p)*.001-position+8;
            const x=b.readInt32LE(p+4)*.001-lateral;
            const z=b.readInt32LE(p+8)*.001-floorZ-14;
            const y=-forward*sp-z*cp,d=forward*cp-z*sp;
            const dot=dir=>max(0,(b.readInt8(p+12)*dir[0]+b.readInt8(p+13)*dir[1]+b.readInt8(p+14)*dir[2])/127);
            const keyTerm=.34*intensity*dot(key),fillTerm=.28*dot(fill);
            function shade(i){
                if(light)return channel(lamps[light],i);
                const power=.12+keyTerm*pow(channel(sun,i)/255,2.2)+fillTerm*pow(channel(bounce,i)/255,2.2);
                return b[p+15+i]*pow(power,1/2.2);
            }
            vertices[i]={x,y,d,r:shade(0),g:shade(1),b:shade(2)};
        }
        const vertex=p=>vertices[b.readUInt16LE(index+2*p)];
        for(let i=0;i<k;i+=3)clip(pixels,depth,vertex(i),vertex(i+1),vertex(i+2));
    }
    assert.equal(at,b.length);
    let missed=0,solid=0,center=0;
    const average=[0,0,0];
    for(let i=0;i<width*height;i++){
        if(!depth[i]){
            for(let c=0;c<3;c++)pixels[3*i+c]=channel(fog,c);
            missed++;
            continue;
        }
        const x=i%width,y=floor(i/width);
        if(abs(x-width/2)<width/6&&abs(y-height/2)<height/5){
            center++;
            if(depth[i]>1/6)solid++;
        }
        for(let c=0;c<3;c++)average[c]+=pixels[3*i+c];
    }
    const pct=n=>(100*n/depth.length).toFixed(2);
    console.log(id,colors[id-2][5].trim(),position+'m','background '+pct(missed)+'%', 'near occlusion '+(100*solid/center).toFixed(1)+'%','RGB',average.map(c=>round(c/depth.length)).join(' '));
    if(!(center>1000&&solid/center<.4&&missed<depth.length*.35)){
        console.error('Missing floor or obscured camera on map '+id+' at '+position+'m');
        process.exitCode=1;
    }
    return pixels;
}

function compose(pixels,id,side){
    const left=(id%2)*(2*width+3*gutter)+gutter+side*(width+gutter);
    const top=floor((id-2)/2)*(height+gutter)+gutter;
    for(let y=0;y<height;y++){
        const offset=(y+top)*(3*W+1)+1+3*left;
        rgb.set(pixels.subarray(3*y*width,3*(y+1)*width),offset);
    }
    // Page furniture is isolated from geometry in the upper outer margin.
    const digits=[0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf];
    for(let y=0;y<14;y++)for(let x=0;x<18;x++){
        const col=floor((x-2)/2),row=floor((y-2)/2);
        const number=col<3?floor(id/10):id%10;
        const lit=col>=0&&col<7&&col!==3&&row>=0&&row<5&&digits[number]&(1<<(14-row*3-col%4));
        const start=(top+y)*(3*W+1)+1+3*(left+x);
        rgb.fill(lit?240:14,start,start+3);
    }
}
function png(){
    function chunk(tag,body){
        const t=Buffer.from(tag);
        const header=Buffer.alloc(4),end=Buffer.alloc(4);
        header.writeUInt32BE(body.length);
        end.writeUInt32BE(zlib.crc32(body,zlib.crc32(t)));
        return Buffer.concat([header,t,body,end]);
    }
    const header=Buffer.alloc(13);
    header.writeUInt32BE(W,0);header.writeUInt32BE(H,4);header[8]=8;header[9]=2;
    return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),chunk('IDAT',zlib.deflateSync(rgb)),chunk('IEND',Buffer.alloc(0))]);
}
const track=routes();
for(let id=2;id<=15;id++){
    const packet=data('Colony'+String(id).padStart(2,'0')+'.bin');
    assert.equal(packet.toString('ascii',0,4),'FCO5');
    assert.equal(packet.readUInt32LE(4),id);
    const geometry=zlib.inflateSync(packet.subarray(12),{maxOutputLength:48*1024*1024});
    assert.equal(geometry.length,packet.readUInt32LE(8));
    cameraSamples[id-2].forEach((metres,side)=>compose(shot(geometry,id,track[id],metres),id,side));
}
const output=path.resolve(root,'Saved','ColonySurvey.png');
fs.mkdirSync(path.dirname(output),{recursive:true});
fs.writeFileSync(output,png());
console.log(output);
