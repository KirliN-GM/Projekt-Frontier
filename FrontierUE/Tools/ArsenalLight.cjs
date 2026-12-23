// Static illumination for Red Arsenal. Derived from RedArsenal.Spill16,
// RusthavenSite.Shadow and the ground branches of ArsenalSurface.shader.
// From the top-left, U = .5 + X/78, V = (Z+18)/650 in Unity metres.
// In UE use WorldPosition.Y / 7800 + .5, (WorldPosition.X + 1800) / 65000.
// RGB is a linear multiplier for floor colour. Import without sRGB. No alpha.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const map = require('../Content/FrontierData/Arsenal.json');
const assets = process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname, '../../Project Frontier/Assets');
const output = path.resolve(__dirname,'../Saved/LightData/ArsenalLights.tga');
const { abs, sin, cos, floor, ceil, min, max, round, PI } = Math;
const width = 512, height = 4096;
const xScale = width/78, zScale = height/650;
const uv = (x,z) => [.5+x/78, (z+18)/650];
const read = f=>fs.readFileSync(path.join(assets,f),'utf8').replace(/\r\n/g,'\n');
const unity = read('Campaign/Hangar/RedArsenal.cs');
const shader = read('Hangar/Resources/ArsenalSurface.shader');
const shadowCode = read('Campaign/Hangar/RusthavenSite.cs');
function spillFalloff(u,v) {return max(0,1-u*u-v*v)**2;}
function shoulder(c) {return c<=.70 ? c : 1-.30*Math.exp(-((c-.70)/.30));}

