// From the repository root, run node FrontierUE/Tools/Arsenal.cjs [--check].
// Metres, Unity axes, local to the landing apron. Positive pitch raises +Z.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const read = name => fs.readFileSync(path.resolve(process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname,'../../Project Frontier/Assets'),
    'Campaign/Hangar', name + '.cs'), 'utf8');
const dest = path.resolve(__dirname, '../Content/FrontierData/Arsenal.json');
const red = read('RedArsenal'), guard = read('GantryGuard');
const labels = JSON.parse('[' + read('ColonyPath').match(/new\[\]\{("Zbrojownia"[^\r\n}]+)\}/)[1] + ']');
const bridges = guard.match(/16 => sector is ([\d or]+)/)[1].split(' or ').map(Number);
const bends = [...read('ColonyTraversal').matchAll(/new float\[\]\{([-0-9,]+)\}/g)][7][1].split(',').map(Number);
const {sin,cos,hypot,PI,atan2,ceil,abs,min,max,floor} = Math;
const deg = 180/PI, sides = [-1,1], round = v => +v.toFixed(5);
const boxes = [], bays = [], sectors = [];
const enamel='9D1B18', dark='151B22', frame='282B32', steel='516371', edge='404851',
      amber='E5A127', blue='36C6FF', mint='75FFD0', white='DAD7C4', navy='203D59';
function box(kind,x,y,z,w,h,d,color,solid=false,yaw=0,pitch=0,shape) {
    boxes.push({kind,p:[x,y,z].map(round),s:[w,h,d].map(round),color,solid,yaw:round(yaw),pitch:round(pitch),shape});
}
const trim = (...args) => box('trim',...args);
const lamp = (...args) => box('lamp',...args);
const hull = (x,y,z,w,h,d,yaw=0) => box('hull',x,y,z,w,h,d,dark,true,yaw);
const stripe = (x,z,w,d,c=amber) => box('paint',x,.025,z,w,.012,d,c);
function smooth(t) {
    t=min(1,max(0,t));
    return t*t*(3-2*t);
}
function width(z) {
    // ColonyPath.LegacyWidth is limited by the Nexus profile even on the straight map.
    const i=floor(z/25), t=z%50;
    const bend=z<24 || z>548 ? 0 : bends[i]+(bends[i+1]-bends[i])*smooth((z-i*25)/(i===21?23:25));
    const span=14+2.6*sin(z*PI/50)**2;
    const base=min(span+(21-span)*smooth((z-536)/12),23.8-abs(bend));
    return z<0 || z>=550 ? base : base+(6+(10+floor(z/50))%3)*smooth((min(t,50-t)-3)/11);
}
function yard(n,start,end) {
    box('floor',0,-.5,(start+end)/2,78,1,end-start,'4E535B',true);
    for(const s of sides) {
        for(let t=start;t<end;t+=2) {
            const a=width(t), b=width(t+2), yaw=atan2(s*(b-a),2)*deg;
            const x=s*((a+b)/2+.31), len=hypot(b-a,2);
            hull(x+s*.23,3,t+1,1.2,6,len+.32,yaw);
            box('wall',x,1.6,t+1,.55,3.2,len+.18,frame,false,yaw);
            trim(x,1.68,t+1,.58,2.52,len-.03,edge,false,yaw);
            trim(x,3.23,t+1,.63,.12,len+.18,dark,false,yaw);
            if(t%8===0) {
                trim(x,1.84,t+1,.86,3.68,.57,frame);
                lamp(x-s*.41,3.28,t+1,.33,.175,.42,blue);
            }
        }
        if(n===12 || n===1) {
            for(let j=0;j<(n===12?10:4);j++){
                const t=start+4.4+j*5.7;
                if(n===1 && t>0 && s<0) continue;
                stripe(8.8*s,t,6.6,.086,white);
                stripe(5.5*s,t+.31,.09,.69);
            }
            if(n===12) for(let j=0;j<20;j++) stripe(s*3,start+1+3.4*j,.15,1.87);
        }
    }
    if(n===1 || n===12) {
        const z=n===1?start:end;
        hull(0,3,z+(n===1?-.48:.48),56,6,1);
        box('wall',0,1.55,z,n===1?30:43,3.1,.45,frame);
        for(let i=-3;i<=3;i++) lamp(i*4.25,3.08,z,1.3,.11,.48,blue);
    }
}
function slab(a,b,c,d,tile=false) {
    box('slab',(a+b)/2,.0075,(c+d)/2,b-a,.015,d-c,tile?'AFACA6':'C9C3B8');
}
function panel(x,z,len,along,lit=false) {
    function part(a,y,w,h,d,color,kind='trim',solid=false) {
        box(kind,x+(along?0:a),y,z+(along?a:0),along?d:w,h,along?w:d,color,solid);
    }
    part(0,1.53,len,3.06,.38,enamel,'wall',true);
    part(0,.15,len,.3,.405,frame);
    part(0,2.91,len,.29,.42,frame);
    const count=ceil(len/3.6), step=(len-.15)/count;
    for(let i=0;i<=count;i++) {
        const a=step*(i-count/2);
        part(a,1.56,.154,3.12,.465,frame);
        part(a,3.119,.195,.049,.476,edge);
        if(lit && i<count) {
            part(a+step/2,2.49,.95,.265,.43,frame);
            part(a+step/2,2.5,.69,.114,.488,blue,'lamp');
            part(a+step/2,3.092,.64,.038,.143,blue,'lamp');
        }
    }
}
function freight(x,z,w) {
    box('cover',x,1.16,z,w,2.32,2,'C0AE80',true);
    for(let t=-w/2+.23;t<w/2-.12;t+=.25) trim(x+t,1.175,z,.069,2.34,2.025,'AA9A70');
    for(const s of sides) {
        trim(x,2.28,z+.97*s,w,.17,.13,'6A5E45');
        trim(x+(w/2-.06)*s,1.16,z,.15,2.42,2.04,'6A5E45');
        for(const k of sides) trim(x+s*w/2,1.16,z+k*.46,.2,1.88,.056,edge);
    }
}
function cable(x,z,x1,z1,bend) {
    for(let j=0;j<3;j++){
        let a=x,b=z+j*.125;
        for(let i=1;i<=16;i++) {
            const t=i/16,c=x+(x1-x)*t,d=z+(z1-z)*t+sin(2*PI*t)*(bend+.11*j)+j*.125;
            box('cable',(a+c)/2,.054,(b+d)/2,.075,.068,hypot(c-a,d-b)+.016,frame,false,atan2(c-a,d-b)*deg);
            a=c;b=d;
        }
    }
}
function beacon(x,y,z) {
    trim(x,y+.036,z,.43,.093,.43,dark);
    lamp(x,y+.183,z,.31,.216,.31,blue);
    trim(x,y+.302,z,.34,.053,.34,steel);
}

