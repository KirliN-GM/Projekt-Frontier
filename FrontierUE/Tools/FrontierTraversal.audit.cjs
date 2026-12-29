// node Tools/FrontierTraversal.audit.cjs [path to compiled FrontierTraversal.test.cpp]
// Add --identity=Saved/WindowsQA/Coop/Identity/Release to cross-check the two
// UE passes produced by CheckCoop.ps1 -Identity -Size 3 -Maps ((1..15)+(17..21)).
// No writes or game process. Feed the deployed maps into the native movement rules.
'use strict';
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const {spawnSync}=require('node:child_process');
const read=name=>fs.readFileSync(path.resolve(__dirname,'../Content/FrontierData',name));
const args=process.argv.slice(2);
const identity=args.find(a=>a.startsWith('--identity='))?.slice('--identity='.length);
const binary=path.resolve(args.find(a=>!a.startsWith('--'))||path.join(__dirname,'../Saved/WindowsQA/Traversal/FrontierTraversal.exe'));
if(identity!==undefined)assert(identity.trim(),'provide the folder containing Identity-3-*-*');
const barriers=fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/FrontierHabitatSites.inl'),'utf8');
const sites=[...barriers.matchAll(/{([-\d,]+)}/g)].map(m=>m[1].split(',').map(Number));
const speeds=JSON.parse(read('Campaign.json')).classes.map(c=>c.speed*100);
assert(speeds.length>=6&&speeds.every(v=>Number.isFinite(v)&&v>0));
const {abs,cos,sin,PI,floor,min,max,hypot}=Math;
const angles=[0,.45,-.45];
const travel=.7,apex=300;
assert(max(...speeds)<=575 && min(...speeds)>=425,'adjust the runtime sweep and sprint bounds');
let routes=read('ColonyRoutes.bin');
assert.equal(routes.toString('ascii',0,4),'FCR5');
let p=4;
const int=()=>routes.readInt32LE((p+=4)-4);
function elevation(id){
    if(id===1)return [];
    assert.equal(int(),id); int();
    const course=Array.from({length:int()},()=>routes.readInt16LE((p+=4)-2));
    for(let i=0;i<3;i++)for(let n=int();n>0;n--){
        p+=12;
        if(i===0){
            for(let s=0;s<2;s++){const bytes=int();p+=bytes;}
            p+=4;
        }
    }
    return course;
}
const prefixes=new Map();
function hulls(id){
    if(id===1)return JSON.parse(read('MapOne.json')).boxes.filter(b=>b.solid).map(b=>({
        x:b.p[2]*100,y:b.p[0]*100,z:b.p[1]*100,d:b.s[2]*100,w:b.s[0]*100,h:b.s[1]*100,
        yaw:b.yaw,pitch:b.pitch||0,ground:0
    }));
    const file=read('Colony'+String(id).padStart(2,'0')+'.bin');
    assert.equal(file.toString('ascii',0,4),'FCO5');
    assert.equal(file.readInt32LE(4),id);
    const b=zlib.inflateSync(file.subarray(12),{maxOutputLength:48*1024*1024});
    assert.equal(b.length,file.readInt32LE(8));
    prefixes.set(id,b.subarray(0,4+36*b.readInt32LE(0)).toString('hex'));
    let k=4;
    const f=()=>b.readFloatLE((k+=4)-4);
    return Array.from({length:b.readInt32LE(0)},()=>({
        x:f(),y:f(),z:f(),d:f()*100,w:f()*100,h:f()*100,yaw:f(),pitch:f(),ground:b.readInt32LE((k+=4)-4)
    }));
}
const input=[],info=[];
for(let id=1;id<=21;id++){
    if(id===16){
        elevation(id); // retain and consume the verification fixture only
        assert.equal(p,routes.length);
        routes=read('VoyageRoutes.bin');
        assert.equal(routes.toString('ascii',0,4),'FCR5');
        p=4;
        continue;
    }
    const levels=elevation(id),boxes=hulls(id),shields=sites.filter(b=>b[0]===id);
    const decks=boxes.filter(b=>b.ground && !b.pitch && b.z>400 && abs(b.h-25)<.01 && abs(b.w-540)<.01);
    assert.equal(decks.length,id>=17?4:({12:10,13:3,14:5,15:4})[id]||0);
    assert(decks.every(b=>b.yaw===0),'deck dimensions need local projection on '+id);
    assert(shields.length>0&&shields.every(b=>b[7]>=120&&b[7]<=132));
    // A centred run-up at each class's base speed. At both first and last
    // overlap, even the rectangular bounds of the 48 cm capsule must clear it.
    for(const shield of shields)for(const speed of speeds)for(const slope of angles){
        const time=travel/2-(48+shield[5]/2)*hypot(1,slope)/speed;
        const height=4*apex*(time/travel)*(1-time/travel);
        assert(time>0&&height>shield[7]+5,'insufficient jump over cover on '+id);
    }
    assert(boxes.every(b=>!b.pitch||((id===1||b.ground)&&abs(b.pitch)<46)));
    input.push([id,boxes.length,levels.length,prefixes.get(id)||'',...levels].join(' '));
    for(const b of boxes){
        const t=max(0,min(levels.length-1,b.x/50)),i=floor(t);
        const local=(levels[i]||0)*(1-t+i)+(levels[i+1]||0)*(t-i);
        const yaw=b.yaw*PI/180,pitch=b.pitch*PI/180;
        const planar=abs(cos(pitch))*b.d+abs(sin(pitch))*b.h;
        const halfX=(abs(cos(yaw))*planar+abs(sin(yaw))*b.w)*.5;
        const halfY=(abs(sin(yaw))*planar+abs(cos(yaw))*b.w)*.5;
        const top=b.z+(abs(cos(pitch))*b.h+abs(sin(pitch))*b.d)*.5;
        assert([halfX,halfY,b.h,top,local].every(Number.isFinite));
        input.push([b.x,b.y,b.z,halfX,halfY,b.h,top,local,b.ground,+!!b.pitch].join(' '));
    }
    info.push({id,hulls:boxes.length,ramps:boxes.filter(b=>b.pitch).length,decks:decks.length,shields:shields.length});
}
assert.equal(p,routes.length);
const run=spawnSync(binary,['--survey'],{input:input.join('\n')+'\n',encoding:'utf8'});
if(run.error)throw run.error;
assert.equal(run.status,0,run.stderr);
const lines=run.stdout.trim().split(/\r?\n/);
assert.equal(lines.length,20);
const rows=info.map((row,i)=>{
    const [id,terrain,low,fixedLow,guards,uphill,supports,natural,tall,raised,exposed,deckLinks,links,added,deckCrossings]=lines[i].split(' ').map(Number);
    assert.equal(id,row.id);
    assert.equal(terrain+low+guards+supports+natural,row.hulls);
    assert.equal(supports,4*row.decks);
    if(id>=17){
        assert(low>0 && low<row.hulls && fixedLow>=0,'inspect low terrain on '+id);
        assert.equal(row.shields,11);
    }else{
        assert.equal(low,({11:76,12:104,14:12,15:12})[id]||0,'low obstacles on '+id);
        assert.equal(fixedLow,({1:5,2:3,11:25,12:100,13:3,14:19,15:50})[id]||0,'fixed structures on '+id);
    }
    assert.equal(uphill>0,id>=2&&id<=10);
    assert.equal(deckLinks>0,row.decks>0);
    assert.equal(deckCrossings>0,row.decks>0);
    if(id<=15)assert.equal(added>0,id>=2&&id<=10);
    assert(tall>0&&links>0&&exposed>=0&&raised>=0,'missing jump envelope on '+id);
    assert(guards>0&&natural>0);
    return {...row,terrain,low,fixedLow,guards,uphill,supports,natural,tall,raised,exposed,deckLinks,links,added,deckCrossings};
});
const totals={id:'all'};
for(const key of Object.keys(rows[0]).slice(1))totals[key]=rows.reduce((n,r)=>n+r[key],0);
console.table([...rows,totals]);
assert(totals.exposed>0,'negative control: removing the guards must expose some tall walls');
console.log('PASS: '+sites.length*speeds.length*angles.length+' centred and oblique ballistic arcs over tactical cover.');
console.log('PASS: '+rows.length+' maps, '+totals.tall+' tall solids, '+totals.links+' nearby surface pairs including '+totals.deckLinks+' upper approaches.');
console.log('PASS: '+totals.deckCrossings+' lower-to-upper deck crossing checks. '+totals.added+' additional guards vs. the previous 6 m search.');
console.log('Without guards, '+totals.exposed+' tall solids would fail the conservative clearance test.');

