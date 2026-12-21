// node --test Tools/Meshes.test.cjs
'use strict';
const {test} = require('node:test');
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {models,readMesh,build} = require('./Meshes.cjs');

// Read the GLB by spec rather than relying on the exporter's internal slices.
function parse(buf) {
    assert.equal(buf.toString('ascii',0,4),'glTF');
    assert.equal(buf.readUInt32LE(4),2);
    assert.equal(buf.readUInt32LE(8),buf.length);
    assert.equal(buf.toString('ascii',16,20),'JSON');
    const end = 20 + buf.readUInt32LE(12);
    const doc = JSON.parse(buf.toString('utf8',20,end));
    assert.equal(doc.asset.version,'2.0');
    assert.equal(buf.toString('ascii',end+4,end+8),'BIN\0');
    const bin = buf.subarray(end+8);
    assert.equal(bin.length,doc.buffers[0].byteLength);
    assert.equal(bin.length,buf.readUInt32LE(end));
    assert.equal(end%4,0);
    const attrs = doc.accessors.map(acc=>{
        const v=doc.bufferViews[acc.bufferView];
        assert.equal(v.byteOffset%4,0);
        assert(v.byteOffset+v.byteLength<=bin.length);
        const cols={SCALAR:1,VEC2:2,VEC3:3,VEC4:4,MAT4:16}[acc.type];
        const kind={5121:Uint8Array,5123:Uint16Array,5125:Uint32Array,5126:Float32Array}[acc.componentType];
        assert.equal(cols*kind.BYTES_PER_ELEMENT*acc.count,v.byteLength);
        return new kind(bin.buffer,bin.byteOffset+v.byteOffset,cols*acc.count);
    });
    const prim = doc.meshes[0].primitives[0];
    assert.equal(prim.mode,4);
    return {doc,attrs,indices:attrs[prim.indices],attribute:key=>attrs[prim.attributes[key]]};
}

const expected = {
    Recon:[11076,18688],Assault:[52598,91392],Medic:[47736,82944],Technician:[50388,87552],
    Horizon:[1160,2240],Vektor:[848,1672],Mica:[976,1916],Atlas:[1464,2832],Cyclone:[2352,4552]
};
test('nine original meshes preserve Unity positions, UVs and index order with the handedness correction',()=>{
    assert.deepEqual(models.map(m=>m.id),Object.keys(expected));
    for (const model of models) {
        const src=readMesh(model);
        const out=build(model);
        const {doc,indices,attribute}=parse(out.bytes);
        assert.deepEqual([out.vertices,out.triangles],expected[model.id]);
        assert.equal(out.repaired,model.id==='Recon' ? 86 : 0);
        assert.equal(doc.meshes[0].extras.frontierTexture,model.texture);
        assert.equal(doc.skins,undefined);
        const positions=attribute('POSITION'), normals=attribute('NORMAL'), uv=attribute('TEXCOORD_0');
        const tangents=attribute('TANGENT');
        assert.equal(!!tangents,src.has(2));
        assert.equal(!!attribute('COLOR_0'),src.has(3));
        assert.equal(positions.length,src.n*3);
        assert.equal(normals.length,src.n*3);
        assert.equal(uv.length,src.n*2);
        for(let i=0;i<src.n;i++) {
            const [x,y,z]=src.values(0,i);
            const [u,v]=src.values(4,i);
            assert(positions[3*i]===z && positions[3*i+1]===y && positions[3*i+2]===x);
            assert(uv[2*i]===u && Math.abs(uv[2*i+1]-(1-v))<1e-7);
            assert(Math.abs(Math.hypot(normals[3*i],normals[3*i+1],normals[3*i+2])-1)<1e-5);
            if(tangents) {
                const [tx,ty,tz,w]=src.values(2,i);
                assert(tangents[4*i]===tz && tangents[4*i+1]===ty && tangents[4*i+2]===tx && tangents[4*i+3]===w);
            }
        }
        assert.equal(indices.length,src.total);
        for(let j=0;j<src.total;j+=3) {
            for(let k=0;k<3;k++) {
                assert(indices[j+k]===src.indices.readUIntLE(src.width*(j+[0,2,1][k]),src.width));
            }
        }
    }
});

