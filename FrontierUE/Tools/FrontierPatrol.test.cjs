// node --test Tools/FrontierPatrol.test.cjs
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const test = require('node:test');
const {boxes} = require('../Content/FrontierData/MapOne.json');
const {maps, enemies} = require('../Content/FrontierData/Campaign.json');
const assets = process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname, '../../Project Frontier/Assets');
const rules = fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/FrontierRangeRules.h'),'utf8');
const patrol = fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/FrontierPatrol.cpp'),'utf8');
const posts = Array.from(rules.matchAll(/\{(\d),(\d+),(\d),(-?\d+),(-?\d+)\}/g),m=>m.slice(1).map(Number));
const kits = Array.from(patrol.matchAll(/\{(\d),(\d),(\d+),(\d+),(\d+),(\d+),(\d+),[\d.]+f,0x[A-F0-9]+\}/g),
    m=>m.slice(1).map(Number));

test('The five decks keep Unity guard anchors, squad numbers and role IDs',()=>{
    const source = file=>fs.readFileSync(path.join(assets,file),'utf8').split('Decks = {')[1].split('};')[0];
    const layout = source('Campaign/Hangar/AmbushLayout.cs');
    const roster = source('FrontierGear/FoeEncounters.cs').replace('Boss(1)',String(maps[0].bossId));
    const stations = Array.from(layout.matchAll(/new\((-?[\d.]+)f?,\s*(-?[\d.]+)f?\)/g),
        m=>m.slice(1).map(n=>Math.round(Number(n)*100)));
    const assignments = Array.from(roster.matchAll(/\((\d+),(\d)\)/g),m=>m.slice(1).map(Number));
    assert.equal(posts.length,25);
    assert.deepEqual(posts.map(p=>p.slice(3)),stations);
    assert.deepEqual(posts.map(p=>p.slice(1,3)),assignments);
    assert.deepEqual([0,1,2,3,4].map(s=>posts.filter(p=>p[0]===s).length),[3,5,7,9,1]);
});

test('All spawn positions and checkpoint capsules clear rotated hulls, rails and reactor columns',()=>{
    const flat = boxes.filter(b=>b.solid && !b.pitch);
    const deck = flat.find(b=>b.room===4 && b.p[1]===1.73 && b.s[1]===.14);
    assert(deck);
    assert.equal(boxes.filter(b=>b.solid && b.room===4 && b.pitch).length,2);
    function check(x,z,h,radius,height){
        for (const b of flat) {
            if (b.p[1]+b.s[1]/2 <=h+.01 || b.p[1]-b.s[1]/2>h+height) continue;
            const a=b.yaw*Math.PI/180,dx=x-b.p[0],dz=z-b.p[2];
            const d=Math.hypot(Math.max(0, Math.abs(dx*Math.cos(a)-dz*Math.sin(a))-b.s[0]/2),
                               Math.max(0, Math.abs(dx*Math.sin(a)+dz*Math.cos(a))-b.s[2]/2));
            assert(d>radius,'Hull collision at '+[x,z,h]+' with '+b.p);
        }
    }
    let elevated=0;
    for(const [sector,id,,east,north] of posts) {
        const [, ,radius,height] = kits[id-19];
        const high=sector===3 && Math.abs(east/100-deck.p[0])<deck.s[2]/2;
        if(high) elevated++;
        check(east/100,north/100,high?deck.p[1]+deck.s[1]/2:0,radius/100,height/100);
    }
    assert.equal(elevated,5);
    for(const [x,z] of [[0,11],[33,8],[75,8],[121,8],[171,8]]) check(x,z,0,.48,1.96);
});

test('Every borrowed ship attack agrees with its campaign archetype',()=>{
    assert.equal(kits.length,7);
    kits.forEach(([rank,weight,,,reach,power],i)=>{
        const id=i+19;
        const unit=enemies.find(e=>e.id===id);
        assert.equal(rank,unit.rank);
        assert.equal(weight,unit.weight);
        const attacks=id===maps[0].bossId ? maps[0].attacks : unit.attacks;
        const shot=attacks.find(a=>a.kind==='Shot');
        assert.equal(reach,Math.round(100*shot.reach));
        assert.equal(power,shot.power);
    });
});
