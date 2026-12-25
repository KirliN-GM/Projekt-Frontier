// Frontier 05 / 6-operator series. Run after BreachScan.cjs. All tailoring in
// reference-pose cm (+X forward, +Y right). Preserve Tripo tangent UVs and binds.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {writer}=require('./Meshes.cjs');
const dir=path.resolve(__dirname,'../Saved/Meshes/Rigged');
const raw=fs.readFileSync(path.join(dir,'Breacher.glb'));
const size=raw.readUInt32LE(12),doc=JSON.parse(raw.subarray(20,20+size));
const pr=doc.meshes[0].primitives[0], attr=pr.attributes;
function read(i){
    const a=doc.accessors[i], v=doc.bufferViews[a.bufferView];
    const Type=({5123:Uint16Array,5125:Uint32Array,5126:Float32Array})[a.componentType];
    assert(!v.byteStride&&!a.byteOffset&&Type);
    return new Type(raw.buffer,raw.byteOffset+28+size+v.byteOffset,v.byteLength/Type.BYTES_PER_ELEMENT);
}
const src=read(attr.POSITION),ns=read(attr.NORMAL),tex=read(attr.TEXCOORD_0),idx=read(pr.indices);
const bones=read(attr.JOINTS_0),weights=read(attr.WEIGHTS_0),ibm=read(doc.skins[0].inverseBindMatrices);
assert(src.length===45163*3 && ibm.length===19*16);
const unit=a=>scale(a,1/Math.hypot(...a)),scale=(a,k)=>a.map(x=>x*k);
const add=(a,b)=>a.map((x,i)=>x+b[i]),sub=(a,b)=>a.map((x,i)=>x-b[i]);
const cross=([x,y,z],[a,b,c])=>[y*c-z*b,z*a-x*c,x*b-y*a],dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
const ramp=(a,b,x)=>{const t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t)};
const swap=([x,y,z])=>[x,z,y],rad=Math.PI/180, sin=Math.sin,cos=Math.cos;
const classes=[
    ['Pathfinder',.85,.89,.77,.66],
    ['Vanguard',.96,.98,.93,.87],
    ['Lifeline',.88,.91,.82,.71],
    ['Relay',.99,1,.96,.93],
    ['Bulwark',1.115,1.10,1.16,1.19]
];
// Material regions on UV1.x. UV1.y acts as a seam wear mask.
const plate=1,boot=2,trim=3,badge=4,glass=5,light=6,steel=7,rubber=8,fabric=9,ceramic=10;
function build(role){
    const [name,width,depth,girth,pauldron]=classes[role];
    const V=[],faces=Array.from(idx);
    for(let i=0;i<src.length/3;i++){
        const [x,y,z]=scale(swap(src.subarray(i*3,i*3+3)),100),a=Math.abs(y),s=y<0?-1:1;
        const J=Array.from(bones.subarray(4*i,4*i+4)),W=Array.from(weights.subarray(4*i,4*i+4));
        let p=[0,0,0],n=[0,0,0];
        for(let l=0;l<4&&W[l]>0;l++){
            const joint=J[l],k=(joint-3)%8,leg=joint>=3&&k<3,arm=joint>=3&&k>=3&&k<=5;
            let f=depth,h=width,cy=0,cz=0,ax=0,g=1;
            if(arm){
                cy=s*(30+5.6*ramp(166,131,z)+1.6*ramp(131,100,z));
                const cap=ramp(144,163,z);
                f=h=girth+cap*(pauldron-girth);cz=163;g=1+cap*(pauldron-1)*.78;
            }else if(leg){
                cy=s*(13.8+2.35*ramp(111,55,z));f=h=girth+(1-girth)*.6*ramp(40,0,z);
            }else if(joint===2){
                // Seat the liner beneath a different hard shell for each class.
                f=.68;h=.76;cz=177;g=.82;ax=1.5;
            }else{
                // Stow the ammunition bandolier inside the new load-bearing vest.
                f*=1-.31*ramp(18,28,x)*ramp(135,148,z)*ramp(169,158,z);
                if(role===0||role===2)f*=1-.28*ramp(-12,-26,x);
                if(role===0||role===2)h*=1-.08*ramp(152,134,z)*ramp(105,125,z);
            }
            p=add(p,scale([x*f+ax,cy+(y-cy)*h,cz+(z-cz)*g],W[l]));
            n=add(n,scale([ns[3*i]/f,ns[3*i+2]/h,ns[3*i+1]/g],W[l]));
        }
        V.push({p,n:unit(n),uv:[tex[2*i],tex[2*i+1]],mask:[0,0],J,W});
    }
    const addV=(p,n,uv,id,j,w=0)=>V.push({p,n:unit(n),uv,mask:[id/16,w],J:[j,0,0,0],W:[1,0,0,0]})-1;
    function tri(i,j,k){
        const a=V[i],b=V[j],c=V[k],q=cross(sub(b.p,a.p),sub(c.p,a.p));
        if(Math.hypot(...q)<.00001)return;
        // The glTF axis swap reverses winding.
        if(dot(q,add(a.n,add(b.n,c.n)))>0)faces.push(i,k,j);else faces.push(i,j,k);
    }
    const quad=(i,j,k,l)=>{tri(i,j,k);tri(i,k,l)};
    // Lathed shells with elliptical, rounded-rectangle or ridged profiles.
    function shell(j,id,rows,sides=24,ex=.76,arc=180){
        const z0=rows[0][0],z1=rows.at(-1)[0];
        const power=(v,k)=>Math.sign(v)*Math.pow(Math.abs(v),k);
        const point=([z,x,rx,ry,y=0],a)=>[x+rx*power(cos(a),ex),y+ry*power(sin(a),ex),z];
        let last=[];
        for(let r=0;r<rows.length;r++){
            const row=rows[r],ring=[];
            for(let s=0;s<=sides;s++){
                const t=s/sides,a=arc*rad*(2*t-1),p=point(row,a);
                let m=sub(point(row,a+.002),point(row,a-.002));
                let v=sub(point(rows[Math.min(r+1,rows.length-1)],a),point(rows[Math.max(0,r-1)],a));
                const no=cross(m,v);
                if(id===fabric){
                    const drape=.45*sin(a*7+r*.6)+.23*sin(a*11-r*.243);
                    p[0]+=cos(a)*drape;p[1]+=sin(a)*drape;
                    p[2]+=sin(a*4+.65*r)*.64;
                }
                ring.push(addV(p,no,[arc>100?t*2:t,1-(row[0]-z0)/(z1-z0)],id,j,(r===0||r===rows.length-1)?.95:.08));
                if(s&&r)quad(last[s-1],last[s],ring[s],ring[s-1]);
            }
            last=ring;
        }
    }
    // Eight-sided die-cast panels. Each cap, bevel and side has its own normals.
    function panel(j,id,center,dims,cut=.15,tilt=0,turn=0,pitch=0){
        const [D,L,H]=dims.map(x=>x/2),c=Math.min(H,L)*cut,b=Math.min(.46,D*.45,H*.22,L*.22);
        const a=tilt*rad,m=turn*rad,v=pitch*rad;
        function rot([x,y,z]){
            const u=y*cos(a)-z*sin(a),w=y*sin(a)+z*cos(a),f=x*cos(v)-w*sin(v);
            return [f*cos(m)-u*sin(m),f*sin(m)+u*cos(m),x*sin(v)+w*cos(v)];
        }
        function loop(d,e){
            let h=H-e,l=L-e,k=Math.min(c,h*.92,l*.92);
            return [[l-k,h],[l,h-k],[l,-h+k],[l-k,-h],[-l+k,-h],[-l,-h+k],[-l,h-k],[-l+k,h]].map(([y,z])=>[d,y,z]);
        }
        function polygon(ps,wear){
            const normal=unit(cross(sub(ps[1],ps[0]),sub(ps[2],ps[0])));
            const no=rot(dot(normal,ps[0])<0?scale(normal,-1):normal);
            const ids=ps.map(([x,y,z])=>{
                const uv=Math.abs(normal[0])>.56?[.5+y/(L*2),.5-z/(H*2)]:
                    Math.abs(normal[2])>.56?[.5+y/(L*2),.5-x/(D*2)]:[.5+x/(D*2),.5-z/(H*2)];
                return addV(add(center,rot([x,y,z])),no,uv,id,j,wear);
            });
            for(let a=1;a<ids.length-1;a++)tri(ids[0],ids[a],ids[a+1]);
        }
        const loops=[loop(-D,b),loop(-D+b,0),loop(D-b,0),loop(D,b)];
        polygon(loops[0],0);polygon(loops[3],0);
        for(let h=0;h<3;h++)for(let i=0;i<8;i++){
            const k=(i+1)%8,l=loops[h],r=loops[h+1];polygon([l[i],l[k],r[k],r[i]],h===1?.04:.96);
        }
    }
    function tube(j,id,start,end,r,r2=r,sides=12){
        const axis=unit(sub(end,start)),up=unit(cross(axis,Math.abs(axis[2])>.94?[0,1,0]:[0,0,1])),side=cross(axis,up);
        const len=Math.hypot(...sub(start,end)),b=Math.min(len*.19,r*.12,r2*.12);
        let last=[];
        for(const [z,radius,dz,edge] of [[0,r*.015,-1,0],[0,r-b,-.7,.7],[b,r,-.12,1],[len-b,r2,.12,0],[len,r2-b,.7,.8],[len,r2*.015,1,0]]){
            const loop=[];
            for(let q=0;q<=sides;q++){
                const a=q*2*Math.PI/sides,m=add(scale(up,cos(a)),scale(side,sin(a)));
                const p=add(add(start,scale(axis,z)),scale(m,radius)),n=add(scale(axis,dz),scale(m,1-Math.abs(dz)));
                loop.push(addV(p,n,[.5+cos(a)*radius/(2*r),.5+sin(a)*radius/(2*r)],id,j,edge));
                if(last.length&&q)quad(last[q-1],last[q],loop[q],loop[q-1]);
            }
            last=loop;
        }
    }
    const head=(...args)=>panel(2,...args),vest=(...args)=>panel(1,...args);
    function lamp(j,x,y,z,r,depth=1.3,lit=true){
        const lens=(id,off,h,size)=>tube(j,id,[x+off,y,z],[x+off+h,y,z],r*size,r*size,16);
        lens(boot,-.65,depth+.44,1.1); lens(steel,depth-.4,.44,.98);
        lens(glass,depth,.18,.79); if(lit)lens(light,depth+.17,.075,.21);
    }
    function crossmark(j,x,y,z,h,turn=0){
        panel(j,badge,[x,y,z],[.32,h,.31*h],.1,0,turn);
        panel(j,badge,[x+.06,y,z],[.34,h*.31,h],.1,0,turn);
    }
    function line(j,id,a,b,r){
        const m=scale(add(a,b),.5),d=sub(b,a);
        panel(j,id,m,[r,Math.hypot(...d),r],.38,Math.atan2(d[2],d[1])/rad,0);
    }
    const sides=[-1,1];
    // Sealed collar, flex joints and under-visor respirator.
    shell(1,rubber,[[169,0,15,16],[174,0,16,17],[178,1,14,15],[180,2,12,13]],26,.93);
    shell(2,boot,[[175,3,7,8],[178,3,11,10],[184,3,13,12],[194,3,13.4,12.5],[200,2,10,10],[203,2,.1,.1]],26,.9);
    const chest=[18,20,19,21,23][role];
    if(role===0){
        // Horizon. A ballistic shroud with an overhanging brow and a staggered sensor array.
        shell(2,fabric,[[174,-1,14,17],[177,-1,15,17.4],[183,-1,15.2,15.6],[194,1,15.7,14.2],[198,1,16.9,14.4],[203,1,13,12],[205.5,1,8,7.8],[206.6,1,.1,.1]],28,.91);
        head(boot,[14,0,190],[5.7,23,11],.6);
        for(const s of sides){
            head(plate,[9,s*10.4,186],[6,5.2,13],.47,s*14,s*31);
            head(trim,[13,s*9.3,188],[1,1.5,7],.52,s*19,s*25);
            head(fabric,[12,s*7,182],[7,10.6,7.9],.63,s*18,s*27);
            head(boot,[16,s*5.2,191.6],[3.4,11.8,7.2],.54,s*10,s*13);
            line(2,trim,[17,0,196],[17,s*10,195],.69);
            for(let i=0;i<3;i++)head(steel,[16.7,s*3.2,181+i*1.32],[.55,3,.41],.3,s*13);
        }
        head(boot,[16,0,183],[3.4,6,9],.61);
        lamp(2,17.4,-5.4,191.4,3.54,3.6);lamp(2,17.4,3.4,190.6,2.77,2.35);
        lamp(2,16.6,9,191.6,1.68,1.46);// Reinforced edge of the hood over the forehead.
        shell(2,fabric,[[195,1,16.9,14.4],[197,1,18.42,15.2],[201,1,15.4,14],[205,0,9.3,9]],32,.84,114);
        for(const s of sides){
            head(fabric,[9,s*12.7,189.5],[5,4.4,19],.6,s*14,s*31,-8);
            tube(2,steel,[14.4,s*6.4,181],[15.4,s*7,180],1.65,1.3);
            // Reinforced textile mantle falls over the shoulder.
            panel(1,fabric,[2,22*s,175],[29,21,4.2],.54,-s*19,0,-13);
            panel(1,fabric,[13,19*s,170],[7,14,12],.46,-s*24,s*34,-4);
            panel(1,trim,[16.2,20*s,169],[2,5.6,5.2],.17,-s*24,s*34,-4);
        }
        for(let i=0;i<3;i++)shell(1,i===1?plate:fabric,[[164+i*3,0,18,22-i],[168+i*3,0,19,23-i],[171+i*3,0,18,22-i]],28,.92);
        for(let i=0;i<5;i++)vest(fabric,[chest+1,7-i*4,166-i*2.7],[3,11-i,5],.53,29);
        vest(boot,[chest+1,0,151],[3,31,9],.21,-21);
        for(let i=-2;i<=2;i++){
            vest(i===1?trim:fabric,[chest+3,i*5,151-i*2],[2,4.6,7.5],.19,-21);
            vest(boot,[chest+4,i*5,152-i*2],[.6,4.2,1.2],.23,-21);
        }
        tube(1,boot,[-15,-17,129],[-15,-19,187],3.1,3.1);
        for(let z of [141,162,183])tube(1,trim,[-15,-19,z],[-15,-19,z+1.4],3.42);
    }
    if(role===1){
        // Wektor. Swept shock plates and a split, forward inclined optic.
        shell(2,plate,[[186,1,13,13.2],[194,1,15,13.85],[198,1,16.3,14.4],[204,1,11,11],[206,0,6,6],[206.3,0,.1,.1]],24,.69);
        head(plate,[7.8,0,202.4],[17,6.6,3.8],.3,0,0,-18);
        for(const s of sides){
            head(plate,[8,s*7.4,200.3],[13,9,5],.52,-s*17,s*11,-17);
            head(steel,[9,s*11.7,198.8],[10,1.24,2.4],.5,-s*16,s*11,-21);
            head(boot,[14,s*5.7,197.5],[4.5,12,4.4],.58,s*18,s*24,-12);
        }
        head(boot,[14,0,184],[7,10,10],.61,0,0,13);
        for(const s of sides){
            const a=s*17;
            head(boot,[15.3,6*s,191.7],[5.3,14.4,8.8],.44,a,s*26);
            head(glass,[17.5,6*s,191.7],[1.84,14.2,4.5],.5,a,s*26);
            head(light,[18.48,6.1*s,191.5],[.4,12.6,1.42],.7,a,s*26);
            head(plate,[15,6.5*s,195.45],[3.9,14.5,2],.54,a,s*25);
            head(steel,[11,9.5*s,184],[6,5.5,11],.46,-s*28,s*35,12);
            head(plate,[12,9*s,184],[6,5.5,9.6],.36,-s*28,s*35,12);
            tube(2,boot,[1,11*s,189],[1,15*s,189],5,4.5);
            tube(2,badge,[1,15*s,189],[1,15.6*s,189],3.1,2.7);
            head(ceramic,[-1,s*14,194],[14,2,2],.3,0,0,5);
            vest(plate,[chest-1,9*s,158],[6,19,17],.5,s*16,s*14,7);
            for(let i=0;i<2;i++)vest(i?badge:trim,[chest+2.3,8.8*s,157+i*2.7],[.96,19.5,i?1.2:3],.38,s*16,s*14);
        }
        for(let i=0;i<5;i++)head(steel,[17.6,i*1.25-2.5,183],[1,.55,5.3-Math.abs(2-i)],.35,0,0,13);
        for(let i=-1;i<=1;i++){
            vest(boot,[20,i*8,140],[6.5,7.6,14],.21,0,i*12);
            vest(fabric,[23,i*8,140],[2,7.2,12],.21,0,i*12);
            vest(trim,[23.5,i*8,144],[1.54,6.8,2],.21,0,i*12);
        }
        tube(1,rubber,[-17,18,151],[-18,23,190],.73,.35);
    }
    if(role===2){
        // Mica. Panoramic rescue helmet, trauma case and twin infusion flasks.
        shell(2,plate,[[176,3,7,9],[179,3,11.8,11],[185,2,14,13],[196,1,15.7,14],[202,1,12,11],[205,1,6.8,6.8],[206,1,.1,.1]],32,.98);
        shell(2,boot,[[180,5,10,8],[182,4,13,10],[190,3,16,13.6],[197,3,14,13.4],[200,3,11,10]],28,.89,82);
        shell(2,glass,[[181,5,10.6,8.6],[183,4,13.6,10.7],[190,3,16.6,14.2],[196,3,15.35,14],[199,3,12,12]],34,.94,76);
        shell(2,trim,[[197,3,14.6,14.4],[198,3,14.4,14],[200,3,12.6,13]],26,.93,100);
        shell(2,light,[[182,5,12.5,10],[182.56,5,12.9,10.3]],24,.87,61);
        for(const s of sides){
            tube(2,rubber,[3,s*10,188],[3,s*15,188],5.65,5.13);
            tube(2,plate,[3,s*15,188],[3,s*16,188],4.7);
            tube(2,trim,[3,s*16,188],[3,s*16.6,188],3.5);
            head(plate,[10,9.7*s,182],[5,4.1,10.9],.41,s*43,s*31);
            head(trim,[12,11*s,182],[2,2.4,4],.26,s*43,s*31);
            tube(1,boot,[-16,s*15,130],[-16,s*15,169],5.25);
            tube(1,ceramic,[-16,s*15,135],[-16,s*15,165],5.56);
            for(let z of [138,157,161])tube(1,trim,[-16,s*15,z],[-16,s*15,z+2],5.8);
            for(let i=0;i<2;i++){
                const y=(9+i*4.6)*s;
                tube(1,boot,[19,y,142],[19,y,153],2.23);
                tube(1,trim,[19,y,144],[19,y,150],2.42);
                tube(1,steel,[19,y,153],[19,y,155],1.45);
            }
        }
        head(trim,[7,0,203.5],[12,3,2.4],.36,0,0,-18);
        head(plate,[14.4,0,179.1],[4.5,12,5.8],.45);
        head(boot,[16.7,0,179.8],[1,8.7,2],.6);
        for(let y of [-3,0,3])head(steel,[17.4,y,179.8],[.8,1.2,2],.33);
        vest(plate,[18.3,0,158],[6.2,29,17],.58);
        vest(boot,[21.6,0,158],[1.3,13,13],.47);
        crossmark(1,22.4,0,158,9.6);
        vest(plate,[-20,0,151],[9,26,38],.34);
        vest(trim,[-25,0,152],[2,24,7],.31);
        crossmark(1,-26.3,0,153,14,180);
    }
    if(role===3){
        // Spectra. A lifting industrial welding shield with binocular range finder.
        shell(2,plate,[[184,0,13.2,13],[197,0,15,14.7],[202,0,13.1,13.9],[204,0,10,10],[204.5,0,.1,.1]],20,.55);
        head(boot,[14,0,190],[7.8,25,26],.43,0,0,-7);
        head(plate,[16.1,0,190],[5.5,24,24],.46,0,0,-7);
        head(boot,[18.3,0,193.8],[4.2,23.1,9],.21,0,0,-7);
        head(glass,[20.4,0,193.65],[1.19,21.5,6.3],.25,0,0,-7);
        head(light,[21.1,0,194.65],[.38,18.75,1.05],.32);
        for(let i=0;i<7;i++)head(steel,[19,(i-3)*1.6,184],[1.2,.7,5.6],.24,-20);
        for(const s of sides){
            tube(2,boot,[3,s*11,193],[3,s*16,193],6.1,5.7);
            tube(2,steel,[3,s*16,193],[3,s*16.5,193],4.8,4.3);
            tube(2,boot,[3,s*16.5,193],[3,s*17,193],2.67,2.6,6);
            lamp(2,16.8,9*s,186,1.8,2.4);
            vest(boot,[19,s*10,154],[7.9,18,20],.41,0,s*21);
            vest(plate,[22,s*11,159],[3.4,14,8],.29,0,s*21);
            for(let i=0;i<4;i++)vest(steel,[23,s*(5+i*3.2),152],[2.5,1.69,5.7],.38,15,s*21);
            vest(steel,[-23,s*15,154],[13,13,43],.2);
            for(let i=0;i<4;i++)vest(boot,[-23,s*15,148+i*5],[15,15,2.4],.2);
        }
        for(const side of sides){
            head(boot,[3,10*side,201.3],[17,5.1,5.55],.45);
            head(plate,[5,10*side,202.15],[18,4,5.24],.39);
            head(boot,[14.7,12*side,186],[3.3,3,14],.45,-side*21);
        }
        head(plate,[4,-15.5,200],[14,5.1,6.8],.4);
        lamp(2,11,-15.5,200,2.23,1.4);
        for(let s of sides){
            const z=s===1?184:200;
            tube(1,rubber,[-21,s*18,164],[-21,s*21,z],1.8,1.6);
            tube(1,trim,[-21,s*21,z],[-21,s*21,z+6],1.5,1.2);
            tube(1,steel,[-21,s*21,z+6],[-21,s*21,z+17],.56,.31);
        }
        vest(trim,[24,0,154],[2.5,9,15],.36);
        for(let i=0;i<4;i++)vest(i===2?light:boot,[25.4,0,150+i*2.4],[.59,6,1.23],.3);
    }
    if(role===4){
        // Cyclone. Armoured gorget, wide twin thermal sight and external power feeds.
        for(let i=0;i<2;i++)shell(1,i?plate:boot,[[160+i*6,0,23,26],[165+i*7,0,25,26],[170+i*7,0,22.5,23]],24,.7);
        shell(2,plate,[[177,3,12,12],[184,2,15,15],[198,1,17,15.4],[204,0,14,14],[207,-1,9,9],[207.3,-1,.1,.1]],20,.57);
        head(boot,[16,0,192],[7,29,12],.44);
        head(glass,[19.2,0,192],[2,26,8.3],.28);
        for(let z of [190.65,193.35])head(light,[20.22,0,z],[.55,24,1.17],.58);
        head(boot,[3,0,205],[21,12,4.9],.41,0,0,-7);
        head(plate,[3.5,0,205.6],[20,10.6,4.9],.4,0,0,-7);
        for(const s of sides){
            head(plate,[5,11*s,201],[20,7.6,6.7],.42,-s*21,s*2,-9);
            head(steel,[7,14.8*s,197],[19,3.64,4.4],.35,-s*12,0,-12);
            tube(2,boot,[3,15*s,189],[3,18.5*s,189],5,4.5,8);
            tube(2,steel,[3,18.5*s,189],[3,19.5*s,189],3.71,3.44,8);
            tube(2,boot,[3,19.5*s,189],[3,20*s,189],2.42,2,8);
            vest(boot,[8,s*19.5,171],[19,9,12],.42,s*18,s*6,-15);
            vest(trim,[12,s*19.5,172],[17,8,2],.4,s*18,s*6,-15);
        }
        head(steel,[15,0,199],[7,29,3.8],.57);
        head(trim,[17,0,199],[4,21,3.2],.47);
        head(boot,[15.7,0,182],[7,20,10],.48);
        for(let i=-3;i<=3;i++)head(steel,[19.3,i*2.2,182],[1.6,1.26,7.2],.46);
        for(const s of sides){
            head(plate,[8,14*s,189],[17,7,20],.42,0,-s*10);
            head(trim,[13,15*s,183],[9,4,3.33],.26,0,s*19);
            vest(plate,[21,12*s,154],[10,22,22],.41,s*13,s*18);
            vest(trim,[25.8,12*s,157],[2.8,20.2,3],.35,s*13,s*18);
            vest(boot,[25,11*s,149],[4,17,6],.5,s*13,s*18);
            for(let i=0;i<4;i++)vest(steel,[27,8*s+i*2.1*s,149],[1.7,1.34,4],.32,s*31,s*18);
            tube(1,boot,[-23,16*s,124],[-23,16*s,181],8.1);
            tube(1,plate,[-23,16*s,135],[-23,16*s,176],8.6);
            for(let z of [134,140,165,171])tube(1,trim,[-23,16*s,z],[-23,16*s,z+3.1],9.04);
        }
        vest(boot,[24,0,159],[10,11,16],.6);
        lamp(1,29,0,159,4.47,1.7);
    }
    // Each insert is bound to the moving limb, including the rear of the suit.
    for(const s of sides){
        const knee=s<0?4:12,arm=knee+2;
        const bulky=role===4,x=[8.5,12.5,10,12.7,14][role],y=s*(30+x*.31);
        const guard=(...p)=>panel(arm,...p);
        if(bulky){
            for(let i=0;i<3;i++){
                guard(plate,[1,s*(39-i*2),158+i*8],[29,19,13],.51,s*24,0,-8);
                guard(trim,[1,s*(40-i*2),154+i*8],[30,19.8,2.14],.54,s*24,0,-8);
                guard(boot,[14,s*(39-i*2),158+i*8],[3.6,13,7.67],.41,s*24);
                for(let q=0;q<3;q++)guard(steel,[16,s*(36+q*3-i*2),157+q*1.3+i*8],[.85,1.8,5],.28,s*24);
            }
        }else if(role===3){
            guard(plate,[0,38*s,165],[22,14.4,22],.42,s*13);
            guard(boot,[9,38*s,165],[8.6,12,16],.28,s*13);
            lamp(arm,13.2,38*s,168,3.8,1.43,s<0);
            for(let i=0;i<3;i++)guard(badge,[14,38*s,160+i*1.44],[1,8,.62],.34,s*14);
        }else{
            guard(role===0?fabric:plate,[x-2,y,165],[7.3,1.43*x,1.6*x],.47,s*14,s*17,-9);
            guard(role===0?plate:trim,[x+1,y,166],[3,1.26*x,1.12*x],.44,s*14,s*17,-9);
            if(role===2)crossmark(arm,x+2.67,y,166,8.5,s*17);
            if(role===1)for(let k=0;k<2;k++)guard(badge,[x+2.5,y,165+k*3.1],[1.3,14,1.34],.21,s*28,s*17);
            if(role===0)for(let k=0;k<3;k++)guard(trim,[x+2.6,y+(k-1)*2*s,166],[.7,1.23,7-k],.21,-s*22,s*17);
        }
        const gy=girth*11;
        for(let i of [-1,1])tube(arm,steel,[x,y+i*4,170],[x+2.1,y+i*4,170],.78,.78,6);
        panel(arm+1,plate,[5,s*(36+girth*5),115],[10,8.7,18*girth],.48,-s*7,s*37);
        for(let i=0;i<3;i++)panel(arm+1,i===2?trim:boot,[9.1,s*(39+girth*5),111+i*3],[1.4,7,1.5],.36,s*13,s*37);
        panel(knee,plate,[gy,16*s,59],[6,gy*1.58,gy*1.8],.53);
        panel(knee,role===2?trim:boot,[gy+2,16*s,59],[4.3,gy*1.24,gy*1.39],.6);
        for(let i=0;i<2;i++)panel(knee,i?trim:steel,[gy+4.4,16*s,58+i*3],[1.1,gy*.88,1.57],.31,s*15);
        if(role>2){
            panel(knee,plate,[gy-1,s*16,38],[6,17,23],.47);
            panel(knee,trim,[gy+2,s*16,39],[1.5,4,17],.41);
        }
    }
    const model=structuredClone(doc);
    model.asset.generator='Frontier / '+name+' v2';
    model.nodes[0].name=model.meshes[0].name=name;
    model.accessors=[];model.bufferViews=[];
    const w=writer(model),primitive=model.meshes[0].primitives[0],A=primitive.attributes;
    model.skins[0].inverseBindMatrices=w.floats(19,16,i=>ibm.subarray(16*i,16*i+16),{},0);
    const n=V.length,P=V.map(v=>swap(scale(v.p,.01))),bounds={min:[1e4,1e4,1e4],max:[-1e4,-1e4,-1e4]};
    for(let i=0;i<n;i++){
        const v=V[i];assert(Math.abs(Math.hypot(...v.n)-1)<1e-4);
        assert(Math.abs(v.W.reduce((a,b)=>a+b)-1)<1e-5&&v.J.every(j=>j>=0&&j<19));
        for(let j=0;j<3;j++){
            const val=P[i][j];assert(Number.isFinite(val));
            bounds.min[j]=Math.min(bounds.min[j],val);bounds.max[j]=Math.max(bounds.max[j],val);
        }
    }
    assert(bounds.min[1]>-.03&&bounds.max[1]>2&&bounds.max[1]<2.31);
    assert(faces.every(i=>i>=0&&i<n)&&faces.length%3===0);
    A.POSITION=w.floats(n,3,i=>P[i],bounds);
    A.NORMAL=w.floats(n,3,i=>swap(V[i].n));
    A.TEXCOORD_0=w.floats(n,2,i=>V[i].uv);
    A.TEXCOORD_1=w.floats(n,2,i=>V[i].mask);
    A.WEIGHTS_0=w.floats(n,4,i=>V[i].W);
    A.JOINTS_0=w.add(Buffer.from(Uint16Array.from(V.flatMap(v=>v.J)).buffer),5123,'VEC4',n);
    primitive.indices=w.add(Buffer.from(Uint32Array.from(faces).buffer),5125,'SCALAR',faces.length,{},34963);
    fs.writeFileSync(path.join(dir,name+'.glb'),w.finish());
    console.log('PASS',name,n,'vertices',faces.length/3,'triangles',19,'joints',bounds.max[1].toFixed(2)+'m');
}
classes.forEach((_,i)=>build(i));
