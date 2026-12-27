'use strict';
// node Tools/FaunaBake.cjs. Self-contained analytic modeling and card rasterization.
const fs=require('node:fs'),path=require('node:path');
const {Sculpt}=require('./FaunaSculpt.cjs');
const {beast,morphs}=require('./FaunaBeasts.cjs');
const cards=require('./CreatureCards.cjs');
const boss=id=>id>=26&&id<=41 || [2,10,11,20].includes(id);
function model(id) {
    const m=new Sculpt(id,boss(id));
    if(morphs[id])beast(m);
    else require('./FaunaMachines.cjs').machine(m);
    return m;
}
function bake() {
    const root=path.dirname(cards.atlas);
    fs.mkdirSync(root,{recursive:true});
    const header=Buffer.alloc(8);
    header.writeInt32LE(0x31465243,0);
    header.writeInt32LE(48,4);
    const field=[header];
    for(let id=0;id<48;id++){
        const s=model(id),low=s.mesh(false),hi=s.mesh(true);
        if(hi.triangles<(s.boss?120000:80000) || hi.buf.length>5000000)throw Error('mesh budget '+id);
        console.log(id,s.joints.length,low.triangles,hi.triangles,hi.vertices,hi.buf.length);
        field.push(low.buf);
        fs.writeFileSync(path.join(root,String(id).padStart(2,'0')+'.bin'),hi.buf);
    }
    fs.writeFileSync(path.join(root,'Field.bin'),Buffer.concat(field));
    cards.bake();
}
if(require.main===module)bake();
module.exports={model,boss,bake};
