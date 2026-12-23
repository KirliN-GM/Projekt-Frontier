// Top-down sections of the scout ship. Positions are local Unity metres.
// ShipMission.East and the final quarter turn are applied by the caller.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const read = id => fs.readFileSync(path.resolve(process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname,'../../Project Frontier/Assets'),
    'Campaign/Hangar', id+'.cs'),'utf8');
const ship = read('ShipInterior');
const route = read('EarlyRoute');
const rgb = n => Number(n).toString(16).padStart(2,'0').toUpperCase();
const palette = {}, lights = new Set(['96CFFF','FFB945']);
for (const [,key,r,g,b,a] of ship.matchAll(/Color32 (\w+) = new Color32\((\d+),(\d+),(\d+),(\d+)\)/g)) {
    palette[key] = rgb(r)+rgb(g)+rgb(b);
    if (+a===150) lights.add(palette[key]);
}
const {Steel,White,Dark,Iron,Brass,Wine,Ember,Gold,Mint,Blue,Ice,Dim} = palette;
const {sin,cos,hypot,atan2,ceil,abs,PI} = Math;
const radix=PI/180, sides=[-1,1];
const rise = +route.match(/const float Rise=([\d.]+)f/)[1];
const round = v=>+v.toFixed(5);

module.exports = function decks() {
    const boxes = [];
    for (const [room,x,z,top,signal,bits] of [
        [2,11,18,8,Gold,91], [3,12,20,6.5,Mint,79],
        [4,14,22,10,Blue,102], [5,21,31,13,Ice,109]
    ]) {
        function box(a,b,c,w,h,d,color,yaw=0,pitch=0,shape='cube',solid=false) {
            assert(w>0 && h>0 && d>0 && /^[0-9A-F]{6}$/.test(color));
            const kind = solid?'hull':lights.has(color)?'lamp':'trim';
            boxes.push({room,p:[a,b,c].map(round),s:[w,h,d].map(round),
                yaw:round(yaw),pitch:round(pitch),color,solid,kind,shape});
        }
        const hull = (a,b,c,w,h,d,pitch=0)=>box(a,b,c,w,h,d,Dark,0,pitch,'cube',true);
        const solid = (a,c,w,h,d)=>hull(a,h/2,c,w,h,d);
        const tile = (a,b,c,w,d,color,yaw=0)=>box(a,b-.005,c,w,.01,d,color,yaw);
        const drum = (a,b,c,r,h,color)=>box(a,b,c,2*r,h,2*r,color,0,0,'cylinder');
        function ring(a,b,c,r,w,color,n) {
            const len=2*(r+w*.5)*Math.tan(PI/n);
            for (let i=0;i<n;++i) {
                const t=i*2*PI/n;
                tile(a+sin(t)*r,b,c+cos(t)*r,len,w,color,360*i/n);
            }
        }

        // ShipInterior.Layout.Floor and EntryLink. One collider per deck or connector.
        hull(0,-.15,0,2*x,.3,2*z);
        const nx=ceil(x/2), nz=ceil(z/2), w=2*x/nx, d=2*z/nz;
        for (let i=0;i<nx;i++) for (let j=0;j<nz;j++) {
            const a=-x+w*(i+.5),c=-z+d*(j+.5);
            tile(a,0,c,w,d,abs(a)>x-4.1?Iron:(i+j)%2?Steel:White);
            tile(a,.004,c-d*.5,w,.042,Dark);
            tile(a-w*.5,.004,c,.042,d,Dark);
        }
        const mid=-z-3;
        hull(0,-.15,mid,5,.3,6);
        hull(0,4.36,mid,5,.32,6);
        for (let i=-1;i<=1;i++) tile(0,0,mid+i*2,5.32,2,Steel);
        for (const s of sides) {
            const lane=room===5?16.8:3.56;
            tile(lane*s,.009,0,.26,2*z,Dark);
            tile((lane+.21)*s,.01,0,.08,2*z,Brass);
            for (let j=-z+2;j<z;j+=3) tile(lane*s,.017,j,.085,1.35,signal);
            for (let j=0;j<3;j++) {
                for (const c of [-z+2,z-5]) tile(.42*s,.015,c+j*.45,.97,.15,signal,s*27);
                const c=mid+(j-1)*2;
                tile(s*.33,.022,c,.74,.09,signal,s*27);
                box(s*2.57,1.425,c,.14,2.85,.24,Iron);
            }
            solid(s*2.75,mid,.5,4.2,6);
            box(s*2.79,1.425,mid,.34,2.85,6,Steel);
            box(s*2.56,.48,mid,.12,.09,6,signal);
            tile(s*1.72,.016,mid,.08,6,signal);
            tile(s*1.19,.019,mid,.86,1.83,Dark);
            for (let k=0;k<7;k++) if (bits&(1<<k)) {
                const bar=k%3===0, dx=bar?0:k<3?.264:-.264;
                const dz=[.66,.33,-.33,-.66,-.33,.33,0][k];
                tile(s*1.19+dx,.026,mid+dz,bar?.59:.1,bar?.1:.58,signal);
            }

            // Cutaway at 2.85 m. Preserve the full-height collision boundary.
            const bays=ceil(z/3.2), span=2*z/bays;
            solid((x+.4)*s,0,.8,top,2*z+1);
            for (let i=0;i<bays;i++) {
                const c=-z+(i+.5)*span;
                box(s*(x+.48),1.425,c,.5,2.85,span,room===3?White:Steel);
                box(s*(x+.18),.27,c,.3,.54,span,Dark);
                box(s*(x+.12),.45,c,.22,.056,span*.68,signal);
                box(s*(x+.13),1.425,c-span*.5,.26,2.85,.36,Iron);
            }
            const open=s<0||room!==5,gap=open?2.5:0,wing=x-gap,n=ceil(wing/5),step=wing/n;
            for (const t of sides) {
                solid(t*(gap+wing*.5),s*(z+.4),wing,top,.8);
                box(t*(x+.22),1.425,s*(z+.22),.5,2.85,.5,Dark);
                for (let i=0;i<n;i++) {
                    const a=t*(gap+step*(i+.5));
                    box(a,1.425,s*(z+.43),step,2.85,.52,Steel);
                    box(a,.37,s*(z+.09),step,.74,.17,Iron);
                    box(a,.55,s*(z+.01),step*.58,.08,.03,signal);
                }
                box(2.59*t,1.425,s*(z+.04),.14,2.85,.12,s<0?Gold:signal);
            }
            if (open) hull(0,(top+4.2)*.5,s*(z+.4),5,top-4.2,.8);
            else box(0,1.44,s*(z+.12),5.18,2.88,.21,White);
        }

        function consoleUnit(a,c,side,lamp) {
            solid(a,c,3.7,1.72,2.2);
            box(a,.28,c,3.6,.56,2.16,Iron);
            box(a,.88,c,3.21,.8,1.81,Steel);
            box(a,1.19,c,3.7,.17,2.2,Dark);
            box(a,1.46,c+.46,3.47,.49,.65,Steel);
            box(a,1.47,c+.12,3.23,.41,.035,Dim);
            tile(a,1.29,c-.48,3.14,.8,Dim);
            tile(a,1.72,c+.46,2.9,.06,lamp);
            for (let j=0;j<13;j++) {
                const q=.075+.185*(.5+.5*sin(j*1.7+side));
                box(a+(j-6)*.225,1.312+q*.5,c+.094,.13,q,.024,lamp);
                tile(a+(j-6)*.225,1.30,c-.47,.12,q*1.9,j%3===0?Ice:lamp);
            }
        }

        if (room===2) {
            for (const s of sides) for (let j=-1;j<=1;j++) {
                const a=6.55*s,c=j*10.1+s*.92,tiers=j===s?2:1,h=tiers*1.94+.32;
                solid(a,c,3.54,h,5.24);
                box(a,.16,c,3.54,.32,5.24,Iron);
                for (let k=0;k<tiers;k++) {
                    const y=1.29+1.94*k;
                    box(a,y,c,3.23,1.89,4.87,(j+k+s+3)%3===0?White:k===1?Steel:Brass);
                    for (const t of sides) {
                        box(a,y+t*.89,c,3.4,.13,5,Iron);
                        box(a,y,c+t*2.452,2.52,1.62,.1,Steel);
                        box(a,y+.58,c+t*2.51,.82,.066,.05,Gold);
                        for (let l=-1;l<=1;l++) box(a+t*1.635,y,c+l*2.22,.13,1.93,.18,Dark);
                    }
                }
                tile(a,h+.01,c,1.55,.13,Gold);
                for (const t of sides) tile(a+t*.88,h+.01,c,.085,4.83,Dark);
            }
        }
        if (room===3) {
            for (const s of sides) for (let j=-1;j<=1;j++) {
                const a=s*7.35,c=j*11+s*1.45;
                if (j===-s) { consoleUnit(a,c,s,Ice); continue; }
                const infected=j===0,tint=infected?Ember:Mint;
                solid(a,c,3.1,4.12,3.1);
                box(a,.23,c,3.1,.46,3.1,Steel);
                drum(a,2,c,1.16,3,infected?Wine:Steel);
                for (let t=0;t<12;t++) {
                    const q=t*PI/6;
                    box(a+sin(q)*1.19,2,c+cos(q)*1.19,.095,2.74,.095,t%3===0?White:tint);
                }
                for (let k=0;k<2;k++) {
                    drum(a,.62+k*2.96,c,1.46,.47,White);
                    drum(a,.69+k*2.76,c,1.48,.075,tint);
                }
                drum(a,3.95,c,1.02,.33,Dark);
                ring(a,4.13,c,.76,.095,tint,24);
                if (infected) for (let t=0;t<4;t++) {
                    let last;
                    for (let i=0;i<11;i++) {
                        const q=t*1.56+i*.29+.27*sin(i+t);
                        const next=[a+1.31*sin(q),.78+i*.281,c+1.31*cos(q)];
                        if (i) {
                            const [dx,dy,dz]=next.map((p,k)=>p-last[k]);
                            const centre=next.map((p,k)=>(p+last[k])/2);
                            box(...centre,.22,.23,hypot(dx,dy,dz),i===t+4?Ember:Wine,
                                atan2(dx,dz)/radix,atan2(dy,hypot(dx,dz))/radix);
                        }
                        last=next;
                    }
                }
            }
        }
        if (room===4) {
            // Visible treads sit on the two smooth ramps from EarlyRoute.Fit.
            hull(0,rise-.07,0,28,.14,12);
            for (let j=-7;j<7;j++) {
                const a=2*j+1;
                box(a,rise*.5,0,1.998,rise,12,(j&1)===0?Steel:Iron);
                for (let k=-2;k<=2;k++) tile(a,rise+.012,k*2.35,1.96,2.29,(j+k)%2===0?Steel:White);
            }
            for (const s of sides) {
                hull(0,rise*.5-.07,s*8.5,28,.13,hypot(5,rise),-s*atan2(rise,5)/radix);
                for (let j=0;j<12;j++) {
                    const h=rise*(j+.5)/12,c=s*(11-(j+.5)*5/12);
                    box(0,h*.5,c,28,h,5/12,Steel);
                    tile(0,h+.006,c+s*.17,28,.067,(j===0||j===11)?Gold:Dark);
                    for (let i=-1;i<=1;i++) tile(11.9*i,h+.01,c+s*.17,1.47,.064,Blue);
                }
                for (let j=-1;j<=1;j++) {
                    tile(s*12.18,rise+.028,j*3.6,.16,2.9,Blue);
                    for (const k of sides) tile(s*(12.18+k*.31),rise+.03,j*3.6+.81,.81,.13,Gold,26*s*k);
                }
                const a=s*8.15;
                solid(a,0,5.68,top,5.68);
                box(a,.3,0,5.68,.6,5.68,Steel);
                drum(a,1.78,0,2.46,2.55,Dark);
                for (let j=0;j<4;j++) {
                    const y=.87+j*.745;
                    drum(a,y,0,2.58,.33,Steel);
                    drum(a,y+.25,0,2.53,.13,j===0?Ice:Blue);
                }
                for (let j=0;j<8;j++) {
                    const q=(j+.5)*PI*.25;
                    box(a+2.67*sin(q),1.98,2.67*cos(q),.37,2.82,.37,Brass);
                }
                ring(a,.023,0,4.12,.09,Blue,48);
                ring(a,.024,0,4.29,.07,Brass,48);
                for (const k of sides) {
                    consoleUnit(a,k*13.4,s,Gold);
                    tile(a,.013,k*6.37,1.1,6.25,Dark);
                    tile(a,.019,k*6.37,.09,6.25,Blue);
                }
            }
        }
        if (room===5) {
            ring(0,.026,0,9.3,.095,Gold,80);
            ring(0,.022,0,9.62,.31,Brass,80);
            ring(0,.025,0,10.03,.06,Ice,80);
            ring(0,.023,0,3.82,.18,Iron,48);
            ring(0,.026,0,3.48,.066,Gold,48);
            for (let i=0;i<48;i++) {
                const angle=i*7.5;
                tile(sin(angle*radix)*8.85,.025,cos(angle*radix)*8.85,.075,
                    i%4===0?.58:.28,i%4===0?Ice:Gold,angle);
            }
            for (const s of sides) {
                for (const j of sides) consoleUnit(s*12.7,j*10.7,s,j<0?Gold:Ice);
                for (let j=0;j<3;j++) consoleUnit(s*(6.8+j*4.82),z-5.7,s,j===0?Gold:Ice);
            }
        }

        // Map 1 static machinery. Lay the moving assemblies at their neutral pose.
        // A banked cross beam is a pitched beam with its two horizontal axes exchanged.
        function cross(a,b,c,width,height,depth,tint,roll=0) {
            if (roll) box(a,b,c,depth,height,width,tint,90,roll);
            else box(a,b,c,width,height,depth,tint);
        }
        function island(kind,depth,across,span) {
            const y0=room===4?rise:0;
            const Void='131A22',iron='3B4951',grey='6D838C',bone='CDD0C6',hazard='F38F2D',
                  lamp='FFB945',strip='96CFFF',plate='6B899C';
            solid(across,depth,12*span,3+y0,3);
            function part(a,b,c,width,height,length,color,angle=0) {
                cross(across+span*a,y0+b,depth+c,width*span,height,length,color,angle);
            }
            part(0,.15,0,11.98,.30,2.97,Void);
            part(0,.37,0,11.77,.18,2.82,grey);
            part(0,1.43,0,11.72,2.22,2,iron);
            for (const s of sides) {
                const a=s*5.45;
                part(a,1.58,0,1.04,2.95,2.88,plate);
                part(a,2.96,0,1.10,.16,2.94,bone);
                part(a,.65,0,1.09,.64,2.93,Void);
                for (let j=-1;j<=1;j++) part(a+j*.27,.64,0,.13,.56,2.96,hazard,-18);
                part(a,2.56,0,.77,.12,2.91,strip);
                for (let j=0;j<6;j++) part(a,1.24+.16*j,0,.68,.08,2.93,iron);
                part(0,.44,s*1.429,9.85,.046,.06,strip);
                part(0,2.87,s*.79,10,.21,.31,plate);
                for (let j=-4;j<=4;j++) part(j*1.05,2.9,s*.8,.14,.29,.42,iron);
                part(s*5.97,1.86,0,.055,.53,2.29,Void);
                for (let j=-2;j<=2;j++) part(s*6,1.9,j*.37,.03,.21,.19,j%2===0?strip:grey);
            }
            if (kind===1) {
                for (let j=-1;j<=1;j++) {
                    const a=j*3.23;
                    part(a,1.63,0,3.15,2.56,2.18,Void);
                    for (let i=0;i<24;i++) {
                        const t=i*PI/12;
                        part(a+1.18*cos(t),1.64+1.18*sin(t),0,.18,.342,2.57,plate,15*i);
                        part(a+1.066*cos(t),1.64+1.066*sin(t),0,.047,.295,2.62,strip,15*i);
                        if (!(i%3)) part(a+1.195*cos(t),1.64+1.195*sin(t),0,.09,.085,2.64,bone);
                    }
                }
                for (const s of sides) for (let j=-3;j<=3;j++)
                    part(s*3.23+.269*j,1.64,0,.073,1.97-j*j*.082,2.4,grey,18*s);
                for (let j=0;j<8;j++) {
                    const t=j*PI/4;
                    part(.608*cos(t),1.64+.608*sin(t),0,.84,.26,2.34,j%2?plate:grey,j*45+22);
                    part(.918*cos(t),1.64+.918*sin(t),0,.084,.221,2.38,bone,j*45+22);
                }
                box(across,y0+1.64,depth,.63*span,2.6,.63,strip,0,90,'cylinder');
            } else if (kind===2) {
                for (let i=-3;i<=3;i++) {
                    const a=i*1.36;
                    part(a,1.32,0,1.3,1.67,2.56,plate);
                    part(a,1.35,0,1.07,1.31,2.64,Void);
                    for (let j=-1;j<=1;j++) part(a+j*.31,1.36,0,.21,1.21,2.68,iron);
                    part(a,1.86,0,.67,.14,2.71,i%3===0?lamp:bone);
                }
                for (const s of sides) {
                    part(4.65*s,3.7,0,.4,2.84,1.12,hazard);
                    part(4.58*s,4.27,0,.18,1.59,1.16,iron);
                    part(4.07*s,4.39,0,.23,1.5,1.07,grey,-49*s);
                    part(4.66*s,5.25,0,.26,.24,.44,lamp);
                    part(s*.56,4.47,0,.079,1,.75,grey);
                    part(s*.91,3.5,0,.15,.8,1.28,hazard);
                    part(s*.79,3.1,0,.4,.12,1.3,hazard);
                }
                part(0,4.99,0,9.9,.42,1.15,hazard);
                part(0,4.88,0,9.88,.11,1.16,Void);
                for (let j=-11;j<=11;j++) part(j*.373,5.04,0,.15,.23,1.17,iron,-29);
                part(0,4.97,0,1.78,.59,1.32,iron);
                part(0,5.01,0,1.62,.14,1.38,strip);
                part(0,3.94,0,2,.19,1.31,Void);
                part(0,3.47,0,1.61,.78,1.21,bone);
                part(0,3.45,0,.56,.76,1.25,iron);
                part(0,3.64,0,.33,.06,1.27,strip);
            } else if (kind===3) {
                for (let i=-2;i<=2;i++) {
                    const a=i*1.94,h=2.84+(2-abs(i))*.51;
                    part(a,h*.5,0,1.64,h,2.08,plate);
                    part(a,h*.50,0,1.31,h-.38,2.28,iron);
                    part(a,h*.51,0,.8,h-.62,2.48,Void);
                    for (const s of sides) part(a+s*.50,h*.51,0,.075,h-.9,2.49,strip);
                    for (let j=0;j<6;j++) part(a,.8+j*.32,0,1.62,.095,2.64,grey);
                    part(a,h,0,1.74,.25,2.38,bone);
                    part(a,h+.18,0,.91,.19,1.1,Void);
                    part(a,1.55,0,.61,.14,2.51,strip);
                }
            } else if (kind===4) {
                for (let i=-2;i<=2;i++) {
                    const a=i*1.89;
                    part(a,1.61,0,1.81,2.32,2.11,plate);
                    part(a,1.6,0,1.49,1.75,2.22,Void);
                    for (let j=-2;j<=2;j++) part(a+j*.26,1.28,0,.15,.46+.32*sin(i+j),2.27,strip);
                    part(a,2.21,0,1.12,.09,2.26,strip);
                }
                part(0,3.48,0,.55,1.64,.66,grey);
                part(0,3.69,0,.61,.13,.72,lamp);
                for (let i=-4;i<=4;i++) {
                    const dx=i*.42;
                    part(dx,4.46,-.18*dx*dx,.39,.94,.105,bone);
                    part(dx,4.47,-.18*dx*dx-.065,.33,.45,.037,iron);
                }
                part(0,4.46,-.5,.14,.14,1.16,iron);
                part(0,4.46,-1.05,.24,.24,.24,lamp);
            }
        }
        const groups=route.split('switch(room)')[1].split(/case (\d+):/);
        const block=groups[groups.indexOf(String(room))+1] || '';
        const machines=[...block.matchAll(/Island\((\d+),([-\d.]+)f?,([-\d.]+)f?,([\d.]+)f?\)/g)];
        assert.equal(machines.length,[0,0,2,2,1,0][room]);
        for (const args of machines) island(...args.slice(1).map(Number));

        // ShipGate.Frame with retracted doors. The gate is 0.65 m inside the previous room.
        const gate=-z-6.65,metal='586C84',dark='1C2633',brass='C77B2C',ceramic='B9C1C3';
        box(0,.006,gate,3.98,.026,2.1,dark);
        box(0,.022,gate,3.34,.012,2.025,metal);
        box(0,.031,gate,2.9,.009,1.96,dark);
        for (let i=0;i<48;i++) {
            const t=i*PI/24;
            box(.923*sin(t),.04,gate+.923*cos(t),.116,.012,.072,i%4===0?brass:Mint,7.5*i);
            if (i%2===0) box(.742*sin(t),.04,gate+.742*cos(t),.024,.01,i%6===0?.212:.104,metal,7.5*i);
        }
        for (const s of sides) {
            solid(2*s,gate,1,4,.75);
            box(s*1.79,1.59,gate,.47,3.18,.595,dark);
            box(s*1.55,1.59,gate,.055,3.18,.46,Mint);
            cross(s*1.36,3.61,gate,.988,.314,.738,ceramic,-s*45);
            cross(s*1.36,3.61,gate-.397,.64,.062,.022,Mint,-s*45);
            box(0,.024,gate+s*1.102,3.42,.048,.119,metal);
            box(0,.051,gate+s*1.096,2.28,.012,.04,Mint);
            box(s*1.23,.042,gate,.065,.02,1.71,brass);
            box(s*1.79,.196,gate,.61,.39,1.54,metal);
            box(s*1.79,.46,gate,.565,.14,1.1,brass);
            for (let j=0;j<3;j++) {
                const b=.965+.856*j;
                box(s*1.81,b,gate,.353,.791,.73,j===1?metal:ceramic);
                box(s*1.81,b,gate-.374,.242,.54,.045,dark);
                for (let i=-2;i<=2;i++)
                    box(s*1.81,b+i*.103,gate-.399,.206,.046,.024,j===1?Mint:metal);
                box(s*1.81,b+.337,gate-.372,.236,.039,.023,brass);
            }
        }
        box(0,4.04,gate,1.86,.47,.595,dark);
        box(0,4.04,gate-.32,1.86,.075,.05,Mint);
    }
    return boxes;
};