// Simplified ArsenalProps. The shared collider covers the entire 3 x 2.2 m station.
function furnish(x,z,k,side) {
    const h=[1.4,1.1,2,2.2,1.5,2.45,1.65,1.3][k];
    const seed=Math.round(17*z+9*x), flip=(seed&1)?-1:1;
    hull(x,.022+h/2,z,3,h,2.2);
    function prop(a,y,b,w,height,d,color,kind='fixture',shape) {
        box(kind,x+a*side,.022+y,z+b*flip,w,height,d,color,false,0,0,shape);
    }
    const drum = (a,y,b,w,h,c) => prop(a,y,b,w,h,w,c,'drum','cylinder');
    if(k<=1) {
        const top=k ? .879:.79;
        for(const s of sides) {
            prop(0,.06,s*.87,1.44,.12,.12,dark);
            prop(.09,top/2,s*.87,.21,top,.134,steel);
        }
        prop(0,top-.051,0,1.62,.102,2.1,'A0B1B5','table');
        prop(1.11,.36,0,.58,.72,1.55,navy);
        prop(-.31,.35,.72,.92,.65,.52,k?enamel:steel);
        if(!k) {
            for(const s of sides) {
                prop(.5,.96,s*.38,.1,.34,.1,frame);
                prop(.38,1.182,s*.38,.088,.412,.715,dark);
                prop(.33,1.182,s*.38,.018,.35,.63,'1C4E65');
                prop(.31,1.29,s*.38,.025,.025,.49,blue,'lamp');
            }
            prop(-.26,.812,-.11,.247,.044,.611,dark);
            prop(-1.11,.23,0,.11,.46,.11,steel);
            prop(-1.11,.47,0,.52,.13,.53,navy);
            prop(-1.39,.71,0,.086,.6,.49,frame);
        } else {
            prop(-1.11,.28,-.38,.63,.47,1.18,enamel);
            prop(-1.11,.53,-.38,.66,.07,1.21,frame);
            prop(-.16,.89,-.12,1.08,.02,1.69,frame);
            prop(-.29,.95,-.2,.18,.11,.52,steel);
            prop(-.29,.95,.3,.066,.08,.56,dark);
            prop(.58,.98,-.52,.342,.202,.836,navy);
            for(let i=0;i<5;i++) prop(-.42+.077*i,.92,.86,.042,.052,.147,amber);
        }
    } else if(k===2 || k===4) {
        for(const s of sides) prop(s*1.168,.072,0,.208,.144,2.074,'694A2E');
        for(let j=-3;j<=3;j++) prop(0,.176,j*.306,2.862,.064,.25,'AB8156');
        if(k===2) {
            for(const [a,y,b,w,r,d,c] of [[-.736,.665,0,1.24,.876,1.956,'694A2E'],
                [.683,.762,-.514,1.39,1.066,.893,navy],[.683,.621,.506,1.39,.778,.916,'694A2E'],
                [-.711,1.543,.296,1.119,.748,1.197,steel],[.617,1.645,-.514,1.138,.583,.873,'694A2E']]) {
                prop(a,y,b,w,r,d,c,'cover');
                for(const s of sides) prop(a+s*(w/2-.098),y,b,.122,r+.032,d+.052,c==='694A2E'?'AB8156':frame);
            }
        } else for(const j of [-1,0,1]) for(const s of sides) {
            const a=j*.913,b=s*.485;
            drum(a,.842,b,.85,1.256,j===1 && s===1 && flip<0?'B55D1D':'275D92');
            for(const y of [.26,.851,1.45]) drum(a,y,b,.88,.076,y===.851?steel:frame);
            prop(a-.155,1.49,b+.167,.083,.028,.083,dark);
        }
    } else if(k===3) {
        prop(.102,.153,0,2.651,.306,1.959,dark);
        prop(.574,1.201,0,1.579,1.876,1.874,navy);
        prop(.574,2.14,0,1.684,.12,1.96,frame);
        prop(-.401,.781,0,.604,1.087,1.732,steel);
        prop(-.316,1.783,.327,.15,.461,.673,dark);
        prop(-.4,1.897,.327,.022,.047,.516,blue,'lamp');
        for(const s of sides) {
            prop(.531,1.222,s*.946,1.546,.183,.078,amber);
            drum(.561,2.18,s*.46,.86,.064,dark);
            for(let i=-1;i<=1;i++) prop(.561+i*.18,2.22,s*.46,.072,.02,.58,steel);
        }
    } else if(k===5) {
        prop(.54,1.225,0,1.496,2.45,2.068,frame);
        for(const s of sides) {
            prop(-.23,1.23,s*.52,.12,2.19,.99,steel);
            prop(-.3,1.17,s*.76,.07,.42,.08,dark);
            for(let j=0;j<5;j++) prop(-.299,1.84+j*.075,s*.52,.02,.039,.76,dark);
        }
        prop(-.85,.33,.45,1.04,.66,1.1,navy);
        prop(-.85,.71,.45,1.07,.11,1.13,steel);
    } else if(k===6) {
        for(const s of sides) {
            prop(.16,.78,.553*s,2.25,1.186,.948,navy);
            prop(.16,1.36,.553*s,2.328,.105,1.007,dark);
            for(let j=-2;j<=2;j++) prop(.16,1.5,.553*s+j*.18,2.06,.18,.12,steel);
        }
    } else {
        prop(.94,.697,0,.49,1.204,2.088,steel);
        prop(.314,.513,0,.964,.897,1.991,navy);
        prop(.244,.917,0,1.154,.163,2.084,white);
        for(const s of sides) {
            prop(.13,1.02,s*.506,.72,.06,.77,'1C4E65');
            prop(.59,1.125,s*.506,.09,.26,.08,steel);
            prop(.39,1.226,s*.506,.47,.084,.087,steel);
        }
        drum(-1.06,.25,-.68,.61,.5,navy);
    }
}

