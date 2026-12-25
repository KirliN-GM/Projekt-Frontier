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
    // The aft trio in each of the three co-op rooms uses larger hulls.
    // Check the biggest possible captain at all three posts, independently
    // of which of the two elite escorts occupies each flank.
    const promoted=kits.filter(([rank])=>rank===1 || rank===2);
    const r=Math.max(...promoted.map(k=>k[2]))/100, h=Math.max(...promoted.map(k=>k[3]))/100;
    for (let room=1;room<=3;room++) {
        const group=posts.filter(p=>p[0]===room).slice(-3);
        assert.equal(group.length,3);
        for(const [,,,east,north] of group) {
            const high=room===3 && Math.abs(east/100-deck.p[0])<deck.s[2]/2;
            check(east/100,north/100,high?deck.p[1]+deck.s[1]/2:0,r,h);
        }
    }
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

const ship=fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/FrontierShipRules.h'),'utf8');
const regent=fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/FrontierShipRegent.h'),'utf8');
const readUnity=file=>fs.readFileSync(path.join(assets,file),'utf8');

test('Regent attacks, cells and warnings mirror the Unity catalog',()=>{
    const names=['Drill','Rivets','Magnets','Ram','Crown','Decree'];
    const attacks=[...maps[0].attacks,...maps[0].specials];
    assert.equal(attacks.length,names.length);
    for(const [index,name] of names.entries()){
        const match=regent.match(new RegExp('case '+name+':\\s*return \\{([^}]+)\\}'));
        assert(match,name);
        const [reach,width,count,delay,power,speed,interval]=match[1].split(',').map(s=>{
            const [numerator,denominator=1]=s.replace(/f$/,'').split('/').map(Number);
            return numerator/denominator;
        });
        const source=attacks[index];
        assert(Math.abs(reach-source.reach*100)<1e-5);
        assert(Math.abs(width-(index<2?1:100)*source.width)<1e-5);
        assert.equal(count,source.count);
        assert.equal(delay,source.delay);
        assert.equal(power,source.power);
        assert(Math.abs(speed-source.speed*100)<1e-4);
        assert.equal(interval,source.interval);
    }
    const cells=regent.match(/Attack==Decree && Beat==0 \? "(\d+)":"(\d+)"/);
    assert.deepEqual(cells.slice(1),[attacks[5].cells,attacks[4].cells]);
    assert.equal(attacks[5].echoCells,attacks[4].cells);
    assert(readUnity('FrontierGear/BossPhases.cs').includes('new(1,"Korona","Crown","12456","Dekret","Decree","45789")'));
    assert(readUnity('FrontierGear/FoeCombat.cs').includes('period=current.delay*(1-.09f*phase)'));
});

test('Flight computer and side pickup use Unity ClearSite, including the cargo detour',()=>{
    const jobs=readUnity('Campaign/Hangar/FieldJobs.cs');
    const panel=readUnity('Campaign/Hangar/CircuitPanel.cs');
    const radio=readUnity('Campaign/Hangar/SignalPanel.cs');
    const byName=key=>Number(ship.match(new RegExp(key+'=(\\d+)'))[1]);
    const walls=boxes.filter(b=>b.solid && b.p[1]+b.s[1]/2>=.12 && b.p[1]-b.s[1]/2<=2.08);
    function site(depth,offset){
        for(const flip of [1,-1])for(let k=0;k<8;k++)for(let j=0;j<7;j++){
            const lateral=offset+Math.sign(offset)*Math.floor((k+1)/2)*(k%2===0?1.32:-1.32);
            if(Math.abs(lateral)<2.45||Math.abs(lateral)>8.95)continue;
            const x=depth-12+Math.floor((j+1)/2)*(j%2===0?1.24:-1.24),z=8-flip*lateral;
            if(posts.some(p=>(x-p[3]/100)**2+(z-p[4]/100)**2<5.29))continue;
            if(walls.some(b=>{
                if(Math.abs(b.p[0]-x)>15)return false;
                assert([0,90].includes(b.yaw));
                const s=b.yaw?2:0,w=b.s[s]/2,zGap=Math.abs(z-b.p[2])-b.s[2-s]/2;
                return Math.abs(x-b.p[0])-w<1.02 && zGap<1.02 ||
                    Math.hypot(Math.max(0,Math.abs(x-2.15-b.p[0])-w),Math.max(0,zGap)) < .76;
            }))continue;
            return [Math.round(100*z),Math.round(100*x)];
        }
        assert.fail('No safe interaction');
    }
    const main=maps[0].objectives[0];
    assert.deepEqual(site(main.depth,main.lateral),[byName('MainNorth'),byName('MainEast')]);
    assert(jobs.includes('SideJob(offer.first,61,3.8f)'));
    assert.deepEqual(site(61,3.8),[byName('SideNorth'),byName('SideEast')]);
    assert.deepEqual(maps[0].sideMissions.map(s=>s.actions[0].circuit),[0,-1,1]);
    const compact=source=>source.replace(/\s/g,'');
    const patterns=source=>[...compact(source).matchAll(/new\[\](\{\d+(?:,\d+)+\})/g)].map(m=>m[1]);
    const boards=patterns(panel.split('cells=stage switch')[1].split('};')[0]);
    const dials=patterns(radio.split('tune=stage switch')[1].split('Trace(goal,target)')[0]);
    assert.equal(boards.length,4);
    assert.equal(dials.length,6);
    for (const data of [...boards,...dials]) assert(compact(ship).includes(data),data);
});

