'use strict';
const fs=require('node:fs'),path=require('node:path');
const assert=require('node:assert/strict');
const test=require('node:test');
const read=f=>fs.readFileSync(path.resolve(__dirname,'..',f),'utf8');
const data=JSON.parse(read('Content/FrontierData/Campaign.json'));
const kinds=[2,1,0,7,5,3], starters=['Horizon','Vektor','Mica','Spectra','Cyclone','Breach'];
const native=[...read('Source/Frontier/FrontierArsenal.h').matchAll(/\{"([A-Za-z0-9-]+)",\s*(\d+),\s*\d+,\s*\d+,\s*true,\s*\{([^}]+)\}\}/g)];
function starterFor(id) {
    const original=data.weapons.find(i=>i.id===id);
    if (original) return original;
    const [,name,kind,values]=native.find(([,key])=>key===id);
    const [capacity,damage,rate,range,reload]=values.split(',').map(Number.parseFloat);
    return {id:name,category:+kind,level:1,capacity,damage,rate,range,reload};
}
const unity=process.env.FRONTIER_UNITY_ASSETS||path.resolve(__dirname,'../../Project Frontier/Assets');
test('Gear models, levels, mounts and class ownership',()=>{
    const rows=[...data.weapons,...data.modules,...data.utilities];
    assert.equal(new Set(rows.map(i=>i.id)).size,240);
    const counts=Array.from({length:11},(_,kind)=>rows.filter(i=>i.category===kind).length);
    assert.deepEqual(counts,[8,10,6,3,9,4,3,5,5,124,63]);
    assert(read('Tools/Loadout.test.cpp').includes('Models[]={'+counts.join(',')+'}'));
    assert.equal(rows.filter(i=>i.playable).length,36);
    for(const i of rows){
        assert(i.id && i.level>0 && i.level<=100 && i.slot>=0 && i.slot<16);
        assert.equal(i.slot===0,i.category<9);
        assert.equal(i.playable,kinds.includes(i.category));
    }
    assert.equal(data.classes.length,kinds.length);
    assert.equal(data.classes[5].weapon,'Breach');
    assert(read('Source/Frontier/FrontierLoadoutRules.h').includes('WeaponKinds[] = {'+kinds.join(',')+'}'));
    assert(read('Source/Frontier/FrontierArmory.h').includes('Starters[] = {'+starters.map(id=>'TEXT("'+id+'")').join(',')+'}'));
    for(const gun of data.weapons) assert.equal(kinds.filter(kind=>kind===gun.category).length,Number(gun.playable));
    for (const [j,id] of starters.entries()){
        const item=starterFor(id);
        assert.equal(item.level,1);
        assert.equal(item.category,kinds[j]);
    }
});
test('Native UE weapon designs extend all categories without remapping a save ID',()=>{
    const table=read('Source/Frontier/FrontierArsenal.h');
    const designs=[...table.matchAll(/\{"([A-Za-z0-9-]+)",\s*(\d+),\s*(\d+),\s*(\d+),\s*(true|false)/g)]
        .map(([,id,kind,style,grade,added])=>({id,kind:+kind,style:+style,grade:+grade,added:added==='true'}));
    assert.equal(designs.length,89);
    const items=[...designs,...data.modules,...data.utilities];
    assert.equal(new Set(items.map(w=>w.id.toLowerCase())).size,276);
    const original=new Map(data.weapons.map(w=>[w.id,w]));
    for(const d of designs) {
        assert(d.grade>=0 && d.grade<6);
        if(d.added) assert(!original.has(d.id));
        else assert.equal(original.get(d.id)?.category,d.kind,d.id);
    }
    for(let kind=0;kind<9;++kind){
        const group=designs.filter(w=>w.kind===kind);
        assert.equal(group.filter(w=>w.added).length,4);
        assert.deepEqual(group.map(w=>w.style).sort((a,b)=>a-b),Array.from(group.keys()));
        assert.equal(new Set(group.map(w=>w.grade)).size,6);
    }
});
test('New active designs stay within 10% of same-grade sustained starter damage',()=>{
    const rows=native;
    assert.equal(rows.length,36);
    // Independent check of CalculateLoadout + FrontierBalance::Sustained.
    // Same pilot, level and grade, no mods or skills. Their shared damage factors cancel.
    const cadence=w=>Math.max(.55,Math.min(1.35,Math.sqrt(w.rate/6)));
    const power=w=>Math.max(.9,Math.min(1.14,1+(w.damage*w.rate-132)/760));
    const shotsPerSecond=(w,rate)=>w.capacity/(w.reload+(w.capacity-1)/rate);
    const counts=starters.map(()=>0);
    for (const [,id,kind,values] of rows){
        const [capacity,damage,rate,,reload]=values.split(',').map(Number.parseFloat);
        const gun={capacity,damage,rate,reload};
        const role=kinds.indexOf(+kind);
        if (role<0) continue;
        const base=starterFor(starters[role]);
        const speed=cadence(gun)/cadence(base);
        const pilot=data.classes[role];
        const steady=shotsPerSecond(gun,pilot.rate*speed)/shotsPerSecond(base,pilot.rate);
        const ratio=steady*power(gun)/power(base)/speed;
        assert(ratio>=.9 && ratio<=1.1,id+' sustained damage ratio '+ratio);
        ++counts[role];
    }
    assert.deepEqual(counts,[4,4,4,4,4,4]);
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
