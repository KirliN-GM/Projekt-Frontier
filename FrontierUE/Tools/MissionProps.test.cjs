'use strict';
const fs=require('node:fs'),path=require('node:path');
const assert=require('node:assert/strict');
const test=require('node:test');
const src=name=>fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/Frontier'+name),'utf8');

test('All live objective indices have matching devices independent of UI language',()=>{
    const source=src('MissionProps.h');
    const slots=name=>source.split(' K '+name+'[21]')[1].split('={')[1].split('};')[0].trim().split('\n')
        .map(row=>Array.from(row.matchAll(/K::(\w+)/g),match=>match[1]));
    const main=slots('Main'),side=slots('Optional');
    assert.equal(main.length,21);
    assert.equal(side.length,21);
    assert.deepEqual(main[15],[]);assert.deepEqual(side[15],[]);
    const read=file=>fs.readFileSync(path.resolve(__dirname,'../Content/FrontierData/',file));
    let b=read('ColonyRoutes.bin');
    assert.equal(b.toString('ascii',0,4),'FCR5');
    let p=4;
    const take=n=>{p+=n;return p-n;};
    const int=()=>b.readUInt32LE(take(4));
    const label=()=>{const length=int(),start=take(length);return b.toString('utf8',start,start+length);};
    for(let id=2;id<=21;id++){
        if(id===16)continue;
        if(id===17){
            b=read('VoyageRoutes.bin');
            assert.equal(b.toString('ascii',0,4),'FCR5');
            p=4;
        }
        assert.equal(int(),id);
        int();take(int()*4);
        const count=int();
        assert.equal(main[id-1].length,count,'Primary count on map '+id);
        for(let step=0;step<count;step++){
            take(12);
            const pl=label(),en=label();
            take(4);
            assert(pl&&en);
            const item=main[id-1][step];
            assert(item && item!=='Empty');
            if(/power cell|starter cell|battery|ignition cell/i.test(en))assert.equal(item,'Cell',en);
            if(/valve/i.test(en))assert.equal(item,'Valve',en);
            if(/drone/i.test(en))assert.equal(item,'Drone',en);
            if(/flight recorder/i.test(en))assert.equal(item,'Recorder',en);
            if(/jammer/i.test(en))assert.equal(item,'Jammer',en);
        }
        const extras=int();
        // Escort stages are anchored to the live truck and ambush agents.
        assert.equal(side[id-1].length,id===2?5:extras,'Secondary count on map '+id);
        if(id!==2)assert(side[id-1].every(item=>item!=='Empty'));
        take(extras*12);take(int()*12);
    }
    assert.equal(p,b.length);
    assert.deepEqual(main[3],['Cell','Generator']);
    assert.equal(side[3][0],'Transmitter');
    assert.deepEqual(side[1],['Empty','Toolbox','Empty','Pin','Empty']);
});

test('Stage changes use the existing interactions and never register a second hitbox',()=>{
    const field=src('Field.cpp'),game=src('Game.cpp'),view=src('MissionPropsView.h');
    assert.match(game,/PresentObjective\(\*this,Job\.Point,false\)/);
    assert.match(game,/PresentObjective\(\*this,Campaign\.Exit,true\)/);
    assert.match(field,/if\(MainEquipment==Stage\)return/);
    assert.match(field,/if\(SideEquipment!=Progress\)/);
    assert.match(field,/if\(P\.Shared->bCheckpoint\|\|!Optional\.IsValidIndex\(Progress\)\)/);
    assert.match(view,/SetCollisionEnabled\(ECollisionEnabled::NoCollision\)/);
    assert.match(view,/SetCanEverAffectNavigation\(false\)/);
    assert.match(view,/!FrontierMobile::Enabled\(\)/);
    assert.match(src('Ship.cpp'),/FrontierMissionProps::K::Pin/);
});