test('A 48 cm capsule cannot bypass a sealed pressure door and can walk to both stations and extraction',()=>{
    const depths=ship.match(/Depths\[\]=\{([^}]+)\}/)[1].split(',').map(s=>Number(s)/100);
    const director=readUnity('Campaign/Hangar/ShipMission.cs');
    const array=key=>director.match(new RegExp(key+' = \\{([^}]+)\\}'))[1].split(',').map(Number);
    const centres=array('Centres'),half=array('Depth');
    assert.deepEqual(depths,[1,2,3,4].map(i=>centres[i]+half[i]-12-.65));
    const solids=boxes.filter(b=>b.solid&&!b.pitch&&b.s[1]>.15&&b.p[1]+b.s[1]/2>0&&b.p[1]-b.s[1]/2<4);
    const walls=solids.map(b=>({
        x:b.p[0],z:b.p[2],w:b.s[0]/2+.48,d:b.s[2]/2+.48,
        c:Math.cos(b.yaw*Math.PI/180),s:Math.sin(b.yaw*Math.PI/180)
    }));
    const sections=[[0,0,24,36],[48,8,11,18],[92,8,12,20],[140,8,14,22],[199,8,21,31]];
    const walkable=(x,z)=>sections.some(([cx,cz,w,d],i)=>i===0?Math.abs(x)<=23.52&&Math.abs(z)<=35.52:
        Math.abs(x-cx)<=d&&Math.abs(z-cz)<=w-.48||x>=cx-d-7&&x<=cx-d&&Math.abs(z-cz)<=2.02);
    const key=(x,z)=>x*512+z;
    function reach(startX,closed){
        const visited=new Set(), queue=[[startX*2,16]];
        for(let i=0;i<queue.length;i++){
            const [u,v]=queue[i],x=u/2,z=v/2,id=key(u,v);
            if(visited.has(id)||!walkable(x,z))continue;
            if(closed.some(door=>Math.abs(x-door)<.64&&Math.abs(z-8)<3.08))continue;
            if(walls.some(w=>{
                const dx=x-w.x,dz=z-w.z;
                return Math.abs(w.c*dx-w.s*dz)<w.w && Math.abs(w.s*dx+w.c*dz)<w.d;
            }))continue;
            visited.add(id);
            queue.push([u+1,v],[u-1,v],[u,v+1],[u,v-1]);
        }
        return (x,z)=>visited.has(key(2*x,2*z));
    }
    const pads=[0,33,75,121,171];
    for(let i=0;i<4;i++){
        const connected=reach(pads[i],depths);
        assert(connected(pads[i],8));
        assert(!connected(pads[i+1],8));
    }
    const allOpen=reach(0,[]);
    for(const [x,z] of [[0,11],[50.5,4],[92,11],[225.5,8]])assert(allOpen(x,z),'Blocked '+x+','+z);
    const bossRoom=reach(171,[depths[3]]);
    assert(!bossRoom(121,8) && bossRoom(225.5,8));
});