if(identity){
    // Count unique scenarios once. The second pass must reproduce the
    // same physical probes after the mission state was written to disk.
    const sums={straight:0,diagonal:0,wallArcs:0,elevated:0,coverArcs:0};
    for (const row of rows){
        let before;
        for(const pass of [0,1]){
            const caseID='Identity-3-'+row.id+'-'+pass;
            const log=path.resolve(identity,caseID,'Test.log');
            assert(fs.existsSync(log),'missing UE traversal log '+log);
            const content=fs.readFileSync(log,'utf8');
            assert(!/FRONTIER_(?:JUMP_AUDIT|TRAVERSAL_AUDIT|IDENTITY) FAIL/.test(content),caseID);
            function check(label,fields){
                const matches=content.split(/\r?\n/).filter(line=>line.includes('FRONTIER_'+label+' map='));
                assert.equal(matches.length,1,caseID+' '+label);
                const values=Object.fromEntries([...matches[0].matchAll(/\b(\w+)=([0-9.]+)\b/g)].map(m=>[m[1],Number(m[2])]));
                for(const [key,value] of Object.entries({map:row.id,...fields}))
                    assert.equal(values[key],value,caseID+' '+label+' '+key);
                return values;
            }
            check('IDENTITY PASS',{size:3,read:pass});
            check('WALL_GUARDS',{count:row.guards,fixedLow:row.fixedLow,vaultable:row.low,
                  uphill:row.uphill,supports:row.supports,raised:row.raised});
            check('TRAVERSAL_AUDIT PASS',{guards:row.guards,shields:row.shields,upper:row.decks});
            const jump=check('JUMP_AUDIT PASS',{tall:row.tall,extended:row.tall-row.natural,
                  natural:row.natural,coverArcs:row.shields*angles.length,apex});
            assert(jump.straight>0 && jump.diagonal>0 && jump.wallArcs>0 &&
                jump.elevated>=0 && jump.elevated<=jump.wallArcs,caseID+' sweep coverage');
            if(pass)assert.deepEqual(jump,before,caseID+' inconsistent physical probes');
            else{
                before=jump;
                for(const key of Object.keys(sums))sums[key]+=jump[key];
            }
        }
    }
    assert(sums.elevated>0,'no uphill probes in UE');
    console.log('PASS: '+rows.length*2+' UE logs match native geometry. Unique UE probes:',sums);
}
