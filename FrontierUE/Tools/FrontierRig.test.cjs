// Run node --test Tools/FrontierRig.test.cjs. Checks the exported mesh catalog
// even on a machine without a Unity installation. See FrontierRig.cjs --check
// to validate it independently against the source meshes.
'use strict';
const fs = require('node:fs');
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { weapons, output } = require('./FrontierRig.cjs');

const catalog = fs.readFileSync(output);
function parse(data) {
    assert.equal(data.subarray(0,4).toString('ascii'),'FGP1');
    assert.equal(data.readUInt32LE(4),weapons.length);
    let at=8;
    const all=new Map();
    for(let i=0;i<weapons.length;++i) {
        const name = data.toString('ascii',at,at+20).split('\0')[0];
        assert(!all.has(name));
        const count=data.readUInt16LE(at+20);
        const indices=data.readUInt16LE(at+22);
        const kind=data.readUInt16LE(at+24);
        assert(count>=3 && count<8192 && indices%3===0 && indices>0 && indices<49152);
        const span=[30,26,28].map(offset=>data.readUInt16LE(at+offset)/100);
        assert(span.every(n=>n>0));
        at+=32;
        const verts=data.subarray(at,at+16*count);
        at+=16*count;
        const faces=data.subarray(at,at+2*indices);
        at+=2*indices;
        for(let j=0;j<indices;j++) assert(faces.readUInt16LE(j*2)<count,name);
        all.set(name,{verts,faces,kind,span,count,indices});
    }
    assert.equal(at,data.length);
    return all;
}

test('every equippable firearm has distinct indexed geometry',()=>{
    const models=parse(catalog);
    assert.equal(models.size,33);
    const shapes=new Set();
    for (const w of weapons) {
        const m=models.get(w.id);
        assert.equal(m.kind,w.category);
        const coords=Array.from({length:m.count},(_,i)=>m.verts.subarray(i*16,i*16+6));
        shapes.add(Buffer.concat(coords).toString('base64'));
        assert(m.indices/3<5000);
    }
    assert.equal(shapes.size,models.size);
});

test('each barrel terminates at the grip-relative socket and has finite normals',()=>{
    for (const [,m] of parse(catalog)) {
        const end=[];
        let stock=0;
        for(let i=0;i<m.count;++i){
            const z=m.verts.readUInt16LE(i*16)/65535;
            stock=Math.max(z,stock);
            const N=[6,8,10].map(j=>m.verts.readInt16LE(i*16+j)/32767);
            assert(Math.abs(Math.hypot(...N)-1)<.001);
            if(z*m.span[0]<.0999) end.push(m.verts.readInt16LE(i*16+4)/32767);
        }
        assert(end.length>0);
        assert(Math.abs(Math.min(...end)+Math.max(...end))<.001);
        assert.equal(stock,1);
    }
});

test('first-person weapon profiles leave space around the reticle at every pitch',()=>{
    for (const [,m] of parse(catalog)) {
        const roles = ({0:[2],1:[1],2:[0],5:[3,4],7:[4]})[m.kind];
        for (const role of roles) {
            const heavy=role===4;
            const front=heavy ? (m.kind===7?71.9:36) : [76,53,36,56][role];
            const rear=heavy ? -20.5 : role===2 ? -12.5 : -19.1;
            const width=heavy ? 30 : role===3 ? 16.6 : 9.6;
            // The camera and grip share the same pitch, so clearance is measured
            // in camera space. Allow additional room for recoil and turn.
            for(let i=0;i<m.count;++i) {
                const x=front-m.verts.readUInt16LE(16*i)/65535*(front-rear);
                const y=m.verts.readInt16LE(16*i+2)/32767*width*.5;
                const z=m.verts.readInt16LE(16*i+4)/32767*Math.min(heavy?28:21.4,m.span[2]*(heavy?1.12:.91))+(heavy?-18:10.7);
                for(const deg of [-26,0,6]){
                    const t=deg*Math.PI/180;
                    const ahead=(heavy?50:41)+x*Math.cos(t)-z*Math.sin(t)-3;
                    const right=(heavy?33:21)+y-4;
                    assert(ahead>10 && right/Math.max(ahead+6,1)>.05);
                }
            }
        }
    }
});

test('reject truncated catalogs and invalid vertex indices',()=>{
    assert.throws(()=>parse(catalog.subarray(0,catalog.length-1)));
    const copy=Buffer.from(catalog);
    copy.writeUInt16LE(65535,copy.length-2);
    assert.throws(()=>parse(copy));
});
