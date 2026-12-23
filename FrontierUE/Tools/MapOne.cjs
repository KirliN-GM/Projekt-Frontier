'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const assets=process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname, '../../Project Frontier/Assets');
const source = path.join(assets,'Scenes/Mapa_2_Hangar.unity');
const files = fs.readFileSync(source,'utf8').replace(/\r/g,'').split(/^--- /m).slice(1);
const field = (x,k)=>x?.match(new RegExp('^ +'+k+': (.*)$','m'))?.[1];
const vec = (x,k)=>field(x,k)?.match(/[-+.\de]+/g).map(v=>Number(v)+0);
const ref = (x,k)=>field(x,k)?.match(/fileID: (-?\d+)/)?.[1];
const items = new Map(), parents = new Map();
for(const f of files) if(f.startsWith('!u!1 ')) items.set(f.match(/&(\d+)/)[1],{name:field(f,'m_Name'),layer:field(f,'m_Layer'),boxes:[]});
for(const f of files) {
    const id = ref(f,'m_GameObject');
    const o = items.get(id);
    if (!o) continue;
    if(f.startsWith('!u!4 ')){
        parents.set(f.match(/&(\d+)/)[1],o);
        Object.assign(o,{p:vec(f,'m_LocalPosition'),s:vec(f,'m_LocalScale'),q:vec(f,'m_LocalRotation'),parent:ref(f,'m_Father')});
    }
    if(f.startsWith('!u!33 ')) o.g=field(f,'m_Mesh').match(/guid: (\w+)/)?.[1];
    if(f.startsWith('!u!65 ')&&field(f,'m_Enabled')==='1')o.boxes.push([vec(f,'m_Center'),vec(f,'m_Size')]);
}
const meshes = new Map();
for(const sub of ['Hangar','Hangar/Breakables','Bridge']){
    for (const filename of fs.readdirSync(path.join(assets,sub)).filter(n=>n.endsWith('.asset'))){
        const src = sub+'/'+filename;
        const id = filename.slice(0,-6);
        const guid=fs.readFileSync(path.join(assets,src+'.meta'),'utf8').match(/guid: (\w+)/)[1];
        meshes.set(guid,{id,source:src});
    }
}
// Bake the actual dock meshes, including DockDoor's east aperture. Vertex colours
// in these Unity meshes are HDR floats, stored at half gain in the GLB channel.
function convert(model) {
    const data=fs.readFileSync(path.join(assets,model.source),'utf8');
    const buf=Buffer.from(field(data,'_typelessdata'),'hex');
    const ix=Buffer.from(field(data,'m_IndexBuffer'),'hex');
    const n=+field(data,'m_VertexCount');
    assert.equal(buf.length,n*48);
    assert.equal(field(data,'m_IndexFormat'),'0');
    assert.equal(ix.length,+field(data,'indexCount')*2);
    const v=Array.from({length:n},(_,i)=>Array.from({length:12},(_,k)=>buf.readFloatLE(i*48+k*4)));
    const indices=[];
    function fan(points) {
        for(let i=2;i<points.length;i++) indices.push(points[0],points[i],points[i-1]);
    }
    function split(points,axis,at,sign) {
        const keep=[],clip=[];
        let a=points.at(-1);
        for(const b of points){
            const da=(v[a][axis]-at)*sign,db=(v[b][axis]-at)*sign;
            if(da*db<0){
                const k=da/(da-db);
                const q=v[a].map((val,i)=>val+(v[b][i]-val)*k);
                q[axis]=at;
                keep.push(v.length);clip.push(v.length);v.push(q);
            }
            if(db<=0)keep.push(b);
            if(db>=0)clip.push(b);
            a=b;
        }
        fan(keep);
        return clip;
    }
    for(let i=0;i<ix.length;i+=6){
        let t=[0,2,4].map(k=>ix.readUInt16LE(i+k));
        if(model.id!=='Bulkheads'||t.every(id=>v[id][0]<=21.75)||t.every(id=>v[id][1]>=4.2)||
            t.every(id=>v[id][2]<=5.5)||t.every(id=>v[id][2]>=10.5))fan(t);
        else {
            for(const plane of [[0,21.75,1],[2,5.5,1],[2,10.5,-1],[1,4.2,-1]]) {
                t=split(t,...plane);
                if(t.length<3)break;
            }
        }
    }
    const name='SM_Dock_'+model.id;
    const min=[Infinity,Infinity,Infinity],max=min.map(x=>-x);
    const vert=Buffer.alloc(v.length*48);
    v.forEach(([x,y,z,nx,ny,nz,r,g,b,a,u,w],i)=>{
        const positions=[z,y,x];
        positions.forEach((f,j)=>{min[j]=Math.min(min[j],f);max[j]=Math.max(max[j],f)});
        const light=model.id==='Telemetry'||a<.8&&a>.3;
        const tint=[r,g,b].map(c=>Math.max(0,Math.min(1,c*.5)));
        [...positions,nz,ny,nx,...tint,light?1:0,u,1-w].forEach((f,j)=>vert.writeFloatLE(f,i*48+j*4));
    });
    const faces=Buffer.from(new Uint32Array(indices).buffer),size=vert.length+faces.length;
    const doc={asset:{version:'2.0'},scene:0,scenes:[{nodes:[0]}],nodes:[{name,mesh:0}],
        meshes:[{name,primitives:[{attributes:{POSITION:0,NORMAL:1,COLOR_0:2,TEXCOORD_0:3},indices:4,mode:4}]}],
        buffers:[{byteLength:size}],bufferViews:[
            {buffer:0,byteOffset:0,byteLength:vert.length,byteStride:48,target:34962},
            {buffer:0,byteOffset:vert.length,byteLength:faces.length,target:34963}],
        accessors:[...[0,12,24,40].map((offset,i)=>({bufferView:0,byteOffset:offset,componentType:5126,
            type:['VEC3','VEC3','VEC4','VEC2'][i],count:v.length,...(i===0?{min,max}:{})})),
            {bufferView:1,componentType:5125,type:'SCALAR',count:indices.length}]};
    let json=JSON.stringify(doc);
    json=json.padEnd(Math.ceil(json.length/4)*4,' ');
    const header=Buffer.from(new Uint32Array([0x46546c67,2,28+json.length+size,json.length,0x4e4f534a]).buffer);
    const binary=Buffer.from(new Uint32Array([size,0x004e4942]).buffer);
    const glb=Buffer.concat([header,Buffer.from(json),binary,vert,faces]);
    // UE removes collapsed triangles at cylindrical caps. Count the nonzero
    // faces in the actual float32 interchange stream, including clipped seams.
    let triangles=0;
    for(let i=0;i<indices.length;i+=3) {
        const [a,b,c]=indices.slice(i,i+3).map(id=>[0,4,8].map(k=>vert.readFloatLE(id*48+k)));
        const [u,w]=[b,c].map(q=>q.map((x,j)=>x-a[j]));
        if([0,1,2].some(j=>u[j]*w[(j+1)%3]!==w[j]*u[(j+1)%3]))triangles++;
    }
    return {glb,name,triangles};
}
function dock(){
    const boxes=[], originals=new Map();
    function part(kind,p,s,yaw=0,pitch=0,color='212F45',mesh) {
        boxes.push({room:1,kind,p,s,yaw,pitch,color,solid:kind==='hull',mesh});
    }
    const spawn=[...items.values()].find(o=>o.name==='Player').p;
    assert.deepEqual(spawn,[0,1,11]);
    for(const o of items.values()) {
        const model=meshes.get(o.g);
        if((!model || model.id==='OrbitalSky')&&!o.boxes.length) continue;
        const parent=parents.get(o.parent);
        if(parent) {
            assert.deepEqual(parent.p,[0,0,0]);
            assert.deepEqual(parent.q,[0,0,0,1]);
        }
        assert.equal(o.q[0],0);assert.equal(o.q[2],0);
        const yaw=360/Math.PI*Math.atan2(o.q[1],o.q[3]);
        if(model) {
            if(!originals.has(model.id))originals.set(model.id,convert(model));
            part('original',o.p,o.s,yaw,0,'FFFFFF',originals.get(model.id).name);
        }
        for(const [center,size] of o.boxes){
            const p=o.p.map((v,i)=>v+center[i]);
            if(o.name==='Side wall'&&p[0]>22){
                part('hull',[23.4,3,-15.25],[1.4,6,41.5]);
                part('hull',[23.4,3,23.25],[1.4,6,25.5]);
                part('hull',[23.4,5.1,8],[1.4,1.8,5]);
            } else part('hull',p,size,yaw);
        }
    }
    // CommandBridge.Surface and the gated branch in DockDoor.Open.
    part('hull',[0,.45,27.8],[12,.9,6]);
    for (const sign of [-1,1]) {
        part('hull',[sign*7.8,.38,27.8],[6,.14,Math.hypot(3.6,.9)],90,-sign*Math.atan(.25)*180/Math.PI);
        const z=8+sign*2.66;
        part('trim',[23.12,2.1,z],[2.22,4.2,.32],0,0,'68778E');
        part('trim',[21.98,2.1,z],[.08,4.2,.24],0,0,'314052');
        for(let j=0;j<5;j++)part('lamp',[21.92,.48+j*.8,z],[.055,.46,.105],0,0,'F1862B');
    }
    for(const [x,z,yaw] of [[1,19,180],[1,15.5,180],[1,12,180],[1,9.5,180],
        ...Array.from({length:7},(_,i)=>[3+i*3,8,90])]){
        for(const sign of [-1,1])for(let i=-1;i<=1;i++) {
            const a=yaw*Math.PI/180;
            part('lamp',[x+sign*.195*Math.cos(a)+i*.43*Math.sin(a),.018,
                z-sign*.195*Math.sin(a)+i*.43*Math.cos(a)],[.45,.012,.09],yaw+sign*32,0,'12C6B3');
        }
    }
    return {boxes,spawn,originals};
}

