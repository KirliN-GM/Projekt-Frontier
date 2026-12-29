// Run after Tools/CheckCoop.ps1 -Identity -Headless with the same -Output.
// Independent read of the actual UE payloads. Refuse stale/partial test runs.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');

const root = path.resolve(process.argv[2] || path.join(__dirname, '../Saved/WindowsQA/Coop'));
const seats = Number(process.argv[3] ?? 3);
const maps = process.argv[4] ? process.argv[4].split(',').map(Number) : Array.from({length:21}, (_,i)=>i+1).filter(id=>id!==16);
assert([0,1,2,3].includes(seats));
assert(maps.length && maps.every(m=>Number.isInteger(m)&&m>=1&&m<=21&&m!==16) && new Set(maps).size===maps.length);

function read(file, map) {
    const b = fs.readFileSync(file);
    assert(b.length>=20 && b.length<=1048576);
    let at = 0;
    const int = () => b.readInt32LE((at+=4)-4);
    const float = () => b.readFloatLE((at+=4)-4);
    const double = () => b.readDoubleLE((at+=8)-8);
    assert.equal(int(),0x46520401);
    assert.equal(int(),map);
    assert.equal(int(),seats);
    const count = int(), rows = new Map();
    assert(count>0 && count<=4096);
    let last = '';
    for (let i=0;i<count;i++) {
        const length = int();
        assert(length>0 && length<=128);
        const id = b.toString('utf8',at,at+length);
        at+=length;
        assert.match(id,/^\d\d\/[A-Za-z-]+\/-?\d+\/-?\d+\/-?\d+\/-?\d+$/);
        assert.equal(Number(id.substring(0,2)),map);
        assert(last<id && !rows.has(id), 'duplicate or misordered object: '+id);
        last=id;
        const row=[float(),float(),float(),int(),double(),double(),double()];
        assert(row.every(Number.isFinite));
        rows.set(id,row);
    }
    assert.equal(at+4,b.length);
    let crc=0xffffffff;
    for (const byte of b.subarray(0,at)) {
        crc ^= byte;
        for (let k=0;k<8;k++) crc=(crc>>>1)^((crc&1)?0xedb88320:0);
    }
    crc=(~crc)>>>0;
    assert.equal(crc,b.readUInt32LE(at));
    return {rows,digest:crc.toString(16).padStart(8,'0')};
}

const keys = new Set(), kinds = {}, totals={destroyed:0,partial:0,footholds:0};
for (const map of maps) {
    const prefix = 'Identity-'+seats+'-'+map;
    const profile = path.join(root,prefix+'-Profile','Saved','ObjectQA');
    const before = read(path.join(profile,'Initial.bin'),map);
    const after = read(path.join(profile,'Changed.bin'),map);
    assert.deepEqual([...before.rows.keys()],[...after.rows.keys()]);
    assert.notEqual(before.digest,after.digest);
    for (const n of [0,1]) {
        const log = fs.readFileSync(path.join(root,prefix+'-'+n,'Test.log'),'utf8');
        const marker = ['FRONTIER_IDENTITY PASS map='+map,'size='+seats,'read='+n,
            'records='+after.rows.size,'fresh='+before.digest,'changed='+after.digest].join(' ');
        assert.equal(log.split(marker).length,2,prefix+' pass '+n);
        assert.doesNotMatch(log,/^Log\w+: (?:Error|Fatal):|FRONTIER_\w+ FAIL\b/m);
    }
    const heights = new Set(), destroyed = new Set(), types = new Set(), broken = new Set();
    let hurt=0,vaults=0,stages=0,bosses=0,locks=0,losses=0;
    for (const [id,row] of after.rows) {
        assert(!keys.has(id));
        keys.add(id);
        const [,kind,variant]=id.split('/');
        kinds[kind]=(kinds[kind]||0)+1;
        const prev=before.rows.get(id);
        if (kind==='checkpoint') {
            assert.equal(row[3],seats===2?3:seats?1:0);
            stages++;
        }
        if (kind==='boss') bosses++;
        if (kind==='guard' && prev[0]>0 && row[0]===0) losses++;
        if (kind==='lock') locks++;
        if (kind==='V') {
            assert.equal(prev[3],0);
            assert.equal(row[3],1);
            assert.equal(row[1],1);
            vaults++;
        }
        if (kind==='P') {
            const type=Math.floor(Number(variant)/360);
            assert(prev[0]>0 && row[0]>=0 && row[0]<=prev[0]);
            assert.deepEqual(row.slice(4),prev.slice(4));
            heights.add(row[6]);
            types.add(type);
            if (!row[0]) {
                totals.destroyed++;
                destroyed.add(row[6]);
                broken.add(type);
            } else if (row[0]!==prev[0]) {
                assert.equal(prev[0]-row[0],.75);
                hurt++;
            }
        }
    }
    assert.equal(vaults,1);
    assert.equal(hurt,1);
    assert.equal(stages,1);
    assert.equal(bosses,1);
    assert.equal(locks,map===1?4:seats?3:0);
    assert(losses>0);
    assert.deepEqual(heights,destroyed);
    assert.deepEqual(types,broken);
    totals.partial+=hurt;
    totals.footholds+=heights.size;
    console.log('PASS',map,before.rows.size,before.digest,after.digest);
}
console.log(JSON.stringify({seats,maps:maps.length,unique:keys.size,kinds,...totals}));
