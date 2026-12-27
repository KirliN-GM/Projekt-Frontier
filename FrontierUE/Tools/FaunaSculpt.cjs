'use strict';
// A single part hierarchy is tessellated twice. +X faces the player, +Z is up.
// Lengths in cm, rotations in degrees. No data or transforms from the Unity import.
const {hypot,abs,min,max,cos,sin,PI,floor,round,pow,sqrt}=Math;
const T=2*PI,rad=PI/180,unit=v=>mul(v,1/(hypot(...v)||1));
const add=(a,b)=>[a[0]+b[0],a[1]+b[1],a[2]+b[2]];
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]];
const mul=(a,b)=>[a[0]*b,a[1]*b,a[2]*b];
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const mix=(a,b,s)=>add(a,mul(sub(b,a),s)),Z=[0,0,1],O=[0,0,0],X=[1,0,0];
const rot=(q,v)=>{const a=cross(q,v);return add(v,mul(add(mul(a,q[3]),cross(q,a)),2))};
const quat=(r=0,p=0,y=0)=>{
    r*=rad/2;p*=rad/2;y*=rad/2;
    const a=cos(r),b=sin(r),c=cos(p),d=sin(p),e=cos(y),f=sin(y);
    return [b*c*e-a*d*f,a*d*e+b*c*f,a*c*f-b*d*e,a*c*e+b*d*f];
};
const combine=(q,u)=>{
    const v=add(add(mul(q,u[3]),mul(u,q[3])),cross(q,u));
    return [...v,q[3]*u[3]-dot(q,u)];
};
const tint=(c,f)=>c.map(x=>min(255,max(0,round(x*f))));
const rgb=h=>[h>>16,(h>>8)&255,h&255];
const metal=(h,a=70)=>[...rgb(h),a],flesh=(h,a=135)=>[...rgb(h),a],glow=h=>[...rgb(h),255];
const signed=(a,b)=>abs(a)<1e-10?0:a<0?-pow(-a,b):pow(a,b);
const normByte=v=>round(127+127*v);
// Soft shoulders and ridges use continuous implicit skin coordinates, including across the seam.
// The shader's extra tiled detail layer follows bind space rather than animation time.
function color(c,[x,y,z],normal,h,high,id){
    const glass=c[3]>=204;
    if(glass)return c;
    const skin=c[3]>=90;
    const vein=sin(.134*x+.071*y+sin(z*.201))*cos(.152*y-.094*z+sin(.22*x));
    const wear=sin(14.03*x-8.51*y+12.17*z+id)*cos(3.21*y+2.67*x-4.9*z);
    const under=normal[2]*.08+min(0,.007*(z-23));
    let f=skin? .985+vein*.17+h*.24+under : .978+vein*.062+under;
    if(high)f+=wear*(skin?.115:.067);
    else f=round(f*7)/7;
    // Brushed paint wears through first at exposed chamfers; faults are discontinuous.
    let bare=0;
    if(high&&!skin && c[3]>45){
        const edge=1-max(abs(normal[0]),abs(normal[1]),abs(normal[2]));
        bare=min(1,max(0,(wear+vein*.34+edge*2.15-.987)*2.1));
    }
    if(!high)return [c[0],c[1],c[2],c[3],f];
    const ch=(x,i)=>max(3,min(255,round(x*f+bare*([186,178,163][i]-x)*.74)));
    return [ch(c[0],0),ch(c[1],1),ch(c[2],2),c[3]];
}
// Bake soft crevice shadows directly into both vertex palettes. The occupancy
// volume is transient and has no texture or draw-call cost on the phone.
function occlusion(verts,normals,colors,high) {
    const edge=96,sz=edge*edge,pitch=high?4.7:6;
    const occupancy=new Uint8Array(edge*sz);
    const cell=([x,y,z])=>round(x/pitch)+48+(48+round(y/pitch))*edge+(24+round(z/pitch))*sz;
    for (const {p} of verts) occupancy[cell(p)]=1;
    const rays=[];
    for(let i=-1;i<=1;i++)for(let j=-1;j<=1;j++)for(let k=-1;k<=1;k++){
        if(!i&&!j&&!k)continue;
        const step=i+j*edge+k*sz;
        rays.push({dir:unit([i,j,k]),step,decay:.84**hypot(i,j,k)});
    }
    for(let i=0;i<verts.length;i++){
        const color=colors[i];
        if(color[3]>=204)continue;
        const origin=cell(verts[i].p),n=normals[i];
        let total=0,shadow=0;
        for(const {dir,step,decay} of rays){
            const w=dot(dir,n);
            if(w<.18)continue;
            total+=w;
            let strength=1;
            for(let d=(w>.54?1:2);d<7;d++){
                if(occupancy[origin+d*step]){shadow+=strength*w;break;}
                strength*=decay;
            }
        }
        const ao=1-.77*shadow/total;
        // Quantize the combined light, not the channels separately. This keeps
        // UE's shared per-joint hit-flash palette small at normal play distance.
        const light=high?ao:max(3,min(9,round(color.pop()*ao*7)))/7;
        for(let c=0;c<3;c++)color[c]=min(255,round(color[c]*light));
    }
}
class Sculpt{
    constructor(id,boss) {
        this.id=id;this.boss=boss;this.parts=[];this.joints=[];this.aux=false;this.flying=false;
    }
    // A detail is omitted from the mobile silhouette, never stretched over missing anatomy.
    fine(fn){const previous=this.aux;this.aux=true;fn();this.aux=previous}
    joint(parent,pivot,animate) {
        if(this.joints.length>=32)throw Error('joint count '+this.id);
        this.joints.push({parent,pivot,animate});return this.joints.length-1;
    }
    pose(frame){
        const theta=(frame%24)*T/24,s=sin(theta),b=sin(theta*2);
        const mode={s,b,theta,w:frame>=24&&frame<48?1:0,a:frame===48?1:0,k:frame===49?1:0,d:frame===50?1:0};
        const out=[];
        for(const {parent,pivot,animate} of this.joints){
            const [r,p,y,x=0,v=0,z=0]=animate(mode);
            let q=quat(r,p,y),t=add(sub(pivot,rot(q,pivot)),[x,v,z]);
            if(parent>=0){
                const old=out[parent];t=add(old.t,rot(old.q,t));q=combine(old.q,q);
            }
            out.push({q,t});
        }
        return out;
    }
    // Both LODs reference the same animation records. Author the support plane
    // against the field geometry once, so a change of LOD cannot reset a stride.
    // UE blends a separate fall trajectory and already clamps the ragdoll pose.
    ground(frame,verts){
        const pose=this.pose(frame);
        if(this.flying||frame===50)return pose;
        const zAxis=pose.map(({q,t})=>[2*(q[0]*q[2]-q[1]*q[3]),2*(q[1]*q[2]+q[0]*q[3]),1-2*(q[0]*q[0]+q[1]*q[1]),t[2]]);
        let floor=Infinity;
        for(const v of verts){
            const a=zAxis[v.bone];
            floor=min(floor,dot(v.p,a)+a[3]);
        }
        for(const j of pose)j.t[2]-=floor;
        return pose;
    }
    shape(bone,c,weight,aspect,count,sample,facets=false) {
        if(!this.joints[bone])throw Error('missing bone '+bone);
        if(!Array.isArray(c)||c.length!==4||!c.every(Number.isFinite))throw Error('missing surface '+this.id);
        this.parts.push({bone,c,weight,aspect,count,sample,facets,aux:this.aux});
    }
    // Superellipsoid with regional chitin scales, compression folds and ribbed edges.
    oval(bone,p,r,c,angles=O,exponent=1,texture=0){
        const [x,y,z]=r,q=quat(...angles),size=max(x,y,z),edge=exponent<.58;
        const weight=pow(x*y+x*z+y*z,.64)*(texture?1.26:1)*(edge?.74:1);
        const aspect=max(.85,min(3.5,(x+y)/z));
        const count=size<6?[5,3]:size<14?[6,4]:[8,5];
        this.shape(bone,c,weight,aspect,count,(u,v,high)=>{
            const a=T*u,b=PI*(v-.5),t=cos(b),sn=sin(b);
            let grain=0;
            if(texture && t>.001){
                const lu=16*pow(size/35,.35),lv=18*pow(size/35,.48);
                const bands=cos(b*lv+sin(a*4));
                // Interlocking elliptical scales and the raised seam on the spinal plates.
                const cells=cos(a*max(4,round(lu))+PI*(.5+.5*bands))*cos(b*lv);
                const wr=sin(4*a+sn*8)*cos(10*b+a*3);
                grain=(.42*wr+.23*sin(a*7+b*5)+(high?.49*cells:0))*t;
                if(texture===2)grain=(.62*bands+.26*cos(a*8)+.12*wr)*t;
                if(texture===3)grain=(.55*cos(5*a)+.45*bands)*t;
            }
            const f=1+grain*(texture===3?.098:.067);
            const ar=signed(t,exponent),br=signed(sn,exponent);
            return [add(p,rot(q,[x*ar*signed(cos(a),exponent)*f,y*ar*signed(sin(a),exponent)*f,z*br*f])),grain];
        },edge);
    }
    panel(j,p,r,c,angle=O){this.oval(j,p,r,c,angle,.34);}
    // Hermite sweep with parallel transport along the centerline. Rings at
    // either pole collapse to a single vertex so small teeth never contain sliver caps.
    strand(bone,pts,radii,c,mode='bone',ratio=1){
        let length=0;
        for(let i=1;i<pts.length;i++)length+=hypot(...sub(pts[i],pts[i-1]));
        const radius=max(...radii),n=pts.length-1,rod=mode==='rod'||mode==='oct';
        const facet=mode==='oct';
        const weight=pow(radius*length+radius*radius,.67)*(rod?.72:1);
        const aspect=max(.4,min(3.4,T*radius/(length+radius)));
        const hermite=(a,b,c,d,v)=>.5*(2*b+(-a+c)*v+(2*a-5*b+4*c-d)*v*v+(-a+3*b-3*c+d)*v*v*v);
        const evalP=v=>{
            v=max(0,min(1,v))*n;
            const i=min(floor(v),n-1),t=v-i,prev=max(0,i-1),next=min(i+2,n);
            const spline=arr=>hermite(arr[prev],arr[i],arr[i+1],arr[next],t);
            const p=n===1?mix(pts[0],pts[1],v):[0,1,2].map(k=>hermite(pts[prev][k],pts[i][k],pts[i+1][k],pts[next][k],t));
            return [p,max(.025,spline(radii))];
        };
        let row=-1,tu,tv,p,r,grain=0;
        const count=[radius<5?4:6,rod?3:(n+2)];
        const sample=(u,v,high,k,m)=>{
            if(k!==row) {
                const f=m<=2?.5:(k===0?0:k===m?1:(k-1)/(m-2));
                const dir=unit(sub(evalP(f+.002)[0],evalP(f-.002)[0]));
                tu=k===0?unit(cross(abs(dir[2])<.9?Z:X,dir)):unit(sub(tu,mul(dir,dot(tu,dir))));
                tv=cross(dir,tu);
                [p,r]=evalP(f);row=k;
                if(mode==='horn')grain=high?.045*cos(28*f)*sin(PI*f):0;
                if(mode==='bone')grain=.05*cos(2*T*f);
                if(mode==='cable')grain=high?.092*cos(T*9*f):0;
                if(k===0||k===m) r=0;
                else if(!rod){p=add(p,mul(dir,(.04*(1-f)-.04*f)*r));}
            }
            const a=T*u;
            const groove=(mode==='horn'||mode==='scythe')?.07*cos(5*a):0;
            const rise=1+grain+groove;
            return [add(p,add(mul(tu,r*rise*cos(a)),mul(tv,r*rise*ratio*sin(a)))),(grain+groove)*3];
        };
        this.shape(bone,c,weight,aspect,count,sample,facet);
    }
    rod(j,a,b,r,c,r2=r){this.strand(j,[a,b],[r,r2],c,'rod');}
    tooth(j,a,b,r,c,bend=O){this.strand(j,[a,add(mix(a,b,.55),bend),b],[r,.62*r,.14],c,'horn');}
    // Place a stack of flanged rings and a bright inset on an oriented socket.
    lamp(j,p,dir,r,c,cap,trim,ink){
        const f=t=>add(p,mul(dir,r*t));
        this.rod(j,f(-.36),f(.08),r,ink,.96*r);
        this.rod(j,f(.08),f(.26),r*.92,trim,r*.81);
        this.rod(j,f(.26),f(.32),r*.79,ink);
        this.rod(j,f(.32),f(.41),r*.62,c,r*.57);
        if(cap)this.oval(j,f(.43),[r*.36,r*.36,r*.36],cap);
    }
    // Approximate solid angle weighted tessellation. Always add a complete ring,
    // never individual triangles to top up a quota.
    mesh(high) {
        const parts=this.parts.filter(p=>high||!p.aux);
        const sum=parts.reduce((s,p)=>s+p.weight,0);
        const limits=(p,gain)=>{
            let [u,v]=p.count;
            if(high){
                const n=gain*p.weight/sum;
                u=max(u+1,round(sqrt(n*p.aspect*.5)));
                if(p.facets)u=max(8,4*round(u/4));
                v=max(v+1,round(n*.5/u)+1);
            }else if(p.facets){u=8;v=4;}
            return [u,v];
        };
        const target=this.boss?125000:84500;
        const estimate=g=>parts.reduce((s,p)=>{const [u,v]=limits(p,g);return s+2*u*(v-1)},0);
        let lo=0,hi=target*1.05;
        for(let i=0;i<15&&high;i++){
            const mid=(lo+hi)/2;
            if(estimate(mid)<target)lo=mid;else hi=mid;
        }
        const verts=[],indices=[],normals=[],colors=[];
        let at=0;
        const face=(a,b,c)=>{
            const n=cross(sub(verts[b].p,verts[a].p),sub(verts[c].p,verts[a].p));
            if(dot(n,n)<1e-14)throw Error('degenerate polygon for '+this.id+' part '+at);
            indices.push(a,b,c);
            for(const i of [a,b,c])normals[i]=add(normals[i],n);
        };
        for(const part of parts){
            const start=verts.length,[u,v]=limits(part,hi);
            let ring;
            for(let k=0;k<=v;k++){
                const next=[];
                for(let l=0;l<(k>0&&k<v?u:1);l++){
                    const [p,dye]=part.sample(l/u,k/v,high,k,v);
                    next.push(verts.length);
                    verts.push({p,bone:part.bone,dye});normals.push([0,0,0]);
                }
                if(k)for(let l=0;l<u;l++){
                    const a=ring[l%ring.length],b=ring[(l+1)%ring.length],c=next[l%next.length],d=next[(l+1)%next.length];
                    if(k>1)face(a,b,d);
                    if(k<v)face(a,d,c);
                }
                ring=next;
            }
            for(let i=start;i<verts.length;i++){
                const n=unit(normals[i]);
                if(dot(n,n)<.98)throw Error('invalid normal');
                const {p,dye}=verts[i];
                colors.push(color(part.c,p,n,dye,high,this.id));
                normals[i]=n;
            }
            at++;
        }
        occlusion(verts,normals,colors,high);
        const stride=high?4:2;
        if(!high&&verts.length>65535)throw Error('LOD exceeds 16-bit vertex limit');
        const buf=Buffer.alloc(12+verts.length*20+indices.length*stride+(high?0:this.joints.length*51*40));
        let o=0;
        const i32=n=>{buf.writeInt32LE(n,o);o+=4};
        const f=n=>{if(!Number.isFinite(n))throw Error('non-finite vertex or bone');buf.writeFloatLE(n,o);o+=4};
        i32(verts.length);i32(indices.length);i32(this.joints.length);
        for(let i=0;i<verts.length;i++){
            verts[i].p.forEach(f);
            for(const n of normals[i])buf[o++]=normByte(n);
            buf[o++]=verts[i].bone;
            for(const value of colors[i]){
                if(!Number.isInteger(value)||value<0||value>255)throw Error('bad surface channel '+this.id);
                buf[o++]=value;
            }
        }
        for(const index of indices){buf.writeUIntLE(index,o,stride);o+=stride;}
        if(!high)for(let i=0;i<51;i++)for(const joint of this.ground(i,verts)){joint.t.forEach(f);joint.q.forEach(f);f(1);f(1);f(1);}
        if(o!==buf.length)throw Error('serialization');
        return {buf,vertices:verts.length,triangles:indices.length/3,parts:parts.length};
    }
}
module.exports={Sculpt,add,mix,mul,sub,unit,cross,metal,flesh,glow,quat,rot,T,O,X,Z};
