// Deterministic placement of physical cover. Run node Tools/HabitatLayout.cjs
// to validate the installed table or --emit to print the replacement table.
'use strict';
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const {sin,cos,abs,round,PI,hypot,min,max}=Math;
const src=n=>path.resolve(__dirname,'../Source/Frontier/Frontier'+n);
const data=n=>fs.readFileSync(path.resolve(__dirname,'../Content/FrontierData/'+n));
function reader(b,p=0){
    const take=n=>{p+=n;return p-n;};
    const int=()=>b.readInt32LE(take(4));
    const cm=()=>b.readInt16LE(take(2))*.01;
    const f=()=>b.readFloatLE(take(4));
    const points=jobs=>Array.from({length:int()},()=>{
        const position=[f()*.01,f()*.01,f()*.01];
        if(jobs){take(int());take(int());f();}
        return position;
    });
    return {int,cm,f,points};
}
let routes=reader(data('ColonyRoutes.bin'),4);
const world=fs.readFileSync(src('WorldSites.inl'),'utf8');
const patrol=fs.readFileSync(src('RangeRules.h'),'utf8').split('FPost Posts[]=')[1].split('};')[0];
function hull(id){
    const solid=[];
    // Conservative AABBs (including the pitch of all accessible upper ramps).
    function box(x,y,z,l,w,h,yaw,pitch){
        const c=abs(cos(yaw*PI/180)),s=abs(sin(yaw*PI/180));
        const a=abs(cos(pitch*PI/180)),b=abs(sin(pitch*PI/180));
        solid.push({x,y,z,dx:(c*(l*a+h*b)+s*w)/2,dy:(s*(l*a+h*b)+c*w)/2,
            dz:(h*a+l*b)/2,flat:b<.001&&s*c<.001});
    }
    if(id===1){
        for(const t of JSON.parse(data('MapOne.json')).boxes)
            if(t.solid)box(t.p[2],t.p[0],t.p[1],t.s[2],t.s[0],t.s[1],t.yaw,t.pitch||0);
    }else{
        const b=data('Colony'+String(id).padStart(2,'0')+'.bin');
        const {int,f}=reader(zlib.inflateSync(b.subarray(12)));
        for(let i=int();i>0;i--){box(f()*.01,f()*.01,f()*.01,f(),f(),f(),f(),f());int();}
    }
    return solid;
}
const names=['Deck','Khepri','Nereida','Stratos','Eden','Borealis','Vulcan','Helix','Lumen','Nexus','Rusthaven','Helios','Ferrum','Night Arcade','Polar Station'];
const ease=t=>t<=0?0:t>=1?1:t*t*(3-2*t);
const truck=x=>-5.3+9.5*ease((x-47)/17)-8.2*ease((x-79)/16);
const chosen=[];
for(let id=1;id<=21;++id){
    if(id===16){
        assert.equal(routes.int(),16);
        routes=reader(data('VoyageRoutes.bin'),4);
        continue;
    }
    const ship=id===1,all=hull(id),reserved=[],props=[];
    let axis,count=5,guardStart=0;
    if(ship){
        reserved.push([4.2,52.72],[11.18,94],[11,0],[8,225.5]);
        for(const p of patrol.matchAll(/{\d+,\d+,\d+,(-?\d+),(-?\d+)}/g))
            reserved.push([+p[2]/100,+p[1]/100]);
        assert(reserved.length>=29);
    }else{
        assert.equal(routes.int(),id);
        count=routes.int();
        axis=Array.from({length:routes.int()},()=>[routes.cm(),routes.cm()]);
        reserved.push([6,0],...routes.points(true),...routes.points());
        guardStart=reserved.length;
        reserved.push(...routes.points());
        if(id>=6&&id<=10)for(const s of [id===7?3:id===9?5:4,id===6?7:id===7?6:id]){
            const x=(s-1)*50+6;reserved.push([x,axis[2*x][0]]);
        }
    }
    for(const entry of world.matchAll(/{([-\d,]+)}/g)){
        const [map,kind,x,y]=entry[1].split(',').map(Number);
        if(map===id)props.push({x:x/100,y:y/100,r:kind===-1?4.7:kind===3?2.16:1.26,kind});
    }
    assert(props.length>4);
    const route=d=>ship?[8,0]:axis[round(2*d)];
    if(id>=17){
        // The FCO5 deck geometry reserves one shield in every pre-boss district.
        // Match WorldSites' physical exclusion radii, then check the full lane
        // and a one-metre detour around each stand against the static hull.
        assert.equal(count,12);
        const clear=all.filter(b=>b.z+b.dz>.08&&b.z-b.dz<2.1);
        const base=all.filter(b=>b.flat&&abs(b.z+b.dz)<.054);
        const dx=.36,dy=1.16;
        for(let sector=0;sector<count-1;sector++){
            const wide=(id===19||id===21)&&sector%3===0;
            const x=sector*50+(wide?24.5:31.5),y=-5.65;
            const tag='Map '+id+' sector '+sector;
            const distance=(a,b)=>hypot(max(0,abs(x-a)-dx),max(0,abs(y-b)-dy));
            assert([-2,-1,0,1,2].every(t=>abs(route(x+t)[0]-y)>=2.4+dy && abs(route(x+t)[1])<.016),tag+' lane');
            assert(reserved.every(([a,b],n)=>distance(a,b)>=(n<guardStart?3.05:1)),tag+' route');
            assert(props.every(p=>distance(p.x,p.y)>=(p.kind===-1?2.75:p.kind===3?1.95:1.04)),tag+' props');
            assert(!clear.some(b=>abs(b.x-x)<dx+1.00+b.dx&&abs(b.y-y)<dy+1.00+b.dy),tag+' exit');
            for(let i=-5;i<=5;i++)for(let j=-5;j<=5;j++){
                const a=x+i*(dx+1)/5,b=y+j*(dy+1)/5;
                assert(base.some(o=>abs(o.x-a)<o.dx+.001&&abs(o.y-b)<o.dy+.001),tag+' floor');
            }
            chosen.push([id,sector,x,y,0,.72,2.32,1.25]);
        }
        continue;
    }
    const lanes=ship?[[34,60],[76,106]]:id===2?[[11,36],[50,88],[100,149],[161,183]]:
        Array.from({length:count-1},(_,i)=>[i*50+11,i*50+41]);
    const n0=chosen.length;
    for(const [lo,hi] of lanes){
        const sector=ship?(lo<65?1:2):id===2?lanes.findIndex(pair=>pair[0]===lo):Math.floor(lo/50);
        const width=2.2+((id+sector)%4)*.16,depth=.68+(id%3)*.08,height=1.2+((id+sector)%4)*.04;
        const dx=(ship?width:depth)*.5,dy=(ship?depth:width)*.5;
        const distance=(x,y,a,b)=>hypot(max(0,abs(x-a)-dx),max(0,abs(y-b)-dy));
        let best=null,score=Infinity;
        for(let d=lo;d<=hi;++d){
            const [mid,z]=route(d);
            if([-2,-1,1,2].some(t=>abs(route(d+t)[1]-z)>.016))continue;
            const objects=all.filter(b=>abs((ship?b.y:b.x)-d)<2.6+(ship?b.dy:b.dx));
            const base=objects.filter(b=>b.flat&&abs(b.z+b.dz-z)<.054);
            const obstacles=objects.filter(b=>b.z+b.dz>z+.08&&b.z-b.dz<z+5.1);
            for(const f of [4.25,4.75,5.25,5.75,6.25,6.75,7.25,7.75,8.25])for(const sign of [-1,1]){
                const x=ship?mid+sign*f:d,y=ship?d:mid+sign*f;
                const merit=f+abs(d-(lo+hi)*.5)*.24+((id+sector)%2===(sign===1?1:0)?0:1.7);
                if(merit>=score)continue;
                // The main route stays at least 4.8 m wide, even on bends.
                if([-2,-1,0,1,2].some(t=>abs((ship?x:y)-route(d+t)[0])<2.4+width*.5))continue;
                if(id===2&&d<117&&[-2,0,2].some(t=>abs(y-truck(d+t))<2.7+dy))continue;
                if(reserved.some(([a,b])=>distance(x,y,a,b)<3.05))continue;
                if(props.some(p=>distance(x,y,p.x,p.y)<p.r+1.67))continue;
                if(props.some(p=>p.kind===-1&&abs((ship?y:x)-(ship?p.y:p.x))<4.2))continue;
                if(obstacles.some(b=>abs(b.x-x)<dx+1.64+b.dx&&abs(b.y-y)<dy+1.64+b.dy))continue;
                // Both lateral detours, both ends and the obstacle itself
                // must be backed by the same level of flat walkable ground.
                const onBase=(a,b)=>base.some(o=>abs(o.x-a)<o.dx+.001&&abs(o.y-b)<o.dy+.001);
                let ok=true;
                for(let i=-5;i<=5&&ok;i++)for(let j=-5;j<=5&&ok;j++)
                    ok=onBase(x+i*(dx+1.56)/5,y+j*(dy+1.56)/5);
                if(!ok)continue;
                best=[id,sector,x,y,z,depth,width,height];score=merit;
            }
        }
        if(best)chosen.push(best);
    }
    assert(chosen.length>n0,'No tactical position on '+id);
}
let generated='// Tools/HabitatLayout.cjs. Map, sector, floor XYZ, depth, width, height (cm).\n';
for(let id=1;id<=21;id++){
    if(id<=15)generated+='    // '+names[id-1]+'\n';
    for(const [map,sector,...values] of chosen)if(id===map)
        generated+='    {'+[map,sector,...values.map(t=>round(t*100))].join(',')+'},\n';
}
if(process.argv.includes('--emit'))process.stdout.write(generated);
else{
    assert.equal(fs.readFileSync(src('HabitatSites.inl'),'utf8').replace(/\r/g,'').trim(),generated.trim());
    console.log('Verified '+chosen.length+' low barriers on 20 maps with both detours, central lane and reserved points clear.');
}