function main(check) {
    const {boxes,spawn,originals}=dock();
    const root=path.resolve(__dirname,'..'), out=path.join(root,'Saved/StageOne/Exchange');
    const target=path.join(root,'Content/FrontierData/MapOne.json');
    if(!check) fs.mkdirSync(out,{recursive:true});
    const models={};
    for (const {name,glb,triangles} of originals.values()) {
        models[name]={triangles,hash:require('node:crypto').createHash('sha256').update(glb).digest('hex')};
        if(!check)fs.writeFileSync(path.join(out,name+'.glb'),glb);
    }
    const mission=fs.readFileSync(path.join(assets,'Campaign/Hangar/ShipMission.cs'),'utf8');
    const centres=mission.match(/Centres = \{ ([\d, ]+) \}/)[1].split(',').map(Number);
    assert.deepEqual(centres,[0,0,60,104,152,211]);
    for (const b of require('./MapOneDecks.cjs')()) {
        const [x,y,z]=b.p;
        boxes.push({...b,p:[centres[b.room]-12+z,y,8-x],yaw:90+b.yaw});
    }
    for (const b of boxes) {
        assert(b.s.every(v=>Number.isFinite(v)&&v>0)&&b.p.every(Number.isFinite));
        assert(Number.isFinite(b.yaw)&&Number.isFinite(b.pitch));
        assert(/^[0-9A-F]{6}$/i.test(b.color));
    }
    const json=JSON.stringify({map:1,spawn,models,boxes},(_,x)=>typeof x==='number'?+x.toFixed(5):x)+'\n';
    if(check)assert(fs.readFileSync(target,'utf8').trim()===json.trim(),'Stale MapOne.json');
    else fs.writeFileSync(target,json);
    console.log('Frontier orbital dock',originals.size,'meshes,',boxes.length,'instances,',boxes.filter(b=>b.solid).length,'collision boxes');
}
if(require.main===module)main(process.argv.includes('--check'));
module.exports={dock};