function intake() {
    // All coordinates of the hand-built entrance are parsed from the Unity layout.
    const source=red.split('void Intake16()')[1].split('void Wing16(')[0];
    const ops={Slab:slab, Panel16:panel, Freight16:freight, Furnish:furnish, Cable16:cable};
    const args = text => text.split(',').map(a=>a.trim().replace(/f$/,'')).map(a=>
        a==='true'?true:a==='false'?false:Number(a));
    const calls=[...source.matchAll(/\b(Slab|Panel16|Freight16|Furnish|Cable16)\(([^;()]*)\);/g)];
    const counts={Slab:5,Panel16:27,Furnish:18,Cable16:3,Freight16:2};
    for(const [name,count] of Object.entries(counts)) {
        assert.equal(calls.filter(m=>m[1]===name).length,count,'Review Intake16 layout for '+name);
    }
    for(const [,name,params] of calls) ops[name](...args(params));
    for(const [,params] of source.matchAll(/PowerLamp\(P\(([^()]*)\)\);/g)) beacon(...args(params));
    for(const [,params] of source.matchAll(/\bHatch\(([-.0-9][^()]*)\);/g)) {
        hatch(...args(params));
    }
    function hatch(x,z) {
        trim(x,.043,z,.73,.05,.75,frame);
        trim(x,.073,z,.59,.034,.63,edge);
        for(let i=-2;i<=2;i++) trim(x,.093,z+i*.108,.49,.011,.039,frame);
    }
    for(const [,params] of source.matchAll(/\bDebris\(([-.0-9][^()]*)\);/g)) {
        const [x,z,seed,paper]=args(params);
        for(let i=1;i<=29;i++) {
            const a=i*2.39+seed, r=.095*i, w=.035+.016*(i%5), page=paper && i%4===0;
            box('debris',x+sin(a)*r,.042,z+cos(a)*r*.78,page ? .31:w,.022,page ? .41:1.75*w,
                page?'C4B492':i%6===0?amber:dark,false,(71*i+seed)%180);
        }
    }
    for(let i=0;i<3;i++) for(const s of sides) trim(5.9+i*.41,.033,6.54+s*.14,.107,.021,.43,amber,false,-s*42);
    stripe(5.2,6.51,.116,1.23); stripe(5.57,7.07,.84,.12);
    for(let j=0;j<4;j++) stripe(-9.8+j*1.1,10.05,.68,.117);
    lamp(6.38,2.62,33.85,.47,.15,.47,mint);
    for(const [name,x,z] of [['substations',0,6],['court',-8,20],['gunsmith',4.4,17],['stores',.5,34]])
        bays.push({sector:1,name,p:[x,0,z]});
}
function wing(n,bay,z) {
    const s=bay%2===0?-1:1, sign=bay<2?-1:1, t=z+25+sign*11.35;
    const code=n*5+bay*3, k=code%8, x=11.2*s, yard=k===2 || k===6;
    bays.push({sector:n,name:'bay '+n+'.'+bay,p:[x,0,round(t)]});
    if(yard) {
        freight(x,t+sign*3.14,6.66);
        furnish(12.6*s,t-sign*2.15,k,s);
        stripe(x,t,8.84,.11);
    } else {
        slab(x-4.68,x+4.68,t-6.1,t+6.1,k===7 || k===3);
        panel(15.88*s,t,12.2,true,true);
        panel(x,t+sign*6.1,9.36,false);
        for(const a of sides) panel(6.52*s,t+a*3.91,4.38,true);
        if(code%3!==0) panel(12.98*s,t-sign*6.1,5.8,false);
        furnish(s*13.85,t+sign*3.41,k,s);
        furnish(s*13.85,t-sign*2.28,k===1?1:(k+3)%8,s);
        if(k===3) cable(x,t-3,14*s,t+3,.92);
    }
    beacon(13.07*s,yard?2.36:3.13,t+sign*(yard?3.14:6.1));
}

