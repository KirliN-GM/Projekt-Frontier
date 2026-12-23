'use strict';
const fs=require('node:fs'),path=require('node:path');
const assert=require('node:assert/strict');
const test=require('node:test');
const read=f=>fs.readFileSync(path.resolve(__dirname,'..',f),'utf8');
const data=JSON.parse(read('Content/FrontierData/Campaign.json'));
const unity=process.env.FRONTIER_UNITY_ASSETS||path.resolve(__dirname,'../../Project Frontier/Assets');
test('Gear models, levels, mounts and class ownership',()=>{
    const rows=[...data.weapons,...data.modules,...data.utilities];
    assert.equal(new Set(rows.map(i=>i.id)).size,240);
    const counts=Array.from({length:11},(_,kind)=>rows.filter(i=>i.category===kind).length);
    assert.deepEqual(counts,[8,10,6,3,9,4,3,5,5,124,63]);
    assert(read('Tools/Loadout.test.cpp').includes('Models[]={'+counts.join(',')+'}'));
    assert.equal(rows.filter(i=>i.playable).length,33);
    for(const i of rows){
        assert(i.id && i.level>0 && i.level<=100 && i.slot>=0 && i.slot<16);
        assert.equal(i.slot===0,i.category<9);
        assert.equal(i.playable,[2,1,0,5,7].includes(i.category));
    }
    const kinds=[2,1,0,7,5], starters=['Horizon','Vektor','Mica','Spectra','Cyclone'];
    assert(read('Source/Frontier/FrontierLoadoutRules.h').includes('WeaponKinds[] = {'+kinds.join(',')+'}'));
    assert(read('Source/Frontier/FrontierArmory.h').includes('Starters[] = {'+starters.map(id=>'TEXT("'+id+'")').join(',')+'}'));
    for(const gun of data.weapons) assert.equal(kinds.filter(kind=>kind===gun.category).length,Number(gun.playable));
    for (const [j,id] of starters.entries()){
        const item=data.weapons.find(i=>i.id===id);
        assert.equal(item.level,1);
        assert.equal(item.category,kinds[j]);
    }
});
test('Every Unity talent has both names and the correct unlock schedule',()=>{
    const source=fs.readFileSync(path.join(unity,'Campaign/Hangar/PilotTalents.cs'),'utf8');
    const names=[...source.matchAll(/new\("([^"]+)","([^"]+)",Effect\.(\w+),(\d+)\)/g)];
    assert.equal(names.length,30);
    const view=read('Source/Frontier/FrontierDeckView.cpp');
    for (const [,pl,en,kind,amount] of names){
        const sign=kind==='Cooldown'?'−':'+';
        for(const name of [pl,en]) assert(view.includes('TEXT("'+name+'    '+sign+amount),name);
    }
    const grants=source.match(/grants=\{([^}]+)\}/)[1];
    assert(read('Source/Frontier/FrontierTraining.h').includes('Grants[]={'+grants+'}'));
});
