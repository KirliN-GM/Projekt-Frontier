// node --test Tools/MapOne.test.cjs
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const test = require('node:test');
const child = require('node:child_process');
const root = path.resolve(__dirname,'..');
const {boxes,models,spawn} = require('../Content/FrontierData/MapOne.json');

test('Recreate the ship from Unity and validate the saved manifest',()=>{
    child.execFileSync(process.execPath,[path.join(__dirname,'MapOne.cjs'),'--check']);
    child.execFileSync(process.execPath,[path.join(__dirname,'MapOneDecks.cjs')]);
    assert.deepEqual(spawn,[0,1,11]);
    assert.deepEqual(new Set(boxes.map(b=>b.room)),new Set([1,2,3,4,5]));
    assert.equal(Object.keys(models).length,17);
    for(const id of Object.keys(models)) {
        const file=path.join(root,'Content/Frontier/MapOne',id+'.uasset');
        assert(fs.statSync(file).size>1024,id);
        assert.equal(fs.readFileSync(file).readUInt32LE(0),0x9e2a83c1,id);
    }
    assert.equal(fs.readFileSync(path.join(root,'Content/Maps/MapOne.umap')).readUInt32LE(0),0x9e2a83c1);
});

test('The entry pad and all four gate crossings connect to the final boss deck',()=>{
    // Use the rotated footprints of obstacles in world coordinates. Half-metre
    // clearance for a 48 cm capsule, excluding slopes, floors and lintels.
    const walls=boxes.filter(b=>b.solid && !b.pitch && b.p[1]+b.s[1]/2>0 &&
        b.p[1]-b.s[1]/2<4 && b.s[1]>.15).map(b=>({
            x:b.p[0],z:b.p[2],w:b.s[0]/2+.5,d:b.s[2]/2+.5,
            c:Math.cos(b.yaw*Math.PI/180),s:Math.sin(b.yaw*Math.PI/180)
        }));
    const sections=[[0,0,24,36],[48,8,11,18],[92,8,12,20],[140,8,14,22],[199,8,21,31]];
    const walkable=(x,z)=>sections.some(([cx,cz,w,d],i)=>i===0?Math.abs(x)<=23.5&&Math.abs(z)<=35.5:
        (Math.abs(x-cx)<=d&&Math.abs(z-cz)<=w-.5)||
        (x>=cx-d-7&&x<=cx-d&&Math.abs(z-cz)<=2));
    const key=(x,z)=>x*512+z;
    const visited=new Set(), queue=[[0,22]];
    for(let i=0;i<queue.length;i++){
        const [x,z]=queue[i];
        if(visited.has(key(x,z)))continue;
        if(!walkable(x/2,z/2))continue;
        if(walls.some(w=>{
            const dx=x/2-w.x,dz=z/2-w.z;
            return Math.abs(w.c*dx-w.s*dz)<w.w && Math.abs(w.s*dx+w.c*dz)<w.d;
        }))continue;
        visited.add(key(x,z));
        queue.push([x+1,z],[x-1,z],[x,z+1],[x,z-1]);
    }
    for (const x of [24,30,66,72,112,118,162,168,199])assert(visited.has(key(x*2,16)), 'Unreachable east offset '+x);
});