// HeliosStation.Gantry + RedArsenal.Galleries16. Transform the collider's
// local down vector too, so both upper corners meet the deck exactly.
function gantry(z) {
    for(const [a,b,y0,y1] of [[7,16,0,4.5],[16,34,4.5,4.5],[34,43,4.5,0]]) {
        const length=hypot(b-a,y1-y0), angle=atan2(y1-y0,b-a);
        function part(x,y,t,w,h,d,c,kind='trim',solid=false) {
            box(kind,x,(y0+y1)/2+y*cos(angle)+t*sin(angle),z+(a+b)/2+t*cos(angle)-y*sin(angle),
                w,h,d,c,solid,0,angle*deg);
        }
        part(0,-.125,0,5.4,.25,length,frame,angle?'ramp':'deck',true);
        const steps=ceil(length/.25);
        for(let i=0;i<steps;i++) part(0,-.014,length*((i+.5)/steps-.5),4.76,.044,.137,i%8?steel:edge);
        for(const s of sides) {
            part(s*2.52,-.069,0,.37,.32,length,edge);
            part(s*2.37,.059,0,.069,.087,length,blue,'lamp');
            const count=ceil(length/2.5);
            for(let j=0;j<count;j++) {
                const t=length*((j+.5)/count-.5);
                part(s*2.56,.465,t,.113,.9,.14,edge);
                part(s*2.56,.894,t,.16,.14,.22,amber);
                part(s*1.3,-.239,t,1.26,.047,.099,blue,'lamp');
            }
            if(angle) {
                part(s*2.56,.85,0,.109,.105,length,amber);
                part(s*2.56,.48,0,.057,.058,length,steel);
            } else for(const t of sides) part(s*2.56,.85,5.67*t,.109,.105,6.64,amber);
        }
    }
    for(const s of sides) {
        const x=s*6.85, w=8.3, t=z+25;
        box('deck',x,4.375,t,w,.25,4.4,frame,true);
        for(let j=0;j<32;j++) trim(x+(j-15.5)*w/32,4.497,t,.186,.043,4.32,edge);
        for(const k of sides) {
            trim(x,4.355,t+k*2.2,w,.35,.131,enamel);
            lamp(x,4.552,t+k*2.2,w,.048,.072,blue);
            for(let j=-2;j<=2;j++) trim(x+j*1.97,4.985,t+k*2.2,.095,.96,.12,frame);
            trim(x,5.475,t+k*2.2,w,.088,.1,amber);
            const sx=s*2.45, sz=t+k*7.7;
            box('support',sx,2.1,sz,.55,4.2,.74,frame,true);
            trim(sx,.27,sz,.66,.54,.76,edge);
            trim(sx,4.08,sz,.76,.28,.86,edge);
            trim(sx,1.7,sz,.57,1.93,.084,amber);
        }
        lamp(x+s*(w/2-.11),4.524,t,.138,.054,4.4,mint);
    }
}

