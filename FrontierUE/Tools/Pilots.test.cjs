// Run node --test FrontierUE/Tools/Pilots.test.cjs
'use strict';
const fs = require('node:fs');
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { build, serialize, output } = require('./Pilots.cjs');
const campaign = require('../Content/FrontierData/Campaign.json');
const { pilots } = require('../Content/FrontierData/Pilots.json');
const close = (x,y,eps=.00002)=>assert(Math.abs(x-y)<eps,x+' != '+y);
function vector(v) {
    assert(Array.isArray(v));
    assert.equal(v.length,3);
    assert(v.every(Number.isFinite));
}
test('five Unity pilots plus the native UE Breacher have reproducible poses',()=>{
    assert(fs.readFileSync(output,'utf8').replace(/\r\n/g,'\n')===serialize(build()));
    assert.equal(pilots.length,6);
    for(const [id,p] of pilots.entries()){
        assert.equal(id,p.id);
        assert.equal(p.namePL,campaign.classes[id].namePL);
        assert.equal(p.weapon,campaign.classes[id].weapon);
    }
});
test('all animated groups have usable pivots, bounded primitives and valid materials',()=>{
    for(const p of pilots){
        const groups = ['body','head','armL','armR','legL','legR','weapon'];
        if(p.id===4) groups.push('rotor');
        assert.deepEqual(new Set(p.parts.map(part=>part.kind)),new Set(groups));
        assert.deepEqual(new Set(Object.keys(p.pivots)),new Set(groups));
        Object.values(p.pivots).forEach(vector);
        vector(p.muzzle);
        for(const part of p.parts){
            assert(['Cube','Sphere','Cylinder'].includes(part.shape));
            vector(part.p);
            vector(part.s);
            vector([part.yaw,part.pitch,part.roll]);
            assert(part.s.every(v=>v>0 && v<1));
            const [x,y,z]=part.p;
            assert(Math.abs(x)<.75 && y>0 && y<2.1 && z>-.5 && z<1.25);
            assert.match(part.color,/^[0-9A-F]{6}$/);
        }
        // Keep the proxies small enough for a preview map on mobile.
        assert(p.parts.length<150);
    }
});
test('original skeleton measures from the deck and Titan overrides the shared joint locations',()=>{
    for(const p of pilots){
        const {head,armR,armL,legR,legL}=p.pivots;
        const heavy=p.id===4 || p.id===5;
        close(head[1],heavy?1.75111:1.71359);
        close(armR[0],heavy?.30:.22816);
        close(armL[0],-armR[0]);
        close(legR[0],heavy?.138:.10437);
        close(legL[0],-legR[0]);
        for(const name of ['legL','legR']){
            const sole=p.parts.filter(part=>part.kind===name && part.shape==='Cube' && part.p[1]<.05);
            assert.equal(sole.length,1);
            close(sole[0].p[1]-sole[0].s[1]/2,0);
        }
    }
});
test('the firing hand is on the grip and all muzzle distances agree with the original emitters',()=>{
    const tips=[.76,.53,.36,.56,.782,.5];
    for(const p of pilots){
        const grip=p.pivots.weapon;
        const hand=p.parts.find(part=>part.kind==='armR' && part.shape==='Sphere' && part.p[2]>.35);
        assert.deepEqual(hand.p,grip);
        close(p.muzzle[0],grip[0]);
        close(p.muzzle[1]-grip[1],p.id===4?-.18:.107);
        close(p.muzzle[2]-grip[2],tips[p.id]);
        const end = p.parts.filter(part=>part.kind==='weapon' || part.kind==='rotor')
            .map(part=>part.p[2]+(part.pitch===-90?part.s[1]:part.s[2])/2);
        close(Math.max(...end),p.muzzle[2],.0021);
    }
});
test('Cyclone has six evenly spaced barrel lights rotating about its bore',()=>{
    const pilot=pilots[4];
    const rotor=pilot.pivots.rotor;
    const lamps=pilot.parts.filter(part=>part.kind==='rotor' && part.p[2]>pilot.muzzle[2]-.001);
    assert.equal(lamps.length,6);
    for (const [i,lamp] of lamps.entries()) {
        close(lamp.p[0]-rotor[0],-.091*Math.sin(Math.PI*i/3));
        close(lamp.p[1]-rotor[1],.091*Math.cos(Math.PI*i/3));
        close(lamp.p[2]+lamp.s[1]/2,pilot.muzzle[2]);
        assert.equal(lamp.color,'08D9FD');
        assert.equal(lamp.pitch,-90);
    }
    assert(pilot.parts.some(part=>part.kind==='armR' && part.color==='EE6717'));
    assert(pilot.parts.some(part=>part.kind==='armL' && part.color==='B36F4C'));
});
