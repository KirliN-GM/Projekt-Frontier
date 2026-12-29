// node --test Tools/Colony.test.cjs
// No game engine, network, player data or writes. Parse the actual staged inputs
// independently of the C# producer and C++ consumer, then walk their collision grid.
'use strict';
const fs=require('node:fs');
const path=require('node:path');
const zlib=require('node:zlib');
const assert=require('node:assert/strict');
const test=require('node:test');
const {abs,min,max,cos,sin,tan,PI,hypot,floor,ceil,round}=Math;
const read=name=>fs.readFileSync(path.resolve(__dirname,'../Content/FrontierData/',name));

function reader(b){
    let at=0;
    const take=size=>{assert(size>=0&&at+size<=b.length,'truncated input');at+=size;return at-size;};
    const int=()=>b.readInt32LE(take(4));
    const short=()=>b.readInt16LE(take(2));
    const float=()=>{const v=b.readFloatLE(take(4));assert(Number.isFinite(v));return v;};
    const string=()=>{const n=int();assert(n>0&&n<=512);return b.toString('utf8',take(n),at);};
    const point=()=>[float()*.01,float()*.01,float()*.01]; // UE X forward, Y lateral, Z elevation
    const end=()=>assert.equal(at,b.length);
    return {take,int,short,float,string,point,end};
}
function loadRoutes(bytes,voyage=false){
    const r=reader(bytes);
    assert.equal(bytes.toString('ascii',r.take(4),4),'FCR5');
    const maps=new Map();
    for(let id=voyage?17:2;id<=(voyage?21:16);id++){
        assert.equal(r.int(),id);
        const count=r.int();
        assert.equal(count,voyage?12:[5,10,6,6,8,9,10,11,12,12,12,12,12,12,12][id-2]);
        const end=id===2?264:50*count+20;
        assert.equal(r.int(),end*2+1);
        const course=Array.from({length:2*end+1},()=>[r.short()*.01,r.short()*.01]);
        assert(course.every(([l,h])=>abs(l)<=12 && h>=0 && h<=8),'FSurvey limits on map '+id);
        const tasks=voyage?14:max(1,id-2);
        assert.equal(r.int(),tasks);
        const jobs=Array.from({length:tasks},()=>({p:r.point(),pl:r.string(),en:r.string(),hold:r.float()}));
        assert.equal(r.int(),id<4?2:id<8?3:4);
        const side=Array.from({length:id<4?2:id<8?3:4},r.point);
        const n=r.int();
        assert(n>=20&&n<100);
        const posts=Array.from({length:n},r.point);
        if(voyage){
            assert.equal(jobs.filter(j=>j.p[2]===4.5).length,4,'missing elevated objective on '+id);
            assert.equal(new Set(jobs.map(j=>String(j.p))).size,tasks,'overlapping objectives on '+id);
            assert.equal(new Set(posts.map(String)).size,n,'overlapping spawns on '+id);
            assert.equal(new Set(side.map(String)).size,3);
            assert.deepEqual(side[0],side[3],'missing return to the mission giver on '+id);
        }
        maps.set(id,{id,count,end,course,jobs,side,posts});
    }
    r.end();return maps;
}
const routes=new Map([...loadRoutes(read('ColonyRoutes.bin')),...loadRoutes(read('VoyageRoutes.bin'),true)]);
const file=id=>'Colony'+String(id).padStart(2,'0')+'.bin';
function decode(id,bytes){
    assert.equal(bytes.toString('ascii',0,4),'FCO5');
    assert.equal(bytes.readUInt32LE(4),id);
    const b=zlib.inflateSync(bytes.subarray(12),{maxOutputLength:48*1024*1024});
    assert.equal(b.length,bytes.readUInt32LE(8));
    const r=reader(b);
    const n=r.int();assert(n>=400&&n<=4096);
    const solids=Array.from({length:n},()=>{
        const [u,v,h]=r.point(),d=r.float(),w=r.float(),thick=r.float();
        const yaw=r.float()*PI/180,pitch=r.float()*PI/180,deck=r.int();
        assert(d>0&&w>0&&thick>0&&max(d,w,thick)<700);
        assert(abs(pitch)<46*PI/180,'unwalkable grade');
        assert(deck===0||deck===1);
        return {u,v,h,d,w,thick,yaw,pitch,deck};
    });
    let vertices=0,faces=0,lit=0,roofs=0;
    const crossings=new Set(),sections=new Set();
    const {course}=routes.get(id),painted=new Uint8Array(course.length);
    const chunks=r.int();assert(chunks>10&&chunks<=512);
    for(let i=0;i<chunks;i++){
        const code=r.take(4),sec=b[code],cut=b[code+1],light=b[code+2];
        assert(sec<routes.get(id).count&&cut<=4&&light<=6&&b[code+3]===0);
        const v=r.int(),k=r.int();
        assert(v>=3&&v<=65535&&k>=3&&k%3===0&&k<=1000000);
        if(cut===2)crossings.add(sec+1);
        if(cut===1)roofs+=v;
        if(light)lit+=v;
        if(!light&&!cut)sections.add(sec);
        vertices+=v;faces+=k/3;
        const vi=r.take(v*18);
        for(let p=vi;p<vi+v*18;p+=18){
            const x=b.readInt32LE(p),y=b.readInt32LE(p+4),z=b.readInt32LE(p+8);
            if(max(abs(x),abs(y),abs(z))>1200000)throw Error('vertex outside world envelope');
            const a=b.readInt8(p+12),c=b.readInt8(p+13),d=b.readInt8(p+14);
            if(abs(a*a+c*c+d*d-127*127)>300)throw Error('invalid normal');
        }
        const ix=r.take(k*2);
        for(let p=ix;p<ix+2*k;p+=2)if(b.readUInt16LE(p)>=v)throw Error('invalid triangle index');
        if(light||cut)continue;
        // A collision surface can appear completely invisible when Unity used
        // Cull Off and a floor polygon is wound downwards. Independently raycast
        // the up-facing rendered triangles every half metre along the route.
        for(let p=ix;p<ix+2*k;p+=6){
            const a=vi+b.readUInt16LE(p)*18,c=vi+b.readUInt16LE(p+2)*18,d=vi+b.readUInt16LE(p+4)*18;
            const x=b.readInt32LE(a),y=b.readInt32LE(a+4),z=b.readInt32LE(a+8);
            if(abs(y)>50000||z>8500||z< -1000)continue;
            const dx=b.readInt32LE(c)-x,dy=b.readInt32LE(c+4)-y,ex=b.readInt32LE(d)-x,ey=b.readInt32LE(d+4)-y;
            const area=dx*ey-dy*ex;
            if(area>=0)continue;
            const first=max(0,ceil((x+min(0,dx,ex))/500)),last=min(course.length-1,floor((x+max(0,dx,ex))/500));
            for(let j=first;j<=last;j++){
                if(painted[j])continue;
                const u=j*500-x,v=course[j][0]*1000-y;
                const k1=(u*ey-v*ex)/area,k2=(dx*v-dy*u)/area;
                if(k1<-.00001||k2<-.00001||k1+k2>1.00001)continue;
                const top=z*(1-k1-k2)+b.readInt32LE(c+8)*k1+b.readInt32LE(d+8)*k2;
                if(abs(top-course[j][1]*1000)<140)painted[j]=1;
            }
        }
    }
    r.end();
    const gaps=[];
    for(let i=12;i<=(id===2?502:course.length-19);i++)if(!painted[i])gaps.push(i*.5);
    assert(!gaps.length,'unpainted route at '+gaps.slice(0,10)+' m, '+gaps.length+' stations');
    assert.equal(sections.size,routes.get(id).count);
    assert(vertices<=1500000,'runtime vertex budget exceeded');
    assert(lit>100&&roofs>0&&faces>50000&&vertices>150000);
    const expected={12:[1,2,3,4,5,6,7,9,10,11],13:[3,6,9],14:[2,4,7,9,11],15:[2,5,7,10]};
    assert.deepEqual([...crossings].sort((a,b)=>a-b),id>=17?[2,5,8,11]:expected[id]||[]);
    return {solids,vertices,faces,lit,crossings};
}

