// node Tools/Sortie.test.cjs. No network, editor, save games or external dependencies.
// Stream live campaign fixtures to a C++ regression driver compiled under Saved.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {execFileSync,spawnSync}=require('node:child_process');
const root=path.resolve(__dirname,'..');
const read=n=>fs.readFileSync(path.join(root,'Content','FrontierData',n));
const campaign=JSON.parse(read('Campaign.json')),arsenal=JSON.parse(read('Arsenal.json'));
let bytes=read('ColonyRoutes.bin');
assert.equal(bytes.toString('ascii',0,4),'FCR5');
let at=4;
const int=()=>bytes.readInt32LE((at+=4)-4),real=()=>bytes.readFloatLE((at+=4)-4);
function label(){const len=int();assert(len>0&&len<512);at+=len;return bytes.toString('utf8',at-len,at)}
function point(){const p=[real()/100,real()/100,real()/100];assert(p.every(Number.isFinite));return p}
const data=[],mapRows=[];
function send(...values){assert(values.every(Number.isFinite));data.push(values.join(' '))}
const shotgun=require('./MigrateData.cjs').nativeBreach();
assert.equal(campaign.classes.length,6);assert.equal(campaign.maps.length,21);
for(const [i,c] of campaign.classes.entries()){
    const gun=i===5?shotgun:campaign.weapons.find(g=>g.id===(i===3?'Spectra':c.weapon));
    assert.equal(c.id,i);assert.equal(gun.category,[2,1,0,7,5,3][i]);assert(gun.playable);
    if(i===5){assert.equal(c.weapon,gun.id);assert.equal(c.rate,gun.rate);assert.equal(c.hit,gun.damage*c.classScale)}
    send(c.id,c.hit,c.rate,gun.capacity,gun.reload);
}
for(const [i,m] of campaign.maps.entries()){
    const id=i+1;assert.equal(m.id,id);assert.equal(m.sectorNames.length,m.sectors);
    let posts=[],gate=0,exit=0,boss=0,jobs=[];
    if(id===17){
        assert.equal(at,bytes.length);
        bytes=read('VoyageRoutes.bin');
        assert.equal(bytes.toString('ascii',0,4),'FCR5');
        at=4;
    }
    if(id===1){
        assert(JSON.parse(read('MapOne.json')).boxes.length>0);
        jobs.push([m.objectives[0].circuit,0,m.objectives[0].depth]);
    }else{
        assert.equal(int(),id);assert.equal(int(),m.sectors);
        const length=int();assert(length>0&&length<2000);at+=4*length;
        gate=id===2?207:50*(m.sectors-1);exit=id===2?251:gate+61;boss=id===2?239:gate+25;
        assert.equal(int(),m.objectives.length);
        for(const [j,obj] of m.objectives.entries()){
            const p=point(),pl=label(),en=label(),hold=real();
            assert.equal(pl,obj.namePL);assert.equal(en,obj.nameEN);
            assert.equal(obj.id,j);assert(Math.abs(obj.depth-p[0])<10&&hold>=0);
            jobs.push([obj.circuit,hold,p[0]]);
        }
        const side=int();assert(side>=2&&side<=4);
        for(let j=0;j<side;j++)point();
        const count=int();assert(count>0&&count<=100);
        for(let j=0;j<count;j++)posts.push(point());
        if(id===16){
            [gate,exit,boss]=[arsenal.gate[2],arsenal.exit[2],arsenal.boss[2]];
            assert.equal(arsenal.jobs.length,jobs.length);
            jobs=arsenal.jobs.map((obj,j)=>{
                assert.equal(obj.label,m.objectives[j].namePL);
                assert.equal(obj.circuit,m.objectives[j].circuit);
                return [obj.circuit,obj.hold,obj.p[2]];
            });
        }
        assert(exit<length/2);
    }
    mapRows[id]=data.length;
    send(id,m.sectors,m.bossId,m.hp,m.armor,m.killXP,gate,boss,exit,jobs.length,posts.length);
    jobs.forEach(row=>send(...row));posts.forEach(([x,y,z])=>send(x,z));
}
assert.equal(at,bytes.length);
const out=path.join(process.env.FRONTIER_TEST_OUTPUT || path.join(root,'Saved'),'SortieTest');fs.mkdirSync(out,{recursive:true});
const src=path.join(__dirname,'Sortie.test.cpp'),win=process.platform==='win32';
const exe=path.join(out,win?'Sortie.exe':'Sortie');
if(win){
    const latest=dir=>path.join(dir,fs.readdirSync(dir).filter(n=>/^\d+\.\d+/.test(n)).sort((a,b)=>a.localeCompare(b,'en',{numeric:true})).at(-1));
    const kit=path.join(process.env['ProgramFiles(x86)'],'Windows Kits','10');
    const vc=process.env.VCToolsInstallDir||latest(path.join(process.env.ProgramFiles,'Microsoft Visual Studio','18','Community','VC','Tools','MSVC'));
    const inc=latest(path.join(kit,'Include')),lib=path.join(kit,'Lib',path.basename(inc));
    const tools=path.join(vc,'bin','Hostx64','x64');
    const env={...process.env,INCLUDE:[path.join(vc,'include'),...['ucrt','shared','um'].map(d=>path.join(inc,d))].join(';'),
        LIB:[path.join(vc,'lib','x64'),...['ucrt','um'].map(d=>path.join(lib,d,'x64'))].join(';')};
    execFileSync(path.join(tools,'cl.exe'),['/nologo','/std:c++17','/W4','/WX','/EHsc','/utf-8',src,'/Fe:'+exe],{cwd:out,env,stdio:'inherit'});
}else execFileSync(process.env.CXX||'c++',['-std=c++17','-Wall','-Wextra','-Werror',src,'-o',exe],{cwd:out,stdio:'inherit'});
process.stdout.write(execFileSync(exe,[],{input:data.join('\n')+'\n',encoding:'utf8'}));

// Negative controls only mutate copies of stdin. A hard-coded success or a driver
// silently skipping later maps must be detected even when the real data is intact.
function reject(row,field,bad,diagnostic){
    const fixture=data.slice(),values=fixture[row].split(' ');
    values[field]=String(bad);fixture[row]=values.join(' ');
    const result=spawnSync(exe,[],{input:fixture.join('\n')+'\n',encoding:'utf8'});
    assert.equal(result.status,1);
    assert(result.stderr.includes(diagnostic),result.stderr);
}
reject(4,3,0,'k.capacity>0');                       // heavy: empty magazine
reject(5,4,0,'k.reload>0');                         // breacher: missing reload
reject(mapRows[1]+1,0,0,'Circuits');              // missing ship console
reject(mapRows[10]+1,2,900,'job==int');           // job beyond the closed gate
reject(mapRows[16],8,560,'m.spawn<m.exit');      // exit before the Commandant
reject(mapRows[17],2,-1,'m.boss==Finals');
reject(mapRows[21],8,560,'m.spawn<m.exit');
console.log('PASS 7 negative controls, no fixtures or player saves mutated.');
