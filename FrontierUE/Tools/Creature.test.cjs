// Standalone release check. node Tools/Creature.test.cjs (no UE, Unity or npm packages).
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {createHash}=require('node:crypto');
const {load,detail,pose,render,atlas,size,W,H}=require('./CreatureCards.cjs');
const models=load(); // validates all buffer extents, indices, bone IDs, scales and quaternions
const pixels=fs.readFileSync(atlas),expected=Buffer.alloc(W*H*4);
assert.equal(pixels.length,1536*2048*4);
assert.equal(models.length,48);
const campaign=require('../Content/FrontierData/Campaign.json');
const roster=fs.readFileSync(path.join(__dirname,'../Source/Frontier/FrontierGuide.inl'),'utf8').split(/\r?\n/).flatMap(s=>{
    const m=s.match(/^\s*\{TEXT\(("[^"]+")\),TEXT\(("[^"]+")\),/);
    return m?[{pl:JSON.parse(m[1]),en:JSON.parse(m[2])}]:[];
});
assert.equal(roster.length,48,'Run node Tools/Guide.cjs before the release check');
const manifest=[],unique=new Set();
const hover=new Set([1,9,13,18,21,29,35,39,46]);
let paintCount=0,maxExtentDelta=0,maxHighFloorError=0,totalParts=0;
const deep=process.argv.includes('--deep');
function countTints(m,rest,floor,height){
    const palette=new Set(),shaded=new Set();
    for(let i=0;i<rest.length;i++){
        const {n,p,rgb,a}=rest[i],glow=a>=204;
        const key=(m.vertices[i].bone<<24)|(glow<<31)|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];
        palette.add(key);
        if(!glow&&(p[2]-floor<height*.08||n[2]<-.35))shaded.add(key);
    }
    return palette.size+shaded.size;
}
// The sculptor emits closed parts with contiguous vertices in index order.
// Check winding on each part. Use the resulting spans to catch unanchored
// geometry and incorrect support planes throughout both animated LODs.
function partSpans({indices:I,vertices:V,id}){
    let start=0,end=-1,volume=0;
    const groups=[];
    function finish(){
        assert(volume>0,'inward or empty volume at '+id+' part '+groups.length);
        groups.push({start,end,min:[0,0,0],max:[0,0,0]});
        volume=0;start=end+1;
    }
    for(let i=0;i<I.length;i+=3){
        const a=I[i],b=I[i+1],c=I[i+2];
        if(a>end&&b>end&&c>end&&end!==-1)finish();
        end=Math.max(end,a,b,c);
        const A=V[a].p,B=V[b].p,C=V[c].p;
        volume+=A[0]*(B[1]*C[2]-B[2]*C[1])+A[1]*(B[2]*C[0]-B[0]*C[2])+A[2]*(B[0]*C[1]-B[1]*C[0]);
    }
    finish();
    totalParts+=groups.length;
    return groups;
}
function contacts(m,groups,index,level){
    const matrix=m.frames[index].map(({rotate,t})=>[rotate([1,0,0]),rotate([0,1,0]),rotate([0,0,1]),t]);
    let floor=Infinity;
    for(const g of groups){
        g.min.fill(Infinity);g.max.fill(-Infinity);
        for(let i=g.start;i<=g.end;i++){
            const {p,bone}=m.vertices[i],a=matrix[bone];
            for(let d=0;d<3;d++){
                const v=p[0]*a[0][d]+p[1]*a[1][d]+p[2]*a[2][d]+a[3][d];
                if(v<g.min[d])g.min[d]=v;
                if(v>g.max[d])g.max[d]=v;
            }
        }
        floor=Math.min(floor,g.min[2]);
    }
    const label='model '+m.id+' frame '+index+' LOD'+level;
    const connected=new Set([groups[0]]);
    for(const a of connected)for(const b of groups){
        if(!connected.has(b)&&a.min.every((v,j)=>v<=b.max[j]+.75&&b.min[j]<=a.max[j]+.75))connected.add(b);
    }
    assert.equal(connected.size,groups.length,'detached bounds '+label);
    if(index<50&&!hover.has(m.id)){
        if(!level)maxHighFloorError=Math.max(maxHighFloorError,Math.abs(floor));
        assert(Math.abs(floor)<(level?.01:4),'floor '+floor+' on '+label);
    }
    return floor;
}
function verifyGeometry({id,vertices:V,indices:I},level){
    const used=new Uint8Array(V.length),faces=new Set(),positions=Buffer.alloc(12*V.length);
    const joints=new Set(),exact=new Map(),positionIds=[];
    for(let i=0;i<V.length;i++){
        const {p,normal,bone}=V[i];
        assert(Math.abs(Math.hypot(...normal)-1)<1e-5,'normal '+id);
        for(let d=0;d<3;d++)positions.writeFloatLE(p[d],12*i+4*d);
        if(deep){
            const k=positions.toString('latin1',12*i,12*(i+1));
            if(!exact.has(k))exact.set(k,exact.size);
            positionIds.push(exact.get(k));
        }
        joints.add(bone);
    }
    const key=createHash('sha256').update(positions).digest('hex');
    assert(!unique.has(key),'identical 3D geometry '+id+' LOD'+level);
    unique.add(key);
    for(let i=0;i<I.length;i+=3){
        let a=I[i],b=I[i+1],c=I[i+2];
        used[a]=used[b]=used[c]=1;
        if(a>b)[a,b]=[b,a];
        if(b>c)[b,c]=[c,b];
        if(a>b)[a,b]=[b,a];
        const A=V[a].p,B=V[b].p,C=V[c].p;
        const x=B[0]-A[0],y=B[1]-A[1],z=B[2]-A[2],u=C[0]-A[0],v=C[1]-A[1],w=C[2]-A[2];
        assert((y*w-v*z)**2+(z*u-x*w)**2+(x*v-y*u)**2>1e-16,'collapsed triangle '+id+' LOD'+level+' #'+i/3);
        if(deep){
            a=positionIds[a];b=positionIds[b];c=positionIds[c];
            if(a>b)[a,b]=[b,a];
            if(b>c)[b,c]=[c,b];
            if(a>b)[a,b]=[b,a];
        }
        const face=(a*V.length+b)*V.length+c;
        assert(!faces.has(face),'reused triangle '+id+' #'+i/3);
        faces.add(face);
    }
    assert(used.every(Boolean),'unused vertices '+id);
    return joints;
}
const geometry=[],pictures=[];
let vertices=0,triangles=0,keys=0,bones=0,minCoverage=1,maxCoverage=0;
let totalHigh=0;
for(const m of models){
    const id=m.id;
    const high=detail(m);
    const boss=(id>=26&&id<=41)||campaign.enemies[id]?.rank===3;
    const n=high.indices.length/3;
    assert(n>=(boss?120000:80000),'LOD0 triangle floor '+id);
    assert(high.binary.length<5000000,'LOD0 file budget '+id);
    assert.deepEqual(verifyGeometry(m,1),verifyGeometry(high,0),'rig membership '+id);
    if(deep){
        const outer=partSpans(m),inner=partSpans(high);
        for(let i=0;i<51;i++){
            contacts(m,outer,i,1);
            contacts(high,inner,i,0);
        }
    }
    assert(m.indices.length<high.indices.length*.12,'LOD1 reduction '+id);
    totalHigh+=n;
    const mesh=m.binary.subarray(12,12+20*m.vertices.length+2*m.indices.length);
    assert(!geometry.some(other=>other.equals(mesh)),'duplicate mesh '+id);
    geometry.push(mesh);
    vertices+=m.vertices.length;
    triangles+=m.indices.length/3;
    keys+=m.frames.length;
    bones+=m.frames[0].length;
    assert.equal(m.frames.length,51);
    // Include both wraparound pairs. A nearly vertical segment used to flip
    // 169 degrees in one step when its reference axis changed mid-stride.
    for(let i=0;i<48;i++){
        const next=m.frames[i%24===23?i-23:i+1];
        m.frames[i].forEach((a,j)=>{
            const b=next[j];
            const dot=Math.abs(a.q.reduce((sum,v,k)=>sum+v*b.q[k],a.w*b.w));
            assert(dot>Math.cos(Math.PI/6),'rotation jump on rig '+id+' joint '+j+' frame '+i);
            assert(Math.hypot(...a.t.map((x,k)=>x-b.t[k]))<110,'discontinuous motion '+id);
        });
    }
    // Compare the actual vertex positions of a breathing, walking, warning,
    // release and death sample, not just the transforms of unused bones.
    const rest=pose(m,0);
    const top=Math.max(...rest.map(v=>v.p[2]));
    const floor=Math.min(0,...rest.map(v=>v.p[2]));
    assert(top-floor>10&&top-floor<1000,'bad vertical span '+id);
    const paints=countTints(m,rest,floor,top-floor);
    paintCount+=paints;
    const extent=v=>[0,1,2].map(d=>{
        const axis=v.map(({p})=>p[d]);
        return [Math.min(...axis),Math.max(...axis)].map(x=>Math.round(x*10)/10);
    });
    const hiBounds=extent(pose(high,0)),loBounds=extent(rest);
    for(let a=0;a<3;a++)for(let e=0;e<2;e++){
        const delta=Math.abs(hiBounds[a][e]-loBounds[a][e]);
        assert(delta<4,'LOD silhouette changes '+id);
        maxExtentDelta=Math.max(maxExtentDelta,delta);
    }
    manifest.push({id,...roster[id],boss,LOD0:n,LOD1:m.indices.length/3,rig:m.frames[0].length,boundsCm:hiBounds,fieldCm:loBounds,bytes:high.binary.length,paints});
    for(const i of [6,30,48,49,50]){
        const sample=pose(m,i);
        let moved=0;
        for(let v=0;v<sample.length;v++){
            const p=sample[v].p;
            assert(p.every(x=>Number.isFinite(x)&&Math.abs(x)<4096),'invalid animated vertex '+id);
            if(p.some((x,j)=>Math.abs(x-rest[v].p[j])>.04))moved++;
        }
        assert(moved>60,'no visible movement, rig '+id+' frame '+i);
    }
    const card=Buffer.alloc(size*size*4);
    let alpha=0,light=0,dark=0;
    for(let y=0;y<size;y++){
        const start=((Math.floor(id/6)*size+y)*W+(id%6)*size)*4;
        pixels.copy(card,y*size*4,start,start+size*4);
        for(let x=0;x<size;x++){
            const offset=start+4*x;
            const a=pixels[offset+3];
            if(x<4||x>=size-4||y<4||y>=size-4)assert.equal(a,0,'clipped atlas cell '+id);
            if(a>225){
                alpha++;
                const max=Math.max(pixels[offset],pixels[offset+1],pixels[offset+2]);
                if(max>=145)light++;
                if(max<=128)dark++;
            }
        }
    }
    const coverage=alpha/(size*size);
    assert(coverage>.065&&coverage<.8&&light>140&&dark>140,'invisible or blank card '+id);
    minCoverage=Math.min(minCoverage,coverage);maxCoverage=Math.max(maxCoverage,coverage);
    assert(!pictures.some(other=>other.equals(card)),'duplicate card '+id);
    pictures.push(card);
    render(high,expected);
}
assert(pixels.equals(expected),'wrong BGRA layout, ordering, or outdated render');
assert(paintCount<=vertices*.30,'EnemyBudget palette too large');
if(process.argv.includes('--report')){
    const target=path.resolve(__dirname,'../Saved/Fauna');
    fs.mkdirSync(target,{recursive:true});
    fs.writeFileSync(path.join(target,'manifest.json'),JSON.stringify(manifest,null,2)+'\n');
}
console.log('PASS. '+geometry.length+' distinct LOD0, '+totalHigh+' triangles. LOD1 '+vertices+' vertices, '+triangles+' triangles, '+bones+' bones, '+keys+' poses.');
console.log('PASS. LOD1 estimated paints '+paintCount+' ('+(paintCount/vertices*100).toFixed(2)+'%). Largest rest extent difference '+maxExtentDelta.toFixed(1)+' cm.');
if(deep)console.log('PASS. Positive volume of '+totalParts+' parts. Connected AABBs in '+keys*2+' poses. LOD0 max absolute floor offset '+maxHighFloorError.toFixed(2)+' cm.');
console.log('PASS. '+pictures.length+' exact BGRA8 renders. Opaque coverage per card '+(minCoverage*100).toFixed(1)+'% to '+(maxCoverage*100).toFixed(1)+'%.');
