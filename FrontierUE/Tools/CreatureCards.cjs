// Render the exact runtime meshes into the bestiary atlas. BGRA8 sRGB, straight alpha.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const root=path.resolve(__dirname,'../Content/FrontierData/Fauna');
const atlas=path.join(root,'Guide.bin'),size=256,W=size*6,H=size*8;
const closePath=id=>path.join(root,String(id).padStart(2,'0')+'.bin');
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const add=(a,b)=>[a[0]+b[0],a[1]+b[1],a[2]+b[2]];
const mul=(a,s)=>[a[0]*s,a[1]*s,a[2]*s];
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const unit=a=>mul(a,1/(Math.sqrt(dot(a,a))||1));
function load(){
    const raw=fs.readFileSync(path.join(root,'Field.bin'));
    let off=0;
    const byte=()=>raw[off++],int=()=>raw.readInt32LE((off+=4)-4),float=()=>raw.readFloatLE((off+=4)-4);
    const v=()=>[float(),float(),float()];
    assert.equal(int(),0x31465243);
    assert.equal(int(),48);
    const models=Array.from({length:48},(_,id)=>{
        const start=off,n=int(),m=int(),b=int();
        assert(n>1000&&n<=65535&&m>=3000&&m%3===0&&b>1&&b<=32);
        const vertices=Array.from({length:n},()=>{
            const p=v(),normal=unit([byte()-127,byte()-127,byte()-127]),bone=byte(),rgb=[byte(),byte(),byte()],a=byte();
            assert(bone<b&&p.every(Number.isFinite));
            return {p,normal,bone,rgb,a};
        });
        const indices=Array.from({length:m},()=>raw.readUInt16LE((off+=2)-2));
        assert(indices.every(i=>i<n));
        const frames=Array.from({length:51},()=>Array.from({length:b},()=>{
            const t=v(),q=v(),w=float(),s=v();
            assert(t.every(Number.isFinite)&&Math.abs(dot(q,q)+w*w-1)<.001&&s.every(f=>f>0&&f<30));
            function rotate(u){return add(u,mul(cross(q,add(cross(q,u),mul(u,w))),2));}
            return {t,q,w,s,rotate};
        }));
        return {id,vertices,indices,frames,binary:raw.subarray(start,off)};
    });
    assert.equal(off,raw.length);
    return models;
}
function detail(model) {
    const raw=fs.readFileSync(closePath(model.id));
    const v=raw.readUInt32LE(0),n=raw.readUInt32LE(4);
    assert(v>0&&v<200000&&n>0&&n%3===0&&n<800000);
    assert.equal(raw.readUInt32LE(8),model.frames[0].length);
    assert.equal(raw.length,12+v*20+n*4);
    let off=12;
    const vertices=Array.from({length:v},()=>{
        const p=[raw.readFloatLE(off),raw.readFloatLE(off+4),raw.readFloatLE(off+8)],bone=raw[off+15];
        const normal=unit([raw[off+12]-127,raw[off+13]-127,raw[off+14]-127]);
        const rgb=[raw[off+16],raw[off+17],raw[off+18]],a=raw[off+19];
        off+=20;
        assert(bone<model.frames[0].length&&p.every(v=>Number.isFinite(v)&&Math.abs(v)<4096));
        return {p,normal,bone,rgb,a};
    });
    const indices=new Uint32Array(raw.buffer,raw.byteOffset+off,n);
    assert(indices.every(i=>i<v));
    return {...model,vertices,indices,binary:raw};
}
function pose(model,frame){
    return model.vertices.map(({p,normal,bone,rgb,a})=>{
        const {t,s,rotate}=model.frames[frame][bone];
        return {p:add(t,rotate(p.map((x,i)=>x*s[i]))),n:rotate(unit(normal.map((x,i)=>x/s[i]))),rgb,a};
    });
}