function switchback(z) {
    box('cover',0,1.56,z+25,12,3.12,3,enamel,true);
    for(let i=-5;i<=5;i++) {
        trim(i*1.07,1.49,z+25,.68,2.61,3.08,frame);
        lamp(i*1.07,2.32,z+25,.54,.21,3.15,blue);
        trim(i*1.07,3.16,z+25,.94,.22,3.14,edge);
    }
    function baffle(t,side,inset,d,h,outer=width(t)+2.25) {
        const len=outer-inset,x=side*(outer+inset)/2;
        box('wall',x,h/2,t,len,h,d,dark,true);
        trim(x,h-.11,t,len,.22,d+.02,enamel);
        const n=ceil(len/2.5), w=len/n;
        for(let i=0;i<n;i++) {
            const mid=side*(inset+(i+.5)*w);
            trim(mid,h-.98,t,w-.14,1.42,d+.005,steel);
            trim(mid,h-.98,t,w-.32,1.13,d+.04,enamel);
            trim(mid,h-.98,t,w-.53,.78,d+.078,dark);
        }
        lamp(side*(inset+.14),h-.97,t,.13,1.68,d+.12,blue);
    }
    baffle(z+25,-1,5.96,3,2.7,8.8);
    baffle(z+25,-1,12,3,2.7);
    baffle(z+11.8,1,-4.6,1.3,2.1);
    // Closed service shortcut. The full route through the hairpins stays open.
    box('service',-10.4,1.61,z+25,3.2,3.22,.78,steel,true);
    for(const k of sides) lamp(-10.4+k*1.4,1.65,z+25,.09,2.9,.81,amber);
    for(const [x,a,b,d] of [[-4.25,11.8,20.2,.7],[-.3,16.2,24.3,.78]]) {
        box('wall',x,.91,z+(a+b)/2,d,1.82,b-a,frame,true);
        trim(x,1.66,z+(a+b)/2,d+.02,.32,b-a,enamel);
        lamp(x,1.827,z+(a+b)/2,.18,.035,b-a,blue);
    }
    const route=[[-6.48,13.4],[-6.48,21.8],[-2.28,21.8],[-2.28,14.18],[2.64,14.18],[11.5,16.3],[11.5,26.8]];
    for(let i=1;i<route.length;i++) {
        const [x,t]=route[i-1], dx=route[i][0]-x, dt=route[i][1]-t, a=atan2(dx,dt);
        const count=ceil(hypot(dx,dt)/1.76);
        for(let j=0;j<count;j++) for(const s of sides) {
            const f=(j+.5)/count;
            box('paint',x+dx*f+s*.21*cos(a),.04,z+t+dt*f-s*.21*sin(a),.12,.02,.49,amber,false,(a*deg-58*s+540)%360-180);
        }
    }
}

for(let n=1;n<=12;n++) {
    const z=(n-1)*50, start=n===1?-18:z, end=n===12?620:z+50;
    sectors.push({id:n,label:labels[n-1],start,end,bridge:bridges.includes(n)});
    yard(n,start,end);
    if(n===12) break;
    if(n===8) {switchback(z);continue;}
    if(n===1) intake();
    else for(let j=0;j<4;j++) wing(n,j,z);
    if(bridges.includes(n)) gantry(z);
    else for(const s of sides) {
        if(n!==1) furnish(5.2*s,z+25+2.7*s,n%2===0?4:2,s);
        for(let j=-2;j<=2;j++) stripe(s*2.76+j*.52,z+46,.27,.49);
        lamp(s*4.4,.038,z+46,.32,.048,.82,mint);
    }
}

