// Static geometry interchange for the original Frontier Unity meshes. No dependencies.
// node Tools/Meshes.cjs [--check] [--rigged]
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');

const assets = process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname, '../../Project Frontier/Assets');
const output = path.resolve(__dirname, '../Saved/Meshes');
const models = [
    ['Recon', 'Scout', 'ScoutViews'],
    ['Assault', 'FrontierLobby/Resources', 'assault'],
    ['Medic', 'FrontierLobby/Resources', 'medic'],
    ['Technician', 'FrontierLobby/Resources', 'tech'],
    ...['Horizon', 'Vektor', 'Mica', 'Atlas', 'Cyclone'].map(id => [id, 'FrontierGear/Models', 'Overview'])
].map(([id, folder, texture]) => ({id, source: folder + '/' + id + '.asset', texture}));
const align = (n, amount) => Math.ceil(n / amount) * amount;
const swap = ([x,y,z]) => [z,y,x]; // Unity -> glTF. UE GLTFCore swaps Y and Z, yielding [z,x,y] in UE.
const cube = ['x', 'y', 'z'];

function field(text, key) {
    const m = text.match(new RegExp('^ +'+key+': +([^\\r\\n]+)', 'm'));
    assert(m, 'Missing ' + key);
    return m[1].trim();
}
function vector(line) {
    return cube.map(k => Number(line.match(new RegExp(k + ': ([^,}]+)'))[1]));
}
function bytes(text, key, size) {
    const s = field(text,key);
    assert.equal(s.length,size*2,'Invalid length for '+key);
    const data = Buffer.from(s,'hex');
    assert.equal(data.length,size,'Malformed hex data for '+key);
    return data;
}

function readMesh(model) {
    const text = fs.readFileSync(path.join(assets,model.source),'utf8').replace(/\r\n/g,'\n');
    assert(text.includes('\n--- !u!43 ') && text.includes('\nMesh:\n'), 'Expected a Unity Mesh');
    assert.equal(field(text,'serializedVersion'),'12');
    const header = text.slice(text.indexOf('  m_SubMeshes:'),text.indexOf('  m_Shapes:'));
    assert.equal(header.match(/indexCount:/g)?.length,1,'Expected one submesh');
    for (const key of ['firstByte','baseVertex','firstVertex','topology']) assert.equal(+field(header,key),0,key);
    const n = +field(text,'m_VertexCount'), total = +field(header,'indexCount');
    assert(n>0 && n===+field(header,'vertexCount') && total>0 && total%3===0);
    const indexFormat = +field(text,'m_IndexFormat');
    assert([0,1].includes(indexFormat));
    const width = indexFormat ? 4 : 2;
    const indices = bytes(text,'m_IndexBuffer',width*total);
    const data = bytes(text,'_typelessdata',+field(text,'m_DataSize'));
    const layout = text.slice(text.indexOf('    m_Channels:'),text.indexOf('    m_DataSize:'));
    const channels = [...layout.matchAll(/- stream: (\d+)\s+offset: (\d+)\s+format: (\d+)\s+dimension: (\d+)/g)]
        .map(m => ({stream:+m[1],offset:+m[2],format:+m[3],dim:+m[4]}));
    assert.equal(channels.length,14);
    const expected = new Map([[0,[0,3]],[1,[0,3]],[2,[0,4]],[3,[2,4]],[4,[0,2]],[12,[0,4]],[13,[10,4]]]);
    const strides = [], starts = [];
    channels.forEach(({stream,offset,format,dim},channel) => {
        if (!dim) return;
        assert.deepEqual([format,dim],expected.get(channel),'Unsupported vertex layout, channel '+channel);
        strides[stream] = Math.max(strides[stream] || 0,offset+dim*(format===2 ? 1 : 4));
    });
    let end = 0;
    for (const [i,stride] of strides.entries()) {
        starts[i] = align(end,16);
        end = starts[i]+stride*n;
    }
    assert.equal(end,data.length,'Vertex stream length mismatch');
    for (const channel of [0,1,4]) assert(channels[channel].dim);
    const has = ch => channels[ch].dim!==0;
    function values(ch,i) {
        const {stream,offset,format,dim} = channels[ch];
        const at = starts[stream]+strides[stream]*i+offset;
        const v = [];
        for (let j=0;j<dim;j++) {
            const x = format===2 ? data[at+j] : format===10 ? data.readUInt32LE(at+4*j) : data.readFloatLE(at+4*j);
            if (!Number.isFinite(x)) throw Error('Non-finite vertex in '+model.id);
            v.push(x);
        }
        return v;
    }
    const aabb = text.slice(text.indexOf('  m_LocalAABB:'));
    return {n,total,width,indices,values,has,text,center:vector(field(aabb,'m_Center')),extent:vector(field(aabb,'m_Extent'))};
}

