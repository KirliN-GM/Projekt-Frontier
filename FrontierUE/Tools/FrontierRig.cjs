// Reproduce the original five-role Unity FGP1 archive. The current playable
// catalog, including shotguns, is built separately by FrontierArms.h.
// node Tools/FrontierRig.cjs [--check] [--assets path/to/Unity/Assets]
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {assets, readMesh} = require('./Meshes.cjs');
const data = path.resolve(__dirname, '../Content/FrontierData');
const output = path.join(data, 'RigWeapons.bin');
const campaign = require(path.join(data, 'Campaign.json'));
const archiveKinds = [0,1,2,5,7];
const weapons = campaign.weapons.filter(w => w.playable && archiveKinds.includes(w.category));
const unit = x => Math.round(x*65535);
const signed = x => Math.round(x*32767);

// Original binary contract. Quantize each original vertex,
// never an outline. No generated file contains machine paths or user inventory.
function model(def, source) {
    const {id,category} = def;
    assert(/^[a-zA-Z0-9]{1,19}$/.test(id));
    assert(archiveKinds.includes(category));
    const mesh = readMesh({id,source:path.relative(assets,path.join(source,'FrontierGear','Models',id+'.asset'))});
    const {n,total,extent,center,indices,width,values} = mesh;
    assert(n<8192 && total<49152 && total%3===0);
    const dir = id==='Cyclone' ? -1 : 1;
    const end = center[2]*dir+extent[2];
    let low = Infinity, high = -Infinity;
    for (let i=0; i<n; i++) {
        const [,y,z] = values(0,i);
        if (end-z*dir<.001) {
            low=Math.min(low,y);
            high=Math.max(high,y);
        }
    }
    const bore = (low+high)*.5;
    const header = Buffer.alloc(32);
    header.write(id,0,'ascii');
    header.writeUInt16LE(n,20);
    header.writeUInt16LE(total,22);
    header.writeUInt16LE(category,24);
    extent.forEach((value,i)=>header.writeUInt16LE(Math.round(value*20000),26+2*i));
    const vertices=Buffer.alloc(n*16), faces=Buffer.alloc(total*2);
    for(let i=0; i<n; ++i) {
        const [x,y,z] = values(0,i), [nx,ny,nz] = values(1,i), [u,v] = values(4,i);
        const j=i*16;
        // Front end at 0, rear at 1. Width and height have independent scales.
        vertices.writeUInt16LE(unit((end-z*dir)/(2*extent[2])),j);
        vertices.writeInt16LE(signed((x-center[0])*dir/extent[0]),j+2);
        vertices.writeInt16LE(signed((y-bore)/(2*extent[1])),j+4);
        vertices.writeInt16LE(signed(nz*dir),j+6);
        vertices.writeInt16LE(signed(nx*dir),j+8);
        vertices.writeInt16LE(signed(ny),j+10);
        vertices.writeUInt16LE(unit(u),j+12);
        vertices.writeUInt16LE(unit(1-v),j+14);
    }
    for(let j=0; j<total; j++) {
        const index=indices.readUIntLE(width*j,width);
        assert(index<n);
        faces.writeUInt16LE(index,2*j);
    }
    return Buffer.concat([header,vertices,faces]);
}
function build(source=assets) {
    const header = Buffer.alloc(8);
    header.write('FGP1',0,'ascii');
    header.writeUInt32LE(weapons.length,4);
    return Buffer.concat([header,...weapons.map(w=>model(w,source))]);
}
if(require.main===module) {
    const args=process.argv.slice(2);
    const check = args[0]==='--check';
    if(check) args.shift();
    assert(args.length===0 || (args.length===2 && args[0]==='--assets'));
    const bytes=build(args[1] ? path.resolve(args[1]) : assets);
    if(check) assert(bytes.equals(fs.readFileSync(output)), 'Regenerate RigWeapons.bin from the Unity profiles');
    else fs.writeFileSync(output,bytes);
    console.log('FrontierRig:',weapons.length,'archived profiles,',bytes.length,'bytes');
}
module.exports={build,output,weapons};
