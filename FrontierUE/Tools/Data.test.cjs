'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const path = require('node:path');
const {build, buildText, validate, read, assets, output} = require('./MigrateData.cjs');
const data = JSON.parse(read(output));

// Changes in fixtures stay in memory, even when running from the Unity checkout.
function changed(file, before, after) {
    return build(name => {
        const text = read(path.join(assets, name));
        if (file !== name) return text;
        assert.ok(text.includes(before));
        return text.replace(before, after);
    });
}

test('rebuilding from Unity and native designs produces the checked-in JSON byte for byte', () => {
    assert.equal(buildText(),read(output));
});

test('maps, localized objectives and unclaimed rewards', () => {
    const {maps} = data;
    assert.equal(maps.reduce((n,m) => n + m.sectors,0),214);
    assert.equal(maps.flatMap(m => m.sideMissions).length,63);
    assert.equal(maps.flatMap(m => m.sideMissions.flatMap(s => s.actions)).length,109);
    assert.equal(maps[1].sideMissions[maps[1].initialSideMission].nameEN,'Escort the canyon convoy');
    const m = maps[15];
    assert.deepEqual([m.namePL,m.nameEN,m.bossPL,m.bossEN], ['Czerwony Arsenał','Red Arsenal','Komendant','Commandant']);
    assert.equal(m.sectorNames.at(-1).namePL,'Plac konwoju');
    assert.equal(m.sideMissions[2].actions[1].seconds,9);
    assert.deepEqual([m.mainXP,m.mainCredits,m.sideXP,m.sideCredits,m.killXP,m.bossXP],[200,475,105,285,4050,607]);
    assert.deepEqual(m.bridgeSectors,[2,4,6,9,11]);
    assert.deepEqual(maps[11].bridgeSectors,[1,2,3,4,5,6,7,9,10,11]);
    assert.equal(data.gantry.rise,4.5);
    assert.deepEqual(maps.slice(16).map(row=>row.id),[17,18,19,20,21]);
    for(const route of maps.slice(16)){
        assert.deepEqual(route.bridgeSectors,[2,5,8,11]);
        assert.equal(route.sectors,12);
        assert.equal(route.objectives.length,14);
        assert.equal(route.objectives.filter(task=>task.onDeck).length,4);
        assert.equal(route.indoor,route.id!==17);
        assert(route.sideMissions.every(s=>s.requestPL&&s.requestEN&&s.reply?.namePL&&s.reply?.nameEN));
    }
});

test('starting class stats agree with the historical balance simulation', () => {
    const classes = data.classes.slice(0,5);
    assert.deepEqual(classes.map(p => p.id),[0,1,2,3,4]);
    assert.deepEqual(classes.map(p => p.weapon),['Horizon','Vektor','Mica','Atlas','Cyclone']);
    assert.deepEqual(classes.map(p => p.hp),[90,120,100,110,160]);
    assert.deepEqual(classes.map(p => p.speed),[5.75,5,5.25,4.5,4.25]);
    assert.deepEqual(classes.map(p => Math.round(p.dps*100)),[23853,25500,25802,24225,24225]);
    assert.equal(classes[1].rate,8);
    assert.equal(classes[1].hit,31.875);
    assert.equal(classes[4].power.namePL,'Nocna zmiana');
});

test('native Breacher keeps slot 5 and unlocks all imported shotguns', () => {
    const pilot=data.classes[5];
    assert.equal(data.classes.length,6);
    assert.deepEqual([pilot.id,pilot.role,pilot.namePL,pilot.weapon],[5,'Breacher','Taran','Breach']);
    assert.deepEqual(pilot.allowedKinds,['Shotgun']);
    assert.deepEqual([pilot.hp,pilot.armor,pilot.speed,pilot.hit,pilot.rate,pilot.dps],[148,20,4.65,120,2.4,288]);
    assert.deepEqual(pilot.power,{namePL:'Wyłom',nameEN:'Breach',duration:6,cooldown:24});
    assert.deepEqual(data.weapons.filter(w=>w.playable && w.category===3).map(w=>w.id).sort(),['Basil','Cinder','Rook']);
});