// Recon has zero-length normals on collapsed caps. Use the normal on the same
// seam when possible and a unit fallback only for genuinely isolated corners.
function normals(mesh) {
    const list = [], empty = [];
    for (let i=0;i<mesh.n;i++) {
        const value = swap(mesh.values(1,i));
        const length = Math.hypot(...value);
        if (!length) empty.push(i);
        else assert(Math.abs(1-length)<1e-4);
        list.push(value);
    }
    if (empty.length) {
        const seam = i => mesh.values(0,i).map(x=>Math.round(x*1e5)).join(',');
        const lookup = new Map();
        for (let i=0;i<mesh.n;i++) if (list[i].some(Boolean)) lookup.set(seam(i),list[i]);
        for (const i of empty) list[i] = lookup.get(seam(i)) || [0,1,0];
    }
    return {list,repaired:empty.length};
}

function writer(doc) {
    const chunks = [];
    let offset = 0;
    function add(buffer,componentType,type,count,attrs={},target=34962) {
        const size = align(buffer.length,4);
        const view = {buffer:0,byteOffset:offset,byteLength:buffer.length};
        if (target) view.target = target;
        chunks.push(buffer,Buffer.alloc(size-buffer.length));
        offset += size;
        return doc.accessors.push({bufferView:doc.bufferViews.push(view)-1,componentType,type,count,...attrs})-1;
    }
    function floats(n,dim,get,attrs={},target=34962) {
        const b = Buffer.alloc(dim*4*n);
        for (let i=0;i<n;++i) {
            const v = get(i);
            for (let j=0;j<dim;++j) b.writeFloatLE(v[j],4*(i*dim+j));
        }
        return add(b,5126,dim===16 ? 'MAT4' : 'VEC'+dim,n,attrs,target);
    }
    function finish() {
        doc.buffers = [{byteLength:offset}];
        const json = Buffer.from(JSON.stringify(doc));
        const jsize = align(json.length,4);
        const h = Buffer.alloc(20), b = Buffer.alloc(8);
        h.write('glTF'); h.writeUInt32LE(2,4); h.writeUInt32LE(28+jsize+offset,8);
        h.writeUInt32LE(jsize,12); h.write('JSON',16);
        b.writeUInt32LE(offset); b.write('BIN\0',4);
        return Buffer.concat([h,json,Buffer.alloc(jsize-json.length,32),b,...chunks]);
    }
    return {add,floats,finish};
}

// Rotation and scale for the 19 FrontierRig bones are identity in the
// source. Reject later nontranslation layouts instead of corrupting the bind pose.
function rig() {
    const prefab = fs.readFileSync(path.join(assets,'FrontierLobby/Resources/FrontierRig.prefab'),'utf8').replace(/\r\n/g,'\n');
    const parts = prefab.split(/^--- /m).slice(1);
    const names = new Map(), transforms = new Map();
    const idOf = part => part.match(/&(\d+)/)[1];
    const ref = (part,key) => field(part,key).match(/fileID: (\d+)/)[1]; // IDs exceed Number.MAX_SAFE_INTEGER.
    for (const part of parts) {
        if (part.startsWith('!u!1 ')) names.set(idOf(part),field(part,'m_Name'));
        if (part.startsWith('!u!4 ')) transforms.set(idOf(part),part);
    }
    const skin = parts.find(part=>part.startsWith('!u!137 '));
    const list = skin.slice(skin.indexOf('  m_Bones:'),skin.indexOf('  m_BlendShapeWeights:'));
    const ids = [...list.matchAll(/fileID: (\d+)/g)].map(m=>m[1]);
    assert.equal(ids.length,19);
    assert.equal(new Set(ids).size,ids.length);
    assert.equal(ref(skin,'m_RootBone'),ids[0]);
    const nodes = ids.map((id,i)=>{
        const part = transforms.get(id);
        const name = names.get(ref(part,'m_GameObject'));
        assert(name);
        assert.equal(field(part,'m_LocalRotation'),'{x: 0, y: 0, z: 0, w: 1}');
        assert.deepEqual(vector(field(part,'m_LocalScale')),[1,1,1]);
        const parent = ids.indexOf(ref(part,'m_Father'));
        assert(i===0 ? parent===-1 : parent>=0 && parent<i);
        return {name,parent,local:swap(vector(field(part,'m_LocalPosition')))};
    });
    for (const b of nodes) {
        b.global = b.local.map((x,j)=>x+(b.parent<0 ? 0 : nodes[b.parent].global[j]));
    }
    return nodes;
}

