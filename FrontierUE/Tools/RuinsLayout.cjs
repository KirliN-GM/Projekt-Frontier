// Bake against the same FCO5/FCR5 boxes, routes, deck JSON and actor records
// as HabitatLayout.cjs. Run with --write to regenerate after editing a map.
// Without arguments verifies every chosen footprint against the live data.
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
const ease=t=>t<=0?0:t>=1?1:t*t*(3-2*t);
const truck=x=>-5.3+9.5*ease((x-47)/17)-8.2*ease((x-79)/16);
const chosen=[],stages=JSON.parse(data('Campaign.json')).maps;
const shields=Array.from(fs.readFileSync(src('HabitatSites.inl'),'utf8').matchAll(/{([-\d,]+)}/g),m=>m[1].split(',').map(Number));
// Half extents of the combined solid parts of a site in metres.
const extents={Rover:[1.91,.93],Freight:[1.64,.77],Store:[1.12,.60],Break:[1.91,.42]};
const cm=v=>round(v*100);
const cmValue=v=>cm(v)/100;
let checked=0;
for(let id=1;id<=21;++id){
    if(id===16){
        assert.equal(routes.int(),16);
        routes=reader(data('VoyageRoutes.bin'),4);
        continue;
    }
    const ship=id===1,all=hull(id),reserved=[],props=[];
    let axis,count=5;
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

    const closed=stages[id-1].indoor;
    const lanes=ship?[[-13,17],[34,62],[78,105],[121,156]]:id===2?[[11,36],[50,88],[100,149],[161,183]]:
        Array.from({length:count-1},(_,i)=>[i*50+9,i*50+42]);
    if(ship)reserved.push([12.5,92],[8,49],[8,93],[8,140]);
    if(id===4)reserved.push([25,-8.5]);
    if(id>=17){
        for(const x of [6,75,200,350,423.5,550,568.5,575])reserved.push([x,route(x)[0]]);
        for(const k of [1,4,7,10])reserved.push([50*k+32,-5]);
    }
    const busy=shields.filter(a=>a[0]===id).map(([,s,x,y,z,d,w])=>({
        x:x/100,y:y/100,dx:(ship?w:d)/200,dy:(ship?d:w)/200,gap:2.9
    }));
    const present={Rover:0,Freight:0,Store:0,Break:0,Wall:0};
    function place(sector,kind,x,y,z,yaw,scale,fracture=0){
        const seed=(id*7523+sector*101+cm(x)*17+cm(y)*43)&65535;
        chosen.push([id,sector,'Type::'+kind,cm(x),cm(y),cm(z),yaw,cm(scale),seed,fracture]);
        present[kind]++;
    }
    for(const [sector,[lo,hi]] of lanes.entries()){
        const seed=(id*101+sector*31)%89;
        const prefer=seed%2?1:-1;
        const nearby=all.filter(b=>abs((ship?b.y:b.x)-(lo+hi)/2)<(hi-lo)/2+(ship?b.dy:b.dx)+8);
        const bands=[];
        for(let d=lo;d<=hi;d+=.5){
            const section=nearby.filter(b=>abs((ship?b.y:b.x)-d)<4.4+(ship?b.dy:b.dx));
            const [mid,elevation]=route(d),z=cmValue(elevation);
            const axisSamples=Array.from({length:15},(_,i)=>route(d+i*.5-3.5));
            if(axisSamples.some(([,h])=>abs(h-z)>.04))continue;
            const base=section.filter(b=>b.flat&&abs(b.z+b.dz-z)<.054);
            if(!base.length)continue;
            const solid=section.filter(b=>b.z+b.dz>z+.08&&b.z-b.dz<z+4.4);
            bands.push({d,mid,z,base,solid,axisSamples});
        }
        // Keep all survey positions and both sides of existing vaults clear.
        function findSite(kind,target,side){
            const [l,w]=extents[kind];
            const turn=(ship?90:0)+(seed%44+9)*(side===1?1:-1)+(seed%3===0?180:0);
            let best=null,score=Infinity;
            for(const scale of [1,.86]){
                const yaw=turn+(scale<1?-side*19:0);
                const c=abs(cos(yaw*PI/180)),s=abs(sin(yaw*PI/180));
                const dx=(c*l+s*w)*scale+.015,dy=(s*l+c*w)*scale+.015;
                for(const {d,mid,z,base,solid,axisSamples} of bands){
                    const weight=abs(d-target)*.25+(scale<1?2.45:0);
                    if(weight>score)continue;
                    for(const sign of [side,-side])for(let f=4.5;f<=16;f+=.5){
                        const merit=weight+abs(f-6.75)+(sign===side?0:1.75);
                        if(merit>=score)continue;
                        const x=cmValue(ship?mid+sign*f:d),y=cmValue(ship?d:mid+sign*f);
                        if(id>=17&&abs(y)+dy>14.68)continue;
                        if(ship&&sector===0&&abs(y)<4+dy)continue;
                        if(axisSamples.some(([a])=>abs((ship?x:y)-a)<3.15+(ship?dx:dy)))continue;
                        if(id===2&&d<121&&axisSamples.some((_,i)=>abs(y-truck(d+i*.5-3.5))<2.8+dy))continue;
                        if(solid.some(b=>abs(b.x-x)<dx+1.23+b.dx&&abs(b.y-y)<dy+1.23+b.dy))continue;
                        if(busy.some(b=>abs(b.x-x)<dx+b.gap+b.dx&&abs(b.y-y)<dy+b.gap+b.dy))continue;
                        const dist=(a,b)=>hypot(max(0,abs(x-a)-dx),max(0,abs(y-b)-dy));
                        if(reserved.some(([a,b])=>dist(a,b)<2.95))continue;
                        if(props.some(p=>dist(p.x,p.y)<p.r+1.61||p.kind===-1&&abs(d-(ship?p.y:p.x))<4.2))continue;
                        let ok=true;
                        for(let i=-6;ok&&i<=6;i++)for(let j=-6;ok&&j<=6;j++){
                            const a=x+i*(dx+1.18)/6,b=y+j*(dy+1.18)/6;
                            ok=base.some(o=>abs(o.x-a)<o.dx+.001&&abs(o.y-b)<o.dy+.001);
                        }
                        if(!ok)continue;
                        best={x,y,z,dx,dy,yaw,scale,gap:2.6};score=merit;
                    }
                }
            }
            if(!best)return false;
            busy.push(best);
            place(sector,kind,best.x,best.y,best.z,best.yaw,best.scale);
            checked+=169;
            return true;
        }
        const order=['Rover','Freight','Store','Break'];
        const unplaced=order.filter(k=>!present[k]);
        const main=unplaced.shift()||(sector%4===0?'Rover':order[1+(seed%3)]);
        const second=unplaced.shift()||(!closed&&main!=='Break'?'Break':main==='Store'?'Freight':'Store');
        const found=findSite(main,lo+(hi-lo)*.31,prefer);
        if(found||main!==second)findSite(second,lo+(hi-lo)*.75,-prefer);
        // Patch the exposed face of actual tall hulls, with a matching normal.
        // Leave the full original blocker and high jump guard untouched.
        let scar=null,score=Infinity;
        for(const b of nearby){
            if(!b.flat||b.dz<1.17||min(b.dx,b.dy)<.07)continue;
            const wide=b.dx>=b.dy;
            const span=wide?b.dx:b.dy;
            if(span<1.85)continue;
            const scale=min(1,Math.floor(span*100/2.42)/100,Math.floor(b.dz*200/3.02)/100);
            if(scale<.75)continue;
            const middle=(lo+hi)/2;
            const steer=wide!==ship;
            const t=steer?max(-span+2.42*scale,min(span-2.42*scale,middle-(wide?b.x:b.y))):0;
            const mx=wide?b.x+t:b.x,my=wide?b.y:b.y+t;
            const d=ship?my:mx;
            if(d<lo-2||d>hi+2)continue;
            const [mid,z]=route(d);
            if(abs((ship?mx:my)-mid)>20||abs(b.z-b.dz-z)>1.3)continue;
            const side=(wide?(ship?lo:mid)-my:(ship?mid:lo)-mx)>=0?1:-1;
            const x=mx+(wide?0:side*b.dx),y=my+(wide?side*b.dy:0);
            const yaw=wide?(side===1?0:180):(side===1?-90:90);
            const front=nearby.some(o=>o!==b&&o.z+o.dz>b.z-b.dz+.38&&o.z-o.dz<b.z-b.dz+3*scale&&
                abs(o.x-x-(wide?0:.35*side))<o.dx+(wide?1.87*scale:.31)&&
                abs(o.y-y-(wide?.35*side:0))<o.dy+(wide?.31:1.87*scale));
            if(front||props.some(p=>hypot(p.x-x,p.y-y)<p.r+1.5))continue;
            const merit=abs((ship?x:y)-mid)+abs(d-middle)*.31+(1-scale)*7;
            if(merit<score){
                // Open-air fractures run farther up the existing wall. Leave
                // the top edge intact so the collision silhouette never grows.
                const fracture=closed?0:min(326,max(0,Math.floor((b.dz*2/scale-3.06)*100)));
                scar={x,y,z:b.z-b.dz,yaw,scale,fracture};score=merit;
            }
        }
        if(scar)place(sector,'Wall',scar.x,scar.y,scar.z,scar.yaw,scar.scale,scar.fracture);
    }
    assert(Object.values(present).every(n=>n>0),'Missing ruin family on map '+id);
    console.log(id,JSON.stringify(present));
}
const generated='// Tools/RuinsLayout.cjs. Map, district, kind, floor XYZ (cm), yaw (deg), scale (%), seed, upper break (cm).\n'+
    chosen.map(a=>'    {'+a.join(',')+'},\n').join('');
if(process.argv.includes('--write'))fs.writeFileSync(src('RuinsSites.inl'),generated);
else assert.equal(fs.readFileSync(src('RuinsSites.inl'),'utf8').replace(/\r/g,''),generated);
console.log('Verified',chosen.length,'locations and',checked,'floor / bypass samples.');