// node Tools/MapOneDecks.cjs tests the planar routes independently of Unreal.
// Test a 51 cm clearance (the pilot capsule has a 48 cm radius) on a 25 cm grid.
if (require.main===module) {
    const all=module.exports();
    for (const [room,w,d] of [[2,11,18],[3,12,20],[4,14,22],[5,21,31]]) {
        const models=all.filter(b=>b.room===room);
        for (const b of models) assert([...b.p,...b.s,b.yaw,b.pitch].every(Number.isFinite));
        const walls=models.filter(b=>b.solid && b.p[1]+b.s[1]/2>0 && b.p[1]-b.s[1]/2<4 && b.s[1]>.15);
        const first=-4*(d+6.5), last=room===5?0:4*(d-1);
        const free=(x,z)=>abs(x)<=w*4 && z>=first && z<=4*d &&
            !walls.some(b=>abs(x/4-b.p[0])<b.s[0]/2+.51 && abs(z/4-b.p[2])<b.s[2]/2+.51);
        assert(free(0,first));
        const q=[[0,first]],seen=new Set([q[0].join(',')]);
        for (let i=0;i<q.length;i++) {
            const [x,z]=q[i];
            for (const p of [[x+1,z],[x-1,z],[x,z+1],[x,z-1]]) {
                const key=p.join(',');
                if (!seen.has(key) && free(...p)) {
                    seen.add(key);
                    q.push(p);
                }
            }
        }
        assert(seen.has('0,'+last),'Door to next deck or command post is blocked in '+room);
        if (room===4) {
            const ramps=models.filter(o=>o.solid && o.pitch);
            assert.equal(ramps.length,2);
            for (const b of ramps) {
                assert(b.p[2]*b.pitch<0);
                assert(abs(sin(abs(b.pitch)*radix)*b.s[2]-rise)<.001);
                assert(abs(cos(b.pitch*radix)*b.s[2]-5)<.001);
            }
        }
        console.log('Deck',room,'reachable,',models.length,'instances,',models.filter(o=>o.solid).length,'colliders.');
    }
}
