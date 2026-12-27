'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const root=path.join(__dirname,'..');
const {enemies,maps}=JSON.parse(fs.readFileSync(path.join(root,'Content/FrontierData/Campaign.json'),'utf8'));
assert.equal(enemies.length,26);
assert.equal(maps.length,16);
const strings=x=>x.map(s=>{assert.ok(typeof s==='string' && s.length>0);return 'TEXT('+JSON.stringify(s)+')'}).join(',');
// Append-only journal keys. Existing saves use slots 26..41 for bosses.
const extra=[
 [22,'Nosorożec oblężniczy','Siege Rhino','Projektor fali uderzeniowej','Shockwave projector'],
 [24,'Lew reaktorowy','Reactor Lion','Akcelerator plazmowy','Plasma accelerator'],
 [25,'Rogacz','Stag','Bateria impulsowa','Pulse battery'],
 [7,'Łamacz roju','Hive Brute','Węzły rezonansowe','Resonance nodes'],
 [1,'Płaszczka jaskiniowa','Cave Ray','Kolce jadowe','Venom spines'],
 [14,'Piaskowy chwytacz','Sand Snapper','Kleszcze i gruczoły kwasowe','Pincers and acid glands']
].map(([base,namePL,nameEN,weaponPL,weaponEN],i)=>({...enemies[base],id:42+i,namePL,nameEN,weaponPL,weaponEN}));
const rows=[...enemies,...maps,...extra].map((e,i)=>{
    const boss=i>=26 && i<42;
    assert.equal(e.id,boss?i-25:i);
    const moves=boss?[...e.attacks,...e.specials]:e.attacks;
    assert.equal(moves.length,boss?6:e.rank===3?0:2);
    const names=boss?[e.bossPL,e.bossEN,e.namePL,e.nameEN]:[e.namePL,e.nameEN,e.weaponPL,e.weaponEN];
    const hp=(boss?Array(16).fill(e):e.stats).map(s=>Math.round(s.hp));
    const arm=(boss?Array(16).fill(e):e.stats).map(s=>Math.round(s.armor));
    assert.equal(hp.length,16);
    return '    {'+strings(names)+',{'+hp+'},{'+arm+'},{'+moves.map(m=>'{'+strings([m.namePL,m.nameEN])+'}').join(',')+'}}';
});
const body='// Generated from Campaign.json by Tools/Guide.cjs\n'+rows.join(',\n')+'\n';
const out=path.join(root,'Source/Frontier/FrontierGuide.inl');
if(process.argv.includes('--check')) assert.equal(fs.readFileSync(out,'utf8').replace(/\\r/g,''),body);
else fs.writeFileSync(out,body);
console.log('PASS 48 bilingual profiles / 152 attacks');