test('boss checks from FoeCatalog include unscaled armor and both phase openers', () => {
    const {maps,enemies} = data;
    assert.deepEqual(maps.slice(10,16).map(m => [m.hp,m.armor]), [
        [49000,28000],[52360,31270],[55720,34710],[59080,38320],[62440,42100],[65800,46060]
    ]);
    assert.deepEqual([maps[0].hp,maps[0].armor],[15400,4840]);
    assert.deepEqual([maps[2].press.hp,maps[2].press.armor],[5800,2900]);
    const allMoves = [...enemies.flatMap(e => e.attacks), ...maps.flatMap(m => m.attacks.concat(m.specials)),
        ...maps[2].press.attacks];
    assert.equal(allMoves.length,172);
    for (const map of maps) {
        const {hp,armor} = enemies[map.bossId].stats[map.id-1];
        assert.deepEqual([map.hp,map.armor],[hp,armor]);
        assert.equal(map.specials[0].cells,map.specials[1].echoCells);
        for (const move of map.specials) assert.match(move.cells,/^[1-4]*5[6-9]*$/);
    }
    assert.equal(maps[15].attacks[1].pattern,'Battery');
    assert.equal(maps[15].attacks[0].interval,.075);
    assert.equal(maps[15].attacks[2].speed,Number((18.6/.89).toFixed(7)));
});

test('the chest roll is separate from item rolls, tier gates and materials', () => {
    const {loot,weapons,modules,utilities} = data;
    assert.equal(weapons.length+modules.length+utilities.length,240);
    assert.equal(weapons.filter(w => w.playable).length,36);
    assert.equal(loot.victoryChestPercent,80);
    assert.deepEqual([loot.armorPercent,loot.weaponPercent,loot.modulePercent,loot.premiumPercent],[40,30,8,5]);
    assert.deepEqual(loot.grades.map(g => g.firstMap),[4,1,7,10,13,18]);
    assert.deepEqual(loot.grades.map(g => g.firstLevel),[1,1,7,15,25,35]);
    assert.deepEqual(loot.materials.map(m => m.weight),[5400,2500,1000,700,290,110]);
});

test('edits to declarations change the export and its source fingerprints', () => {
    const file = 'FrontierGear/LootRules.cs';
    const modified = changed(file,'VictoryChestPercent = 80','VictoryChestPercent = 79');
    assert.equal(modified.loot.victoryChestPercent,79);
    assert.notEqual(modified.sourceHashes[file],data.sourceHashes[file]);
    assert.deepEqual(modified.maps,data.maps);
});

test('unknown armor formula fails closed before writing', () => {
    assert.throws(() => changed('FrontierGear/FoeCatalog.cs','.22f+.018f*step','.25f+.018f*step'),
        /Review changed Unity formula/);
});

test('incomplete maps, invalid rates, out of range chest rolls are rejected', () => {
    for (const corrupt of [
        d => d.maps.pop(),
        d => d.classes[0].rate = 0,
        d => d.loot.victoryChestPercent = 101,
        d => d.maps[0].bossEN = '',
        d => d.enemies[0].attacks[0].power = NaN
    ]) {
        const copy = structuredClone(data);
        corrupt(copy);
        assert.throws(() => validate(copy));
    }
});