function build() {
    // Refuse to silently drift if the Unity shader or stamp math changes.
    assert(unity.includes('Max(0,1-u*u-v*v)') && unity.includes('color*(f*f)'));
    assert(shadowCode.includes('Abs(u*c-v*s)-w*.5f,Abs(u*s+v*c)-d*.5f'));
    assert(shader.includes('half3(.24,.26,.31)+lamp*1.6'));
    assert(shader.includes('half3(.21,.22,.24)+lamp*.99h') && shader.includes('1-.91h*shadow'));
    assert.equal(map.map,16);
    const count = width*height;
    const red = new Float32Array(count), green = new Float32Array(count), blue = new Float32Array(count);
    const dark = new Float32Array(count), concrete = new Uint8Array(count);
    const stats={spills:0, shadows:0, slabs:0, entry:0, gantries:0, fixtures:0, wallLights:0};
    // Rectangular bounds are conservative. The two axes have different pixel densities.
    function stamp(x,z,rx,rz,write) {
        const i0=max(0,floor((x+39-rx)*xScale)), i1=min(width,ceil((x+39+rx)*xScale));
        const j0=max(0,floor((z+18-rz)*zScale)), j1=min(height,ceil((z+18+rz)*zScale));
        for(let j=j0;j<j1;j++) {
            const v=(j+.5)/zScale-18-z;
            for(let i=i0;i<i1;i++) write(j*width+i,(i+.5)/xScale-39-x,v);
        }
    }
    function spill(x,z,w,d,r,g,b) {
        stats.spills++;
        stamp(x,z,w,d,(k,u,v)=>{
            const f=spillFalloff(u/w,v/d);
            red[k]=min(1,red[k]+r*f);
            green[k]=min(1,green[k]+g*f);
            blue[k]=min(1,blue[k]+b*f);
        });
    }
    function shadow(x,z,yaw,w,d,opacity,feather) {
        stats.shadows++;
        const a=yaw*PI/180, c=cos(a), s=sin(a);
        const rx=abs(c)*(w/2+feather)+abs(s)*(d/2+feather);
        const rz=abs(s)*(w/2+feather)+abs(c)*(d/2+feather);
        stamp(x,z,rx,rz,(k,u,v)=>{
            const distance=max(abs(u*c-v*s)-w/2,abs(u*s+v*c)-d/2);
            dark[k]=max(dark[k],opacity*min(1,1-distance/feather));
        });
    }

    for(const box of map.boxes) {
        const [x,y,z]=box.p,[w,h,d]=box.s;
        if(box.kind==='slab') {
            stats.slabs++;
            stamp(x,z,w/2,d/2,(k,u,v)=>{ if(abs(u)<=w/2 && abs(v)<=d/2) concrete[k]=1; });
            spill(x,z,w*.76,d*.82,...(box.color==='AFACA6'?[.47,.59,.86]:[.94,.82,.67]));
        } else if(box.kind==='wall' && h===3.2) {
            shadow(x,z,box.yaw,1.42,d,.94,1.55);
            if ((z-1)%8===0) {
                spill(x-Math.sign(x)*1.35,z,4.6,4.4,.07,.32,.78);
                stats.wallLights++;
            }
        } else if(box.kind==='wall' && h===3.06) {
            const angle=w<d?90:0, length=max(w,d);
            shadow(x,z,angle,length,.62,.98,.84);
            shadow(x+.43,z+.62,angle,length+.12,1.12,.62,.74);
        } else if(box.kind==='lamp' && y===2.5 && h===.114) {
            spill(x,z,2.7,3.1,.02,.19,.44);
        } else if(box.kind==='lamp' && y===.038 && w===.32) {
            spill(x,z,5.2,4.5,.12,.42,.48);
        } else if(box.kind==='hull' && w===3 && d===2.2) {
            stats.fixtures++;
            shadow(x,z,0,2.88,2.11,.95,.54);
            shadow(x+.32,z+.28*h,0,3.02,2.16,.56,.62);
        } else if(box.kind==='cover' && h===2.32 && box.solid) {
            shadow(x,z,0,w+.12,2.2,.96,.66);
            shadow(x+.64,z+.8,0,w,2.11,.71,.64);
        } else if(box.kind==='cover' && h===3.12 && box.solid) {
            shadow(x+1,z+1,0,13,4.8,.74,.72);
        } else if(box.kind==='trim' && y===.043 && w===.73 && d===.75) {
            shadow(x,z,0,.87,.88,.6,.37);
        } else if(box.kind==='debris' && box.color==='C4B492') {
            shadow(x,z,box.yaw,.27,.37,.54,.29);
        } else if(box.kind==='deck' && w===5.4) {
            stats.gantries++;
            shadow(x,z,0,5.63,34,.59,1.74);
            shadow(x,z,0,22,4.4,.69,1.4);
            for(const s of [-1,1]) for(const dir of [-1,1])
                spill(s*2.12,z+dir*13,5.23,9.6,.57,.44,.24);
        } else if(box.kind==='deck' && w===8.3) {
            spill(x,z,6.8,6.2,.18,.49,.95);
        }
    }
    for (const bay of map.bays) {
        if(bay.sector===1) continue;
        const id=Number(bay.name.split('.')[1]);
        assert(Number.isInteger(id));
        if((bay.sector*5+id*3)%4===2) spill(bay.p[0],bay.p[2],6.2,7.8,.27,.33,.54);
    }
    const arena=map.sectors.at(-1);
    for(const side of [-1,1]) for(let i=0;i<4;i++)
        spill(10*side,arena.start+7+i*17,10,12,...(i%2?[.81,.24,.09]:[.47,.54,.75]));
    // Explicit lights in the intake use their coordinates and colours directly from Unity.
    const intake=unity.slice(unity.indexOf('void Intake16()'),unity.indexOf('void Wing16('));
    for (const m of intake.matchAll(/Spill16\(([-.,0-9f ]+),new Color\(([-.,0-9f ]+)\)\);/g)) {
        const values=(m[1]+','+m[2]).split(',').map(parseFloat);
        assert.equal(values.length,7);
        spill(...values);
        stats.entry++;
    }
    assert.equal(stats.entry,7);
    assert.equal(stats.gantries,5);
    assert.equal(stats.slabs,32);
    // Uncompressed TGA, top-left origin, 24-bit BGR. Values are linear, not gamma encoded.
    const pixels=Buffer.alloc(18+count*3);
    pixels[2]=2;
    pixels.writeUInt16LE(width,12);
    pixels.writeUInt16LE(height,14);
    pixels[16]=24;
    pixels[17]=0x20;
    for(let i=0;i<count;i++) {
        const slab=concrete[i], attenuation=(1-.91*dark[i])*255, gain=slab?.99:1.6;
        pixels[18+i*3]=round(attenuation*shoulder((slab?.24:.31)+blue[i]*gain));
        pixels[19+i*3]=round(attenuation*shoulder((slab?.22:.26)+green[i]*gain));
        pixels[20+i*3]=round(attenuation*shoulder((slab?.21:.24)+red[i]*gain));
    }
    return {pixels,stats};
}

if(require.main===module) {
    const {pixels,stats}=build();
    const args=process.argv.slice(2);
    if(args.length) {
        assert.deepEqual(args,['--check']);
        assert(fs.readFileSync(output).equals(pixels),'Stale TGA. Regenerate with ArsenalLight.cjs');
    } else {
        fs.mkdirSync(path.dirname(output),{recursive:true});
        fs.writeFileSync(output,pixels);
    }
    console.log('Arsenal illumination',width,height,stats);
}
module.exports={build,uv,spillFalloff,shoulder,width,height,output};