// Sweep a 48 cm-radius character with 4 cm extra clearance. Evaluate every
// wall in its own local frame and check that all original route anchors can
// be reached from the entry apron without jumping over any blockade.
function walk(map,{solids,crossings}){
    const {id,end,course,side,posts,jobs}=map;
    const pitch=.25, left=-39, back=-24, columns=313, rows=4*(end-back+4)+1;
    const cell=(u,v)=>round((u-back)/pitch)*columns+round((v-left)/pitch);
    const bins=new Uint8Array(columns*rows),queue=new Int32Array(bins.length);
    const decks=solids.filter(o=>o.deck);
    for(const o of solids){
        const {u,v,d,w,yaw}=o,c=cos(yaw),s=sin(yaw);
        if(o.deck)continue;
        const du=abs(d*c/2)+abs(w*s/2)+.55,dv=abs(w*c/2)+abs(d*s/2)+.55;
        for(let y=max(0,floor((u-back-du)/pitch));y<=min(rows-1,ceil((u-back+du)/pitch));y++)
        for(let x=max(0,floor((v-left-dv)/pitch));x<=min(columns-1,ceil((v-left+dv)/pitch));x++){
            const forward=back+y*pitch-u,lateral=left+x*pitch-v;
            const a=max(0,abs(forward*c+lateral*s)-d/2),b=max(0,abs(lateral*c-forward*s)-w/2);
            if(a*a+b*b<=.52*.52)bins[y*columns+x]=1;
        }
    }
    // Ground under a rising ramp is blocked until there is head room for
    // the 196 cm capsule. The upper central section remains independently usable.
    for(const n of crossings){
        const start=(n-1)*50;
        for(const z of [7,38])for(let i=-12;i<=12;i++)for(let j=0;j<=20;j++)
            bins[cell(start+z+j*pitch,i*pitch)]=1;
    }
    let head=0,tail=0;
    function enter(i){if(!bins[i]){bins[i]=2;queue[tail++]=i;}}
    enter(cell(6,0));
    while(head<tail){
        const i=queue[head++];
        if(i<columns || i>=bins.length-columns || i%columns===0 || i%columns===columns-1)throw Error('leaking perimeter');
        enter(i-1);enter(i+1);enter(i-columns);enter(i+columns);
    }
    const gate=id===2?207:id===16?549:end-70;
    const core=[[6,0], [gate,0],[gate+5,0],[id===2?239:id===16?575:gate+25,0],[id===2?251:end-9,0]];
    // The UE door covers 48 metres at this station. There must be no
    // reachable bypass along either bank when it is closed.
    for(let i=0;i<columns;i++){
        const lateral=left+i*pitch;
        if(abs(lateral)>=24.52)assert.notEqual(bins[cell(gate,lateral)],2,'bypass at '+lateral);
    }
    const floorTops=(forward,lateral)=>decks.flatMap(o=>{
        if(abs(lateral-o.v)>o.w*.5 || abs(o.yaw)>.001)return [];
        const delta=forward-o.u;
        if(abs(delta+sin(o.pitch)*o.thick/2)>o.d*.5*cos(o.pitch)+.002)return [];
        return [o.h+delta*tan(o.pitch)+o.thick*.5/cos(o.pitch)];
    });
    // Validate the actual oriented collision boxes, including transitions at
    // the lips, against the independently exported Unity height curve.
    for(let j=0;j<course.length;j++){
        const [l,h]=course[j],u=j*.5;
        const peaks=floorTops(u,l);
        assert(peaks.some(p=>abs(p-h)<.06),'Missing deck at '+[u,l,h,peaks]);
    }
    for(const n of crossings){
        const start=(n-1)*50;
        for(const z of [6,25,44])assert.equal(bins[cell(start+z,0)],2,'underpass or landing blocked '+[n,z]);
        for(let i=0;i<=144;i++){
            const z=7+i*.25, high=4.5*min(1,(z-7)/9,(43-z)/9);
            const peaks=floorTops(start+z,0);
            assert(peaks.some(y=>abs(y-high)<.01),'broken upper deck at '+[n,z]);
            if(z>=16&&z<=34)assert(peaks.some(y=>abs(y)<.01),'missing lower deck');
        }
    }
    for(const [u,v,h=0] of [...core,...jobs.map(o=>o.p),...side,...posts]){
        const upper=h>4&&crossings.has(1+floor(u/50));
        if(!upper)assert.equal(bins[cell(u,v)],2,'unreachable '+[u,v,h]);
        else if(id>=17){
            assert(u%50>=16.52 && u%50<=33.48 && abs(v)<=2.18,'upper post needs capsule room '+[id,u,v,h]);
            for(const box of solids){
                if(box.deck || box.h+box.thick/2<=h || box.h-box.thick/2>h+1.96)continue;
                const dx=u-box.u,dy=v-box.v;
                const along=max(0,abs(dx*cos(box.yaw)+dy*sin(box.yaw))-box.d/2);
                const across=max(0,abs(dy*cos(box.yaw)-dx*sin(box.yaw))-box.w/2);
                assert(hypot(along,across)>.52,'blocked upper post '+[id,u,v,h]);
            }
        }
        assert(floorTops(u,v).some(y=>abs(y-h)<.06),'wrong elevation '+[u,v,h]);
    }
    // Test the full standing height at the nine promoted co-op posts.
    // A valid floor alone would also accept a spawn inside a low ramp.
    if(id!==16)for(let stage=1;stage<=3;stage++){
        const boundary=i=>id===2?[0,68,140,207][i]:round((map.count-1)*i/3)*50;
        const squad=posts.filter(([x])=>x>boundary(stage-1)&&x<boundary(stage)-1.45)
            .sort(([x],[y])=>y-x).slice(0,3);
        assert.equal(squad.length,3);
        squad.forEach(([x,y,z],slot)=>{
            const head=z+(slot===0?1.94:1.64);
            for(const box of solids){
                const dx=x-box.u,dy=y-box.v;
                const along=dx*cos(box.yaw)+dy*sin(box.yaw);
                const lateral=-dx*sin(box.yaw)+dy*cos(box.yaw);
                if(abs(lateral)>box.w*.5 || abs(along)>box.d*.5*cos(box.pitch))continue;
                const centre=box.h+along*tan(box.pitch),half=box.thick*.5/cos(box.pitch);
                assert(centre-half>=head || centre+half<=z+.45,'guard touches roof '+[id,stage,slot,x,y,z]);
            }
        });
    }
    for(const t of jobs)assert(t.pl&&t.en&&t.hold>0&&t.hold<=20);
    assert(jobs.every(t=>t.p[0]<gate));
    assert(tail>40000);
}
for(const id of routes.keys())if(id!==16)test('Colony '+id+' | authored mesh, collision, elevation and reachable objectives',()=>{
    walk(routes.get(id),decode(id,read(file(id))));
});
test('Colony 16 | new sentries and tasks against the existing Arsenal collision survey',()=>{
    const level=JSON.parse(read('Arsenal.json'));
    const solids=level.boxes.filter(o=>o.solid).map(({p:[v,h,u],s:[w,thick,d],kind,yaw,pitch})=>({
        u,v,h,d,w,thick,deck:['floor','ramp','deck'].includes(kind),yaw:yaw*PI/180,pitch:pitch*PI/180
    }));
    const jobs=level.jobs.map(({p:[v,h,u],label,en,hold})=>({p:[u,v,h],pl:label,en,hold:hold||.8}));
    walk({...routes.get(16),jobs},{solids,crossings:new Set([2,4,6,9,11])});
});
test('Reject damaged level packets and incomplete objectives',()=>{
    const bytes=read(file(15));
    assert.throws(()=>decode(15,bytes.subarray(0,bytes.length-1)));
    assert.throws(()=>decode(13,bytes));
    assert.throws(()=>loadRoutes(read('ColonyRoutes.bin').subarray(0,6500)));
    assert.throws(()=>loadRoutes(read('VoyageRoutes.bin').subarray(0,-1),true));
    assert.throws(()=>loadRoutes(read('VoyageRoutes.bin'),false));
    assert.throws(()=>decode(21,read(file(17))));
    assert.throws(()=>decode(21,read(file(21)).subarray(0,-1)));
});