test('Arsenal geometry, mission targets and campaign sectors share one coordinate system', () => {
    const arsenal = JSON.parse(read(path.join(path.dirname(output),'Arsenal.json')));
    const map = data.maps[arsenal.map - 1];
    assert.deepEqual(arsenal.sectors.map(s => s.label),map.sectorNames.map(s => s.namePL));
    assert.deepEqual(arsenal.sectors.filter(s => s.bridge).map(s => s.id),map.bridgeSectors);
    assert.deepEqual(arsenal.terminal,arsenal.jobs[2].p);
    assert.deepEqual(arsenal.key,arsenal.jobs[12].p);
    assert.equal(arsenal.jobs.length,14);
    assert.equal(arsenal.jobs.at(-1).hold,13);
    const ue = ([x,y,z], factor = 100) => [z * factor,x * factor,y * factor];
    assert.deepEqual(ue(arsenal.key),[52500,-950,450]);
    assert.deepEqual(ue(arsenal.boxes[0].s,1),[68,78,1]);
    for (const box of arsenal.boxes) {
        assert.match(box.color,/^[0-9a-f]{6}$/i);
        assert.equal(typeof box.solid,'boolean');
        assert.ok(!box.shape || box.shape === 'cylinder');
        assert.ok(Math.abs(box.yaw)<=360 && Math.abs(box.pitch)<=90);
        assert.ok(box.p.length === 3 && box.p.every(Number.isFinite));
        assert.ok(box.s.length === 3 && box.s.every(n => Number.isFinite(n) && n > 0));
    }
});

test('mission routes and localized handovers match FieldJobs', () => {
    const {maps}=data;
    assert.equal(maps.flatMap(m=>m.objectives).length,177);
    assert.equal(maps.flatMap(m=>m.sideMissions.filter(s=>s.reply)).length,54);
    assert.equal(maps[15].contact.name,'Borys');
    assert.equal(maps[15].contact.nameEN,'Arsenal quartermaster');
    assert.match(maps[15].sideMissions[0].reply.nameEN,/medical shipment/);
    assert.match(maps[14].sideMissions[0].lateReply.nameEN,/Nobody is missing/);
    assert.equal(maps[1].objectives[0].kind,'Jammer');
    assert.equal(maps[2].objectives[0].kind,'Press');
    const arsenal=JSON.parse(read(path.join(path.dirname(output),'Arsenal.json')));
    const route=maps[15].objectives;
    assert.deepEqual(route.map(o=>o.seconds),arsenal.jobs.map(j=>j.hold));
    assert.deepEqual(route.filter(o=>o.onDeck).map(o=>o.id),[2,12]);
    assert.deepEqual([route[12].lateral,route[12].depth], [arsenal.key[0],arsenal.key[2]]);
});

test('reject relinked IDs, unknown materials and incomplete routes', () => {
    for(const mutate of [
        d=>d.maps[0].bossId=2,
        d=>d.maps[16].sideMissions[2].reply.namePL='',
        d=>d.maps[17].specials[1].echoCells='13579',
        d=>d.maps[18].objectives.pop(),
        d=>d.maps[19].specials[1].cells=d.maps[0].specials[1].cells,
        d=>d.maps[20].specials[1].cells='2458',
        d=>d.maps[15].objectives[0].id=1,
        d=>d.maps[15].objectives[0].kind='Unknown',
        d=>d.maps[2].sideMissions[1].id=2,
        d=>d.maps[5].sideMissions[0].reply.nameEN='',
        d=>d.maps[7].sectorNames[1].id=1,
        d=>d.enemies[2].stats[1].map=3,
        d=>d.enemies[3].id=2,
        d=>d.classes[1].weapon='Atlas',
        d=>d.classes[1].role='Medic',
        d=>d.classes[5].allowedKinds.push('Heavy'),
        d=>d.classes[5].weapon='Cyclone',
        d=>d.weapons.find(w=>w.id==='Basil').playable=false,
        d=>d.weapons[5].material='Unknown',
        d=>d.modules[0].id=d.weapons[1].id,
        d=>d.materials.pop(),
        d=>d.utilities[0].meshGuid=d.modules[1].meshGuid,
    ]) {
        const copy=structuredClone(data);
        mutate(copy);
        assert.throws(()=>validate(copy));
    }
});