test('each of the four original pilot rigs retains 19 joints, bind transforms and every skin influence',()=>{
    for (const model of models.slice(0,4)) {
        const src=readMesh(model);
        const {doc,attrs,attribute}=parse(build(model,true).bytes);
        const skin=doc.skins[doc.nodes[0].skin];
        assert.equal(skin.joints.length,19);
        assert.equal(doc.nodes[skin.skeleton].name,'Pelvis');
        const bind=attrs[skin.inverseBindMatrices], seen=new Set();
        function visit(id,parent) {
            assert(!seen.has(id));seen.add(id);
            const node=doc.nodes[id];
            const global=node.translation.map((v,k)=>v+parent[k]);
            const offset=skin.joints.indexOf(id)*16;
            for(let k=0;k<3;k++) assert(Math.abs(global[k]+bind[offset+12+k])<1e-6);
            for(let k=0;k<12;k++) assert.equal(bind[offset+k],Number(k%5===0));
            assert.equal(bind[offset+15],1);
            for(const child of node.children||[]) visit(child,global);
        }
        visit(skin.skeleton,[0,0,0]);
        assert.equal(seen.size,19);
        const joints=attribute('JOINTS_0'),weights=attribute('WEIGHTS_0');
        assert.equal(weights.length,src.n*4);
        for(let i=0;i<src.n;i++) {
            const expectedJoints=src.values(13,i),expectedWeights=src.values(12,i);
            let sum=0;
            for(let k=0;k<4;k++) {
                const j=4*i+k;
                assert(joints[j]===expectedJoints[k] && joints[j]<19);
                assert(weights[j]===expectedWeights[k] && weights[j]>=0);
                sum+=weights[j];
            }
            assert(Math.abs(sum-1)<1e-6);
        }
    }
});

test('native packages reference the correct model material and each of the five imported texture atlases',()=>{
    const root=path.resolve(__dirname,'../Content/Frontier');
    const load=name=>fs.readFileSync(path.join(root,name+'.uasset'));
    const textures=new Set();
    for(const model of models) {
        const key=model.texture==='Overview'?'Forge':model.id;
        const mesh=load('Originals/'+model.id);
        const mat=load('Originals/M_'+key);
        assert.equal(mesh.readUInt32LE(0),0x9e2a83c1);
        assert(mesh.includes('/Game/Frontier/Originals/M_'+key));
        assert(mat.includes('/Game/Frontier/Textures/'+model.texture));
        assert.equal(load('Textures/'+model.texture).readUInt32LE(0),0x9e2a83c1);
        textures.add(model.texture);
    }
    assert.equal(textures.size,5);
});

test('four native skinned pilots link to their matching skeleton, physics asset and textured skeletal material',()=>{
    const root=path.resolve(__dirname,'../Content/Frontier/Skinned');
    const load=name=>fs.readFileSync(path.join(root,name+'.uasset'));
    for (const {id,texture} of models.slice(0,4)) {
        const base=id+'/SkeletalMeshes/'+id;
        const mesh=load(base);
        assert.equal(mesh.readUInt32LE(0),0x9e2a83c1);
        for (const ref of [base+'_Skeleton',base+'_PhysicsAsset','Materials/M_SK_'+id]) {
            assert(mesh.includes('/Game/Frontier/Skinned/'+ref));
            assert.equal(load(ref).readUInt32LE(0),0x9e2a83c1);
        }
        assert(load('Materials/M_SK_'+id).includes('/Game/Frontier/Textures/'+texture));
        const skeleton=load(base+'_Skeleton');
        for (const bone of ['Pelvis','Spine','Head','Elbow-0','Elbow-1','Ankle-0','Ankle-1']) {
            assert(skeleton.includes(bone),id+' missing '+bone);
        }
    }
});
