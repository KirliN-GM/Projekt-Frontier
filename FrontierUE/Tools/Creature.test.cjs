// Standalone release check. node Tools/Creature.test.cjs (no UE, Unity or npm packages).
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {load,pose,render,atlas,size,W,H}=require('./CreatureCards.cjs');
const models=load(); // validates all buffer extents, indices, bone IDs, scales and quaternions
const pixels=fs.readFileSync(atlas),expected=Buffer.alloc(W*H*4);
assert.equal(pixels.length,1536*1792*4);
const geometry=[],pictures=[];
let vertices=0,triangles=0,keys=0,bones=0,minCoverage=1,maxCoverage=0;
for(const m of models){
    const id=m.id;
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
    render(m,expected);
}
assert(pixels.equals(expected),'wrong BGRA layout, ordering, or outdated render');
console.log('PASS. '+geometry.length+' distinct meshes, '+vertices+' vertices, '+triangles+' triangles, '+bones+' bones, '+keys+' poses.');
console.log('PASS. '+pictures.length+' exact BGRA8 renders. Opaque coverage per card '+(minCoverage*100).toFixed(1)+'% to '+(maxCoverage*100).toFixed(1)+'%.');