// FieldJobs.ClearSite uses the ArenaObstacle layer and checks the approach
// towards -Z. All metalwork near these interaction pads is axis aligned.
const obstacles=boxes.filter(b=>b.solid && !['floor','deck','ramp'].includes(b.kind));
function clearSite(offset,depth) {
    const near=obstacles.filter(b=>abs(b.p[2]-depth)<18 && abs(b.p[0])-hypot(b.s[0],b.s[2])/2<=10);
    assert(near.every(b=>b.yaw===0));
    const dx=(b,x)=>max(0,abs(b.p[0]-x)-b.s[0]/2);
    const dz=(b,z)=>max(0,abs(b.p[2]-z)-b.s[2]/2);
    for(const sign of [1,-1]) for(let i=0;i<8;i++) for(let j=0;j<7;j++){
        const x=sign*(offset+Math.sign(offset)*ceil(i/2)*(i%2?-1.32:1.32));
        const z=depth+ceil(j/2)*(j%2?-1.24:1.24);
        if(abs(x)<2.45 || abs(x)>8.95) continue;
        if(near.some(b=>dx(b,x)<=1.02 && dz(b,z)<=1.02)) continue;
        if(!near.some(b=>hypot(dx(b,x),dz(b,z-2.15))<=.76)) return [round(x),0,round(z)];
    }
    throw new Error('No approach to '+offset+', '+depth);
}
function jobList() {
    const src=read('FieldJobs').split('case 16:')[1].split('Aid("Borys"')[0];
    const jobs=[];
    for(const line of src.trim().split(/\r?\n/)) {
        const match=line.match(/(Task|Add)\(K\.(\w+),([\d.]+)f?,(?:([-\d.]+)f?,)?"([^"]+)","([^"]+)"(?:,(-?\d+))?(?:,(\d+))?/);
        assert(match,'Unsupported mission entry '+line);
        const [,op,kind,v,lateral,label,en,circuit,hold]=match;
        const deck=line.includes('onDeck:true');
        const x=op==='Add'?Number(lateral):(jobs.length%2?-7.45:7.45)*((16+Number(v))%4===2?-1:1);
        const z=op==='Add'?Number(v):Number(v)*50-7;
        jobs.push({kind,p:deck?[x,4.5,z]:clearSite(x,z),label,en,circuit:Number(circuit||0),hold:Number(hold||0)});
    }
    return jobs;
}
const jobs=jobList();
const spawn=[0,0,6], terminal=jobs[2].p, key=jobs[12].p, gate=[0,0,549], boss=[0,0,575], exit=[0,0,611];
function interactables() {
    const [x,y,z]=terminal;
    const consolePart=(a,h,b,w,r,d,c)=>box('terminal',x+a,y+h,z+b,w,r,d,c);
    consolePart(0,.1,0,1.08,.2,.9,dark);
    consolePart(0,.63,0,.72,1.06,.52,steel);
    consolePart(0,.98,-.25,1.17,.125,.51,frame);
    for(let i=-1;i<=1;i++) consolePart(.24*i,1.05,-.36,.18,.04,.12,i?blue:mint);
    consolePart(0,1.46,0,1.2,.78,.28,dark);
    consolePart(0,1.46,-.15,1.03,.63,.024,navy);
    for(let j=0;j<4;j++) consolePart(-.045*j,1.67-.12*j,-.17,.83-.09*j,.046,.023,j===0?mint:blue);
    consolePart(0,1.87,0,.93,.055,.16,mint);
    const [u,v,t]=key;
    const cardPart=(a,h,b,w,r,d,c)=>box('key',u+a,v+h,t+b,w,r,d,c);
    cardPart(0,.11,0,1.15,.22,1.15,dark);
    cardPart(0,.24,0,.94,.06,.94,amber);
    cardPart(0,.29,0,.82,.06,.82,frame);
    cardPart(0,.92,0,.7,.95,.1,amber);
    cardPart(0,1.22,0,.71,.13,.14,dark);
    cardPart(0,.84,0,.34,.25,.14,white);
    for(const s of sides) cardPart(s*.25,.57,0,.06,.16,.14,mint);
    // Extraction marker, UE-only. Its location is distinct from the final encounter.
    for(const s of sides) {
        lamp(s*2,.027,611,.13,.048,4.13,mint);
        lamp(0,.027,611+s*2,3.87,.048,.13,mint);
        for(let i=0;i<3;i++) trim(s*.52,.03,610+i*.78,.16,.043,1.21,mint,false,-s*58);
    }
}
interactables();
const data={map:16,spawn,terminal,key,gate,boss,exit,sectors,bays,jobs};

function verify() {
    // Prevent silent drift in the hand-ported sections of the Unity builder.
    assert.match(guard,/GalleryDepth=2\.2f, GalleryEnd=11f/);
    assert.match(guard,/Rise=4\.5f, Half=2\.7f, Low=7, High=16/);
    assert.match(red,/float t=z\+25\+sign\*11\.35f/);
    assert.match(red,/int code=n\*5\+bay\*3,kind=code%8/);
    assert.match(read('HeliosStation'),/Span\(7,16,0,h\);Span\(16,34,h,h\);Span\(34,43,h,0\);/);
    assert.match(read('ColonyMission'),/final=Place\(n,4,ColonyPath\.Point\(ColonyPath\.Final\+25\)/);
    assert.equal(labels.length,12);
    assert.deepEqual(bridges,[2,4,6,9,11]);
    assert.deepEqual(terminal,[1.68,4.5,72.6]);
    assert.deepEqual(key,[-9.5,4.5,525]);
    assert.equal(jobs.length,14);
    assert.equal(bays.length,40);
    assert.equal(new Set(bays.map(b=>b.name)).size,40);
    const signatures=new Set();
    for(const b of boxes) {
        const signature=JSON.stringify([b.p,b.s,b.yaw,b.pitch,b.shape]);
        assert(!signatures.has(signature),'Duplicate shape '+signature);
        signatures.add(signature);
        assert(/^[0-9A-F]{6}$/.test(b.color));
        assert(b.s.every(v=>Number.isFinite(v) && v>0 && v<=80),'Invalid size '+signature);
        assert(abs(b.p[0])<32 && b.p[1]>=-.5 && b.p[1]<7 && b.p[2]>=-19 && b.p[2]<=621,signature);
        assert(abs(b.yaw)<=180 && abs(b.pitch)<=27);
        if(b.kind==='hull') assert(b.solid);
    }
    const floors=boxes.filter(b=>b.kind==='floor');
    assert.equal(floors.length,12);
    for(const [i,b] of floors.entries()) {
        assert(b.solid && b.p[1]+b.s[1]/2===0);
        assert.equal(b.p[2]-b.s[2]/2,sectors[i].start);
        assert.equal(b.p[2]+b.s[2]/2,sectors[i].end);
        if(i>0) assert.equal(sectors[i].start,sectors[i-1].end);
    }

    // Flood-fill the lower level at 25 cm. Inflate each oriented obstacle
    // by a standing capsule's horizontal radius plus half a grid step.
    // Exclude the full ramp footprint, even where one could crouch below.
    const spacing=.25, radius=.48, height=1.96, margin=radius+spacing/2;
    const nx=257,nz=2553, cells=new Uint8Array(nx*nz);
    const id=(x,z)=>Math.round((z+18)/spacing)*nx+Math.round((x+32)/spacing);
    const walkable=boxes.filter(b=>b.solid && (b.kind==='ramp'||b.kind==='deck'));
    assert.equal(obstacles.filter(b=>b.kind==='support').length,20);
    assert.equal(obstacles.filter(b=>b.kind==='wall').length,158);
    assert.equal(obstacles.filter(b=>b.kind==='hull').length,729);
    assert.equal(walkable.filter(b=>b.kind==='ramp').length,10);
    assert.equal(walkable.filter(b=>b.kind==='deck').length,15);
    for(const b of [...obstacles,...walkable]) {
        const [x,y,z]=b.p,[w,h,d]=b.s;
        const c=cos(b.yaw/deg), s=sin(b.yaw/deg);
        const length=d*abs(cos(b.pitch/deg))+h*abs(sin(b.pitch/deg));
        const bottom=y-(h*abs(cos(b.pitch/deg))+d*abs(sin(b.pitch/deg)))/2;
        if(bottom>height) continue;
        const r=hypot(w/2+margin,length/2+margin);
        for(let j=max(0,floor((z+18-r)/spacing));j<=min(nz-1,ceil((z+18+r)/spacing));j++)
        for(let i=max(0,floor((x+32-r)/spacing));i<=min(nx-1,ceil((x+32+r)/spacing));i++) {
            const a=i*spacing-32-x,t=j*spacing-18-z;
            if(abs(c*a-s*t)<=w/2+margin && abs(s*a+c*t)<=length/2+margin) cells[j*nx+i]=1;
        }
    }
    const queue=new Int32Array(nx*nz);
    let next=0,end=0;
    function enter(i) {
        if(cells[i]===0) { cells[i]=2;queue[end++]=i; }
    }
    enter(id(spawn[0],spawn[2]));
    while(next<end) {
        const i=queue[next++];
        assert(i%nx!==0 && i%nx!==nx-1 && i>=nx && i<nx*(nz-1),'Perimeter leak');
        enter(i-1);enter(i+1);enter(i-nx);enter(i+nx);
    }
    const reachable=(x,z)=>assert.equal(cells[id(x,z)],2,'Unreachable '+[x,z]);
    for(const [x,y,z] of [...bays,...jobs].map(b=>b.p).concat([spawn,gate,boss,exit])) if(y===0) reachable(x,z);
    for(const p of [[-8.5,30],[-3.4,33],[8.65,33.8],[.8,20.5],[-6.48,371.8],[-2.28,364.18],[11.5,376.8]]) reachable(...p);
    // Compare actual rotated top edges to the intended walking surface.
    // Ensure every ramp has a reachable approach and both galleries join
    // the same deck. At each crossing, verify free travel UNDER the deck.
    for(const n of bridges) {
        const z=50*(n-1);
        const spans=walkable.filter(b=>abs(b.p[2]-z-25)<20);
        assert.equal(spans.length,5);
        for(const [x,a,b,h0,h1,w] of [[0,7,16,0,4.5,5.4],[0,16,34,4.5,4.5,5.4],[0,34,43,4.5,0,5.4],
            [-6.85,22.8,27.2,4.5,4.5,8.3],[6.85,22.8,27.2,4.5,4.5,8.3]]) {
            const span=spans.find(p=>p.p[0]===x && abs(p.p[2]-z-(a+b)/2)<.1);
            assert(span && span.s[0]===w && span.s[1]===.25 && span.yaw===0);
            const c=cos(span.pitch/deg), s=sin(span.pitch/deg);
            for(const sign of sides) {
                const t=sign*span.s[2]/2;
                assert(abs(span.p[1]+.125*c+t*s-(sign<0?h0:h1))<.0001);
                assert(abs(span.p[2]-.125*s+t*c-z-(sign<0?a:b))<.0001);
            }
            if(h0===h1) assert.equal(span.p[1]-span.s[1]/2,4.25);
        }
        // Trace the standing capsule from ground, along the elevated centre,
        // up to both ends of the transverse gallery, then down to ground.
        const near=obstacles.filter(b=>abs(b.p[2]-z-25)<30);
        function above(x,y,t) {
            for(const b of near) {
                if(b.p[1]+b.s[1]/2<=y || b.p[1]-b.s[1]/2>=y+height) continue;
                const c=cos(b.yaw/deg), s=sin(b.yaw/deg);
                const dx=x-b.p[0], dz=z+t-b.p[2];
                const a=max(0,abs(dx*c-dz*s)-b.s[0]/2);
                const d=max(0,abs(dx*s+dz*c)-b.s[2]/2);
                assert(a*a+d*d>margin*margin,'Obstructed upper route '+[x,y,z+t]);
            }
        }
        for(let t=6;t<=44;t+=spacing) above(0,min(4.5,max(0,min(t-7,43-t)/2)),t);
        for(let x=-10;x<=10;x+=spacing) above(x,4.5,25);
        reachable(0,z+6);reachable(0,z+44);
        for(let x=-10;x<=10;x+=spacing) reachable(x,z+25);
        for(const [x,h,t] of [terminal,key]) if(abs(t-z-25)<20)
            assert(spans.some(b=>abs(b.p[0]-x)+radius<=b.s[0]/2 && abs(b.p[2]-t)+radius<=b.s[2]/2 && b.p[1]+b.s[1]/2===h));
    }
}
verify();
const output=JSON.stringify(data).slice(0,-1)+',\n"boxes":[\n'+boxes.map(b=>JSON.stringify(b)).join(',\n')+'\n]}\n';
if(process.argv.includes('--check')) {
    assert(fs.readFileSync(dest,'utf8').replace(/\r\n/g,'\n')===output,'Arsenal.json is stale. Run Arsenal.cjs without --check.');
} else {
    fs.mkdirSync(path.dirname(dest),{recursive:true});
    fs.writeFileSync(dest,output);
}
console.log('Arsenal OK: '+boxes.length+' instances, '+boxes.filter(b=>b.solid).length+' colliders, 40 bays, 14 jobs, 5 two-level crossings.');