function render(model,pixels,{tile:size=256,width:stride=W,across=6,view=[1,.88,.36],samples:k=3}={}){
    const S=size*k,V=pose(model,0),I=model.indices;
    const eye=unit(view),right=unit(cross([0,0,1],eye)),up=cross(eye,right);
    const sun=unit([.72,-.34,.88]),edge=unit([-.75,.56,.52]),glint=unit(add(sun,eye));
    const coords=V.map(({p,n,rgb,a})=>{
        const diffuse=Math.max(0,dot(n,sun)),rim=Math.max(0,dot(n,edge));
        const spec=Math.pow(Math.max(0,dot(glint,n)),a<90?32:48)*(a<90?123:86);
        const edgeFade=Math.pow(1-Math.max(0,dot(n,eye)),3);
        const color=rgb.map((v,i)=>Math.min(255, v*(a>=204?1.33:.49+diffuse*.94)+spec+rim*[18,54,86][i]+edgeFade*[8,16,24][i]));
        return [dot(right,p),-dot(up,p),dot(eye,p),...color];
    });
    const mid=[];
    let scale=Infinity;
    for(let i=0;i<2;i++){
        const axis=coords.map(v=>v[i]),lo=Math.min(...axis),hi=Math.max(...axis);
        mid.push(.5*(lo+hi));scale=Math.min(scale,(S*.927)/(hi-lo));
    }
    for(const a of coords)for(let i=0;i<2;i++)a[i]=(a[i]-mid[i])*scale+S*.5;
    const depth=new Float32Array(S*S).fill(-Infinity),color=new Uint8ClampedArray(S*S*3);
    for(let i=0;i<I.length;i+=3){
        const A=coords[I[i]],B=coords[I[i+1]],C=coords[I[i+2]];
        const dx=B[0]-A[0],dy=B[1]-A[1],ex=C[0]-A[0],ey=C[1]-A[1],D=dx*ey-dy*ex;
        if(Math.abs(D)<.001)continue;
        const x0=Math.floor(Math.min(A[0],B[0],C[0])),x1=Math.ceil(Math.max(A[0],B[0],C[0]));
        const y0=Math.floor(Math.min(A[1],B[1],C[1])),y1=Math.ceil(Math.max(A[1],B[1],C[1]));
        for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){
            const u=((x-A[0])*ey-(y-A[1])*ex)/D,v=((y-A[1])*dx-(x-A[0])*dy)/D;
            if(u<0||v<0||u+v>1)continue;
            const at=y*S+x,z=(1-u-v)*A[2]+u*B[2]+v*C[2];
            if(z<depth[at])continue;
            depth[at]=z;
            for(let c=0;c<3;c++)color[at*3+c]=(1-u-v)*A[c+3]+u*B[c+3]+v*C[c+3];
        }
    }
    for(let y=0;y<size;y++)for(let x=0;x<size;x++){
        const i=((Math.floor(model.id/across)*size+y)*stride+(model.id%across)*size+x)*4;
        let r=0,g=0,b=0,a=0;
        for(let dy=0;dy<k;dy++)for(let dx=0;dx<k;dx++){
            const j=(y*k+dy)*S+x*k+dx;
            if(depth[j]===-Infinity)continue;
            // Screen-space contact shadows help the mouth and shoulder details
            // survive the final three-to-one downsample.
            let occlusion=0;
            for(const step of [4,4*S,7*S+7,7*S-7,18,18*S]){
                const delta=step===4||step===4*S?4:step===18||step===18*S?18:10;
                const z0=(depth[j+step]-depth[j])*scale;
                const z1=(depth[j-step]-depth[j])*scale;
                if(z0>delta*.42&&z0<delta*6)occlusion++;
                if(z1>delta*.42&&z1<delta*6)occlusion++;
            }
            const ao=1-.045*occlusion;
            a++;r+=color[j*3]*ao;g+=color[j*3+1]*ao;b+=color[j*3+2]*ao;
        }
        if(a){pixels[i]=b/a;pixels[i+1]=g/a;pixels[i+2]=r/a;pixels[i+3]=255*a/(k*k);}
    }
}
function bake(){
    const pixels=Buffer.alloc(W*H*4);
    for(const model of load())render(detail(model),pixels);
    fs.writeFileSync(atlas,pixels);
}
if(require.main===module)bake();
module.exports={load,detail,pose,render,bake,atlas,size,W,H};
