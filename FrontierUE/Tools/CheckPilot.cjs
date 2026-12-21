// Test logs generated from a temporary instrumented copy of RedArsenal.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');

function read(file) {
    const log = fs.readFileSync(path.resolve(__dirname,'../Saved',file+'.log'),'utf8');
    assert.match(log,/Game class is 'BP_TestMode_C'/);
    assert.match(log,/PersistentLevel\.BP_Titan_C_\d+\.CharMoveComp.MaxWalkSpeed = 425\.0/);
    assert.match(log,/PersistentLevel\.BP_Titan_C_\d+\.TopView.FieldOfView = 91\.83/);
    assert.match(log,/PersistentLevel\..*BP_TitanStride_C_CAT_\d+.bHidden = False/);
    assert.doesNotMatch(log,/^(LogBlueprint|LogScript|LogClass|LogLinker|LogWorld|LogStreaming): Error:/m);
    const v = {LOC:[],CAM:[],DIR:[],legL:[],legR:[]};
    for (const [,kind,x,y,z] of log.matchAll(/FRTEST_(LOC|CAM|DIR|legL|legR) X=([-\d.]+) Y=([-\d.]+) Z=([-\d.]+)/g))
        v[kind].push({x:+x,y:+y,z:+z});
    assert(v.LOC.length>=120 && v.LOC.length === v.DIR.length && v.LOC.length === v.CAM.length);
    assert.equal(v.legL.length,v.legR.length);
    assert(v.legL.length>=120,'Missing animated legs');
    for(let i=0;i<v.legL.length;i++)
        assert(Math.abs(v.legL[i].z+v.legR[i].z)<0.02,'Legs should swing in opposite directions');
    return v;
}

const walk = read(process.argv[2]||'PilotWalk');
const jump = read(process.argv[3]||'PilotJump');
const distance = (a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
assert(distance(walk.LOC[0],{x:600,y:0})<1);
let travel=0, rotation=0, deviation=0;
for(let i=1;i<walk.LOC.length;++i) {
    const a=walk.DIR[i-1], b=walk.DIR[i];
    travel+=distance(walk.LOC[i],walk.LOC[i-1]);
    rotation+=Math.atan2(a.x*b.y-a.y*b.x,a.x*b.x+a.y*b.y)*180/Math.PI;
    const c=walk.CAM[i],p=walk.LOC[i];
    deviation=Math.max(deviation,Math.abs(distance(p,c)-800));
    assert(Math.abs(c.z-p.z-1302)<5);
    assert((p.x-c.x)*b.x+(p.y-c.y)*b.y > 770);
}
const seconds=walk.LOC.length/30;
assert(Math.abs(rotation/seconds-120)<3,'E rotation');
assert(travel/seconds > 320 && travel/seconds < 430,'W ground speed with turns');
assert(deviation < 18,'View offset');
const swing=walk.legL.map(p=>p.z);
assert(Math.max(...swing) > .41 && Math.min(...swing) < -.41, 'Walking stride too small');
assert(jump.legL.every(p=>Math.abs(p.z)<.02),'Stationary jump must not walk');
const firstArc = jump.LOC.slice(0,23);
const height=Math.max(...firstArc.map(p=>p.z))-firstArc[0].z;
assert(height>295 && height<304,'F jump');
assert(Math.abs(firstArc[21].z-firstArc[0].z)<3,'landing');
console.log(JSON.stringify({frames:walk.LOC.length+jump.LOC.length,walkCm:+travel.toFixed(1),turnDegrees:+rotation.toFixed(1),strideDegrees:+(Math.asin(Math.max(...swing))*180/Math.PI).toFixed(1),jumpCm:+height.toFixed(2),maximumViewOffsetErrorCm:+deviation.toFixed(2)}));
