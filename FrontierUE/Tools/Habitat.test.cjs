'use strict';
const fs=require('node:fs');
const path=require('node:path');
const zlib=require('node:zlib');
const assert=require('node:assert/strict');
const test=require('node:test');
const {spawnSync}=require('node:child_process');
const packet=name=>fs.readFileSync(path.resolve(__dirname,'../Content/FrontierData',name));
const code=name=>fs.readFileSync(path.resolve(__dirname,'../Source/Frontier',name),'utf8');

function input() {
    let bytes=packet('ColonyRoutes.bin');
    assert.equal(bytes.toString('ascii',0,4),'FCR5');
    let p=4;
    const int=()=>bytes.readInt32LE((p+=4)-4);
    const cm=()=>bytes.readInt16LE((p+=2)-2)/100;
    const roles=JSON.parse(packet('Campaign.json')).classes;
    const lines=[[roles.length,...roles.map(role=>role.speed*100)]];
    for(let id=2;id<=21;id++) {
        if(id===16)continue;
        if(id===17){
            assert.equal(int(),16);
            bytes=packet('VoyageRoutes.bin');
            assert.equal(bytes.toString('ascii',0,4),'FCR5');
            p=4;
        }
        const actual=int(),count=int(),n=int();
        assert.equal(actual,id);
        const sample=Array.from({length:n},()=>[cm(),cm()]);
        for(let i=int();i>0;i--) {
            p+=12;
            const pl=int();p+=pl;
            const en=int();p+=en+4;
        }
        const extras=int();p+=extras*12;
        const guards=int();p+=guards*12;
        const source=packet('Colony'+String(id).padStart(2,'0')+'.bin');
        assert.equal(source.toString('ascii',0,4),'FCO5');
        assert.equal(source.readInt32LE(4),id);
        const raw=zlib.inflateSync(source.subarray(12));
        assert.equal(raw.length,source.readInt32LE(8));
        const solids=[];
        let at=4;
        const number=()=>raw.readFloatLE((at+=4)-4);
        for(let j=raw.readInt32LE(0);j>0;j--) {
            const row=[number()/100,number()/100,number()/100,number(),number(),number(),number()];
            const pitch=number(),floor=raw.readInt32LE(at);
            at+=4;
            if(!floor && !pitch)solids.push(row);
        }
        assert(solids.length && sample.length);
        lines.push([id,count,n,solids.length],...sample,...solids);
    }
    assert.equal(p,bytes.length);
    return lines.map(row=>row.join(' ')).join('\n')+'\n';
}

test('Both entry points separate non-colliding scenery and blocking tactical cases',()=>{
    const view=code('FrontierHabitatView.h');
    assert.match(code('FrontierWorld.cpp'),/S\.Map==1\)FrontierHabitat::Build/);
    assert.match(code('FrontierColony.cpp'),/FrontierHabitat::Build\(Site,MapId/);
    assert.match(view,/!FrontierMissions::Playable\(Level\)/);
    assert.match(view,/SetCollisionEnabled\(ECollisionEnabled::NoCollision\)/);
    assert.match(view,/Obstacle->SetCollisionProfileName\(TEXT\("BlockAll"\)\)/);
    assert.match(view,/Expected=FrontierMissions::Voyage\(Level\)\?Count-1:Count/);
    assert.match(view,/if\(Parts==Expected\)InstallShields/);
    assert.match(view,/SetCanEverAffectNavigation\(false\)/);
    assert.match(view,/SetCastShadow\(bDetail\)/);
    assert.match(view,/bDetail=FrontierMobile::ArtDetail\(\)/);
    assert.match(view,/FrontierMobile::Enabled/);
    assert.match(view,/M_OperatorAlloy/);
    assert.match(view,/M_ColonyDetail/);
});

test('Tactical footprint, central corridor, side exits and optional objectives on 20 maps',()=>{
    const audit=spawnSync(process.execPath,[path.join(__dirname,'HabitatLayout.cjs')],{encoding:'utf8'});
    assert.equal(audit.status,0,audit.stderr);
    assert.match(audit.stdout,/Verified \d+ low barriers on 20 maps/);
});

test('All 19 colony surveys and both mesh budgets',t=>{
    const stream=input();
    assert(stream.length>50000);
    const exe=process.argv[2]||process.env.FRONTIER_HABITAT_TEST;
    if(!exe){t.diagnostic('Read all packets. Pass the native executable to validate generated triangles.');return;}
    const args=['--packets'];
    if(process.env.FRONTIER_HABITAT_MESH)args.push(process.env.FRONTIER_HABITAT_MESH);
    const run=spawnSync(exe,args,{input:stream,encoding:'utf8'});
    assert.equal(run.status,0,run.stdout+'\n'+run.stderr+(run.error||''));
    assert.equal(run.stdout.match(/^map /gm).length,20);
    t.diagnostic(run.stdout);
});