function addSkin(mesh,doc,w,attributes) {
    const nodes = rig();
    const bind = mesh.text.slice(mesh.text.indexOf('  m_BindPose:'),mesh.text.indexOf('  m_BoneNameHashes:'));
    const mat = [...bind.matchAll(/e([0-3])([0-3]): ([^\n]+)/g)].map(([_,r,c,v],j)=>{
        assert(+r===Math.floor(j%16/4) && +c===j%4);
        if (+c!==3 || +r===3) assert.equal(+v, r===c ? 1 : 0);
        return +v;
    });
    assert.equal(mat.length,nodes.length*16);
    const inverseBindMatrices = w.floats(nodes.length,16,i=>{
        const translation = swap([3,7,11].map(k=>mat[16*i+k]));
        assert(translation.every((v,k)=>Math.abs(v+nodes[i].global[k])<1e-6),'Rig and bind pose differ at '+nodes[i].name);
        return [1,0,0,0, 0,1,0,0, 0,0,1,0, ...translation,1]; // column-major
    },{},0);
    const joints = nodes.map(({name,local},i)=>{
        const id = doc.nodes.push({name,translation:local})-1;
        if (i===0) doc.scenes[0].nodes.push(id);
        else (doc.nodes[1+nodes[i].parent].children??=[]).push(id);
        return id;
    });
    doc.nodes[0].skin = 0;
    doc.skins = [{name:'FrontierRig',joints,skeleton:joints[0],inverseBindMatrices}];
    assert(mesh.has(12) && mesh.has(13));
    const ids = Buffer.alloc(mesh.n*8);
    attributes.WEIGHTS_0 = w.floats(mesh.n,4,i=>{
        const weight = mesh.values(12,i), joint = mesh.values(13,i);
        assert(weight.every(v=>v>=0 && v<=1));
        assert(Math.abs(weight.reduce((a,b)=>a+b,0)-1)<1e-6);
        for (let j=0;j<4;j++) {
            assert(joint[j]<nodes.length);
            ids.writeUInt16LE(joint[j],i*8+j*2);
        }
        return weight;
    });
    attributes.JOINTS_0 = w.add(ids,5123,'VEC4',mesh.n);
}

function build(model,rigged=false) {
    const mesh = readMesh(model);
    const {n,total,width,indices,values,has} = mesh;
    const name = model.id;
    const attributes = {};
    const primitive = {attributes,mode:4};
    const doc = {asset:{version:'2.0',generator:'Frontier Unity mesh transfer'},
        scene:0,scenes:[{nodes:[0]}],nodes:[{name,mesh:0}],
        meshes:[{name,primitives:[primitive],extras:{frontierTexture:model.texture}}],
        accessors:[],bufferViews:[]};
    const w = writer(doc);
    const min=[Infinity,Infinity,Infinity], max=[-Infinity,-Infinity,-Infinity];
    attributes.POSITION = w.floats(n,3,i=>{
        const position=swap(values(0,i));
        for (let j=0;j<3;j++) {
            min[j]=Math.min(min[j],position[j]); max[j]=Math.max(max[j],position[j]);
        }
        return position;
    },{min,max});
    const center=swap(mesh.center), extent=swap(mesh.extent);
    for(let i=0;i<3;i++) {
        assert(Math.abs(center[i]-extent[i]-min[i])<1e-5,'Minimum bounds mismatch');
        assert(Math.abs(center[i]+extent[i]-max[i])<1e-5,'Maximum bounds mismatch');
    }
    const normal = normals(mesh);
    attributes.NORMAL = w.floats(n,3,i=>normal.list[i]);
    if (has(2)) attributes.TANGENT=w.floats(n,4,i=>{
        const t=values(2,i);
        assert(Math.abs(t[3])===1);
        // Both swapping X/Z and inverting V reverse handedness, retaining W.
        return [...swap(t),t[3]];
    });
    attributes.TEXCOORD_0=w.floats(n,2,i=>{
        const [u,v]=values(4,i);
        return [u,1-v];
    });
    if (has(3)) {
        const color=Buffer.alloc(4*n);
        for(let i=0;i<n;i++) color.set(values(3,i),4*i);
        attributes.COLOR_0=w.add(color,5121,'VEC4',n,{normalized:true});
    }
    // A single reflected axis pair requires reversing the triangle winding.
    const dest = Buffer.alloc(indices.length);
    for (let j=0;j<total;j++) {
        const id=indices.readUIntLE(width*j,width);
        assert(id<n,'Index outside vertex buffer');
        const out=j+(j%3===0 ? 0 : j%3===1 ? 1 : -1);
        dest.writeUIntLE(id,width*out,width);
    }
    primitive.indices = w.add(dest,width===2 ? 5123 : 5125,'SCALAR',total,{},34963);
    if (rigged) addSkin(mesh,doc,w,attributes);
    return {bytes:w.finish(),vertices:n,triangles:total/3,repaired:normal.repaired};
}

function main(args) {
    assert(args.every(a=>a==='--check'||a==='--rigged'),'Unexpected argument');
    const rigged=args.includes('--rigged'), check=args.includes('--check');
    const folder=rigged ? path.join(output,'Rigged') : output;
    if (!check) fs.mkdirSync(folder,{recursive:true});
    let vertices=0,triangles=0,repaired=0;
    for (const model of models) {
        if (rigged && model.source.startsWith('FrontierGear/')) continue;
        const result=build(model,rigged);
        const file=path.join(folder,model.id+'.glb');
        if (check) assert(fs.readFileSync(file).equals(result.bytes),'Stale '+file);
        else fs.writeFileSync(file,result.bytes);
        vertices+=result.vertices; triangles+=result.triangles; repaired+=result.repaired;
        console.log(model.id, result.vertices, 'vertices,',result.triangles,'triangles,', model.texture);
    }
    console.log(check?'Verified':'Exported',vertices,'vertices,',triangles,'triangles,',repaired,'zero normals repaired.');
}
module.exports={assets,output,models,readMesh,build,writer};
if(require.main===module) main(process.argv.slice(2));
