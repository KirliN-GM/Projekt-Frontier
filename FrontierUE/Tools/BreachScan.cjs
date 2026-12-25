// Bind the approved full-resolution A-pose to Frontier's existing metric rig.
// Usage: node Tools/BreachScan.cjs source.glb. No third-party module required.
'use strict';
const fs=require('node:fs'),path=require('node:path'), assert=require('node:assert/strict');
const {writer}=require('./Meshes.cjs');
const dir=path.resolve(__dirname,'../Saved/Meshes/Rigged');
const source=fs.readFileSync(process.argv[2]);
assert(source.toString('ascii',0,4)==='glTF' && source.readUInt32LE(4)===2);
const size=source.readUInt32LE(12),doc=JSON.parse(source.subarray(20,20+size));
const bin=source.subarray(28+size);
function bytes(i){
    const v=doc.bufferViews[i],a=v.byteOffset||0;
    assert(!v.byteStride && a+v.byteLength<=bin.length);
    return bin.subarray(a,a+v.byteLength);
}
function get(i,type){
    const a=doc.accessors[i],b=bytes(a.bufferView);
    assert.equal(a.byteOffset||0,0);
    assert.equal(a.componentType,type==='indices'?5125:5126);
    return new (type==='indices'?Uint32Array:Float32Array)(b.buffer,b.byteOffset,b.byteLength/4);
}
const pr=doc.meshes[0].primitives[0], attr=pr.attributes;
const src=get(attr.POSITION),ns=get(attr.NORMAL),tex=get(attr.TEXCOORD_0),idx=get(pr.indices,'indices');
assert.equal(src.length,47628*3); assert.equal(idx.length,84804*3);
fs.mkdirSync(dir,{recursive:true});
for(const [i,name] of ['T_BreachPaint.jpg','T_BreachORM.jpg','T_BreachNormal.png'].entries()){
    assert.equal(doc.textures[i].source,i);
    fs.writeFileSync(path.join(dir,name),bytes(doc.images[i].bufferView));
}
const scale=(a,k)=>a.map(x=>x*k), plus=(a,b)=>a.map((x,i)=>x+b[i]), sub=(a,b)=>a.map((x,i)=>x-b[i]);
const norm=a=>Math.hypot(...a), unit=a=>scale(a,1/norm(a));
const cross=([x,y,z],[u,v,w])=>[y*w-z*v,z*u-x*w,x*v-y*u];
const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
const ramp=(a,b,t)=>{const u=Math.max(0,Math.min(1,(t-a)/(b-a)));return u*u*(3-2*u)};
const bones=[];
function bone(name,parent,pivot,target){
    bones.push({name,parent,pivot,target,orient:a=>a,warp:a=>a});
}
// Coordinates are in UE centimetres. X forward, Y character right, Z up.
bone('Pelvis',-1,[0,0,110],[0,0,112.65]);
bone('Spine',0,[0,0,128.7],[0,0,131.339322]);
bone('Head',1,[2.4,0,179.1],[2.4,0,175.139322]);
for(const s of [-1,1]){
    const j=bones.length,k=s<0?' 0':' 1';
    bone('Thigh'+k,0,[0,13.8*s,109],[0,13.8*s,111.65]);
    bone('Knee'+k,j,[3,18.1*s,69],[0,15.9844663*s,63.349024]);
    bone('Ankle'+k,j+1,[-3,22.8*s,19],[0,16.22718386*s,16.261647]);
    bone('Shoulder'+k,1,[-2,29*s,163],[0,30*s,166.039322]);
    bone('Elbow'+k,j+3,[0,45*s,135],[0,35.6*s,130.939322]);
    bone('Wrist'+k,j+4,[13.5,58*s,116],[0,37.2*s,99.739322]);
    bone('Coat'+k,0,[0,26*s,110],[-2,26*s,119.65]);
    bone('Hem'+k,j+6,[0,26*s,92],[-2,26.4*s,101.65]);
}
// Straighten the scan into the solver's rest axes. Stretch only along the bone.
// At each seam both adjacent transforms meet at the same anatomical landmark.
for(const i of [0,1,3,4,6,7,11,12,14,15]){
    const b=bones[i],next=bones[i+1],a=sub(next.pivot,b.pivot),t=sub(next.target,b.target);
    const from=unit(a),to=unit(t),v=cross(from,to),f=1/(1+dot(from,to)),r=norm(t)/norm(a);
    b.orient=p=>plus(plus(p,cross(v,p)),scale(cross(v,cross(v,p)),f));
    b.warp=p=>plus(b.orient(p),scale(to,dot(p,from)*(r-1)));
}
const vertices=[],map=new Map(),faces=[];
function vertex(i){
    if(map.has(i))return map.get(i);
    const x=src[3*i]*210,z=(src[3*i+1]+.5)*210,y=src[3*i+2]*210;
    const P=[x,y,z],N=[ns[3*i],ns[3*i+2],ns[3*i+1]];
    const a=Math.abs(y), base=y<0?3:11;
    const weights=[];
    function link(k,w){if(w>.00001)weights.push([k,w])}
    // At elbow height the elbow is outside the harness. A fixed lateral
    // threshold dragged the hip pouches up when the operator raised his gun.
    const gap=ramp(148,119,z);
    const arm=ramp(21.3+14*gap,29+15*gap,a)*ramp(105,112,z)*ramp(187,176,z);
    // Intersect the cuff with a plane normal to the forearm, so its opening
    // stays circular when the wrist rotates. The moving glove fills it.
    if(a>43 && z>87 && z<130 && dot(sub(P,bones[base+5].pivot),[.50,.49*y/a,-.71])>1.3) {
        map.set(i,-1);return -1
    }
    if(arm){
        const flex=ramp(-9,9,.29*x+.51*(a-45)-.81*(z-135));
        link(base+3,arm*(1-flex));link(base+4,arm*flex);
    }
    const leg=ramp(113,92,z)*ramp(1.5,10,a);
    const knee=ramp(75,60,z),toe=ramp(26,12,z);
    const neck=ramp(175,184,z)*ramp(19,13,a);
    const spine=ramp(112,132,z);
    if(leg){link(base,leg*(1-knee));link(base+1,leg*knee*(1-toe)); link(base+2,leg*toe)}
    const trunk=Math.max(0,1-leg-arm);
    link(0,trunk*(1-spine));link(1,trunk*spine*(1-neck));link(2,trunk*neck);
    weights.sort((a,b)=>b[1]-a[1]);weights.splice(4);
    assert(!(a<33 && z<126 && arm>0),'Belt must be independent of elbows');
    const total=weights.reduce((sum,w)=>sum+w[1],0);
    let pos=[0,0,0],normal=[0,0,0];
    for(const entry of weights){
        const b=bones[entry[0]],w=entry[1]/=total;
        const rel=sub(P,b.pivot);
        let q=b.warp(rel);
        if(b.name.startsWith('Ankle'))q[2]*=16.261647/19;
        pos=plus(pos,scale(plus(b.target,q),w));normal=plus(normal,scale(b.orient(N),w));
    }
    const xyz=([x,y,z])=>[x,z,y];
    assert(pos.every(Number.isFinite)&&norm(normal)>.05);
    const uv=[tex[i*2],tex[i*2+1]];
    const id=vertices.push({p:scale(xyz(pos),.01),n:xyz(unit(normal)),uv,weights})-1;
    map.set(i,id);return id;
}
for(let i=0;i<idx.length;i+=3){
    const t=[vertex(idx[i]),vertex(idx[i+1]),vertex(idx[i+2])];
    if(!t.includes(-1))faces.push(...t);
}
assert(faces.length/3>65000);
const name='Breacher',attributes={},prim={attributes,mode:4};
const model={asset:{version:'2.0',generator:'Frontier BreachScan 1'},scene:0,scenes:[{nodes:[0,1]}],nodes:[{name,mesh:0,skin:0}],meshes:[{name,primitives:[prim]}],accessors:[],bufferViews:[]};
const w=writer(model);
const metre=([x,y,z])=>[x*.01,z*.01,y*.01];
const joints=bones.map((b,i)=>{
    const parent=b.parent<0?[0,0,0]:bones[b.parent].target;
    if(b.parent>=0)(model.nodes[b.parent+1].children??=[]).push(i+1);
    model.nodes.push({name:b.name,translation:metre(sub(b.target,parent))});
    return i+1;
});
const inverseBindMatrices=w.floats(19,16,i=>[1,0,0,0,0,1,0,0,0,0,1,0,...metre(scale(bones[i].target,-1)),1],{},0);
model.skins=[{name:'FrontierRig',joints,skeleton:1,inverseBindMatrices}];
const n=vertices.length, bounds={min:[],max:[]};
for(let j=0;j<3;j++){
    const vals=vertices.map(v=>v.p[j]);
    bounds.min.push(Math.min(...vals));bounds.max.push(Math.max(...vals));
}
attributes.POSITION=w.floats(n,3,i=>vertices[i].p,bounds);
attributes.NORMAL=w.floats(n,3,i=>vertices[i].n);
attributes.TEXCOORD_0=w.floats(n,2,i=>vertices[i].uv);
const ids=Buffer.alloc(n*8);
attributes.WEIGHTS_0=w.floats(n,4,i=>{
    const v=[0,0,0,0];
    vertices[i].weights.forEach(([joint,weight],j)=>{ids.writeUInt16LE(joint,8*i+2*j);v[j]=weight});
    assert(Math.abs(v.reduce((a,b)=>a+b)-1)<1e-6);
    return v;
});
attributes.JOINTS_0=w.add(ids,5123,'VEC4',n);
prim.indices=w.add(Buffer.from(Uint32Array.from(faces).buffer),5125,'SCALAR',faces.length,{},34963);
fs.writeFileSync(path.join(dir,name+'.glb'),w.finish());
console.log('PASS',name,n,'vertices',faces.length/3,'triangles',bones.length,'joints',bounds);
