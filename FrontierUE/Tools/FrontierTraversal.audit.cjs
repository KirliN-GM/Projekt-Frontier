// node Tools/FrontierTraversal.audit.cjs [path to compiled FrontierTraversal.test.cpp]
// No writes or game process. Feed the deployed maps into the native movement rules.
'use strict';
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const {spawnSync}=require('node:child_process');
const read=name=>fs.readFileSync(path.resolve(__dirname,'../Content/FrontierData',name));
const binary=path.resolve(process.argv[2]||path.join(__dirname,'../Saved/WindowsQA/Traversal/FrontierTraversal.exe'));
const barriers=fs.readFileSync(path.resolve(__dirname,'../Source/Frontier/FrontierHabitatSites.inl'),'utf8');
const sites=[...barriers.matchAll(/{([-\d,]+)}/g)].map(m=>m[1].split(',').map(Number));
const speeds=JSON.parse(read('Campaign.json')).classes.map(c=>c.speed*100);
assert(speeds.length>=6&&speeds.every(v=>Number.isFinite(v)&&v>0));
const {abs,cos,sin,PI,floor,min,max,hypot}=Math;
const routes=read('ColonyRoutes.bin');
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
    let k=4;
    const f=()=>b.readFloatLE((k+=4)-4);
    return Array.from({length:b.readInt32LE(0)},()=>({
        x:f(),y:f(),z:f(),d:f()*100,w:f()*100,h:f()*100,yaw:f(),pitch:f(),ground:b.readInt32LE((k+=4)-4)
    }));
}
const input=[],info=[];
for(let id=1;id<=15;id++){
    const levels=elevation(id),boxes=hulls(id),shields=sites.filter(b=>b[0]===id);
    const decks=boxes.filter(b=>b.ground && !b.pitch && b.z>400 && abs(b.h-25)<.01 && abs(b.w-540)<.01);
    assert.equal(decks.length,({12:10,13:3,14:5,15:4})[id]||0);
    assert(shields.length>0&&shields.every(b=>b[7]>=120&&b[7]<=132));
    // A centred run-up at each class's base speed. At both first and last
    // overlap, even the rectangular bounds of the 48 cm capsule must clear it.
    for(const shield of shields)for(const speed of speeds){
        const time=.35-(48+shield[5]/2)/speed;
        const height=4*300*(time/.7)*(1-time/.7);
        assert(time>0&&height>shield[7]+5,'insufficient jump over cover on '+id);
    }
    assert(boxes.every(b=>!b.pitch||((id===1||b.ground)&&abs(b.pitch)<46)));
    input.push([id,boxes.length,levels.length,...levels].join(' '));
    for(const b of boxes){
        const t=max(0,min(levels.length-1,b.x/50)),i=floor(t);
        const local=(levels[i]||0)*(1-t+i)+(levels[i+1]||0)*(t-i);
        const radians=b.yaw*PI/180,halfX=(abs(cos(radians))*b.d+abs(sin(radians))*b.w)*.5;
        const halfY=(abs(sin(radians))*b.d+abs(cos(radians))*b.w)*.5;
        const top=b.z+b.h/2;
        let support=[-10000,0,0,0,0];
        for(const deck of decks){
            assert.equal(deck.yaw,0);
            const dx=abs(deck.x-b.x)-deck.d/2,dy=abs(deck.y-b.y)-deck.w/2;
            if(dx<=0&&dy<=0)support=[deck.z-deck.h/2,b.x-deck.x,b.y-deck.y,deck.d/2,deck.w/2];
            if(!b.ground&&top-local>=500&&top<=800)
                assert(hypot(max(0,dx-halfX),max(0,dy-halfY))>600,'shell near upper deck on '+id);
        }
        input.push([b.d,b.w,b.h,top,local,b.x,halfX,b.ground,+!!b.pitch,...support].join(' '));
    }
    info.push({id,hulls:boxes.length,ramps:boxes.filter(b=>b.pitch).length,decks:decks.length,shields:shields.length});
}
const run=spawnSync(binary,['--survey'],{input:input.join('\n')+'\n',encoding:'utf8'});
if(run.error)throw run.error;
assert.equal(run.status,0,run.stderr);
const lines=run.stdout.trim().split(/\r?\n/);
assert.equal(lines.length,15);
const rows=info.map((row,i)=>{
    const [id,terrain,low,fixedLow,guards,uphill,supports,natural]=lines[i].split(' ').map(Number);
    assert.equal(id,row.id);
    assert.equal(terrain+low+guards+supports+natural,row.hulls);
    assert.equal(supports,4*row.decks);
    assert.equal(low,({11:76,12:104,14:12,15:12})[id]||0,'low obstacles on '+id);
    assert.equal(fixedLow,({1:5,2:3,11:25,12:100,13:3,14:19,15:50})[id]||0,'fixed structures on '+id);
    assert.equal(uphill>0,id>=2&&id<=10);
    assert(guards>0&&natural>0);
    return {...row,terrain,low,fixedLow,guards,uphill,supports,natural};
});
const totals={id:'all'};
for(const key of Object.keys(rows[0]).slice(1))totals[key]=rows.reduce((n,r)=>n+r[key],0);
console.table([...rows,totals]);
console.log('PASS: '+sites.length*speeds.length+' theoretical jumps at full base speed over tactical cover.');
console.log('PASS: 15 maps, collision classification, uphill approaches and upper deck support.');
