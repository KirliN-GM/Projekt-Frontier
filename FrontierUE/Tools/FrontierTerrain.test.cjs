// node --test Tools/FrontierTerrain.test.cjs
// Independent of Unity, .NET and UE. Check the actual packaged source surveys.
'use strict';
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const test=require('node:test');
const read=name=>fs.readFileSync(path.resolve(__dirname,'..',name));
const legacy=read('Source/Frontier/FrontierTerrain.inl').toString('utf8');
const voyage=read('Source/Frontier/FrontierVoyageTerrain.inl').toString('utf8');
const source=legacy+'\n'+voyage;
const parseHashes=text=>[...text.matchAll(/0x([A-F0-9]{8})u/ig)].map(m=>parseInt(m[1],16));
const signatures=[...parseHashes(legacy),null,...parseHashes(voyage)];
const entries=[...source.matchAll(/{(\d+),(-?\d+),(-?\d+),(-?\d+),ESurface::(\w+)}/g)]
    .map(m=>({map:+m[1],x:+m[2],y:+m[3],z:+m[4],kind:m[5]}));
const cm=n=>Math.trunc(n+(n<0?-.5:.5));
const key=b=>[b.map,cm(b.x),cm(b.y),cm(b.z)].join('/');
const category=new Map(entries.map(e=>[key(e),e.kind]));
const sort=(a,b)=>a.map-b.map || a.x-b.x || a.y-b.y || a.z-b.z;
function checksum(bytes){
    let h=2166136261;
    for(const b of bytes) h=Math.imul(h^b,16777619)>>>0;
    return h;
}

test('Typed terrain export is unique and ordered for C++ binary search',()=>{
    assert.equal(parseHashes(legacy).length,16);
    assert.equal(parseHashes(voyage).length,5);
    assert.equal(entries.filter(e=>e.map<=15).length,373);
    assert.equal(category.size,entries.length);
    assert.deepEqual(entries,[...entries].sort(sort));
    for(const e of entries) assert(e.map>=1 && e.map<=21 && e.map!==16);
});

function survey(map){
    if(map===1)return JSON.parse(read('Content/FrontierData/MapOne.json')).boxes.filter(b=>b.solid)
        .map(b=>({map,x:b.p[2]*100,y:b.p[0]*100,z:b.p[1]*100,h:b.s[1]*100,pitch:b.pitch,ground:false}));
    const file=read('Content/FrontierData/Colony'+String(map).padStart(2,'0')+'.bin');
    assert.equal(file.toString('ascii',0,4),'FCO5');
    assert.equal(file.readInt32LE(4),map);
    const raw=zlib.inflateSync(file.subarray(12),{maxOutputLength:48*1024*1024});
    assert.equal(raw.length,file.readInt32LE(8));
    const total=raw.readInt32LE();
    assert(total>=20 && total<=4096);
    const bytes=raw.subarray(0,4+36*total);
    assert.equal(checksum(bytes),signatures[map],'stale collision export on '+map);
    const changed=Buffer.from(bytes);
    changed[32]^=1;
    assert.notEqual(checksum(changed),signatures[map]);
    return Array.from({length:total},(_,i)=>{
        const offset=4+i*36;
        const f=n=>raw.readFloatLE(offset+n*4);
        const ground=raw.readInt32LE(offset+32);
        assert(ground===0||ground===1);
        return {map,x:f(0),y:f(1),z:f(2),h:f(5)*100,pitch:f(7),ground:!!ground};
    });
}

for(let map=1;map<=21;map++)if(map!==16)test('Terrain '+map+' has unambiguous types and no tall vaultable hulls',t=>{
    const hulls=survey(map);
    const remaining=new Set(entries.filter(e=>e.map===map).map(key));
    const count={Ground:0,LowObstacle:0,DeckSupport:0,RaisedDeck:0,Fixed:0};
    for(const b of hulls){
        const id=key(b),tag=category.get(id);
        if(tag)assert(remaining.delete(id),'Ambiguous type '+id);
        const kind=tag || (b.ground?'Ground':'Fixed');
        assert(Object.hasOwn(count,kind),id);
        count[kind]++;
        if(map!==1)assert.equal(kind==='Ground'||kind==='RaisedDeck',b.ground,id);
        if(kind==='LowObstacle')assert(!b.pitch && b.h<=150.01,id);
        if(b.h>300)assert(kind==='Fixed'||kind==='DeckSupport',id);
        if(b.pitch)assert(kind==='Ground'||kind==='RaisedDeck',id);
    }
    assert.equal(remaining.size,0,'typed hull missing from '+map);
    if(map>=17)assert(count.LowObstacle>0,'Missing low cover in '+map);
    else assert.equal(count.LowObstacle,({11:76,12:104,14:12,15:12})[map]||0);
    const bridges=map>=17?4:({12:10,13:3,14:5,15:4})[map]||0;
    assert.equal(count.DeckSupport,bridges*4);
    assert.equal(count.RaisedDeck,bridges*3);
    if(map===1)assert.equal(count.Ground,15);
    t.diagnostic(JSON.stringify({map,hulls:hulls.length,...count}));
});

test('Generic furniture names do not make high stacks, workbenches or counters vaultable',()=>{
    const solids=new Set([11,12,14,15].flatMap(survey).filter(b=>!b.ground).map(key));
    for(const ref of ['11/8788/1432/96','11/3632/-727/47','12/1076/-1390/53','14/1400/-1161/57','15/1162/-1473/72']){
        assert(solids.has(ref),ref);
        assert(!category.has(ref),ref);
    }
    for(const ref of ['11/8788/932/64','12/11089/-1366/51','14/1655/-902/48','15/2190/-582/65'])
        assert.equal(category.get(ref),'LowObstacle',ref);
});
