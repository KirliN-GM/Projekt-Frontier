// node Tools/B7.cjs [seed] [solo pairs per map per role] [crew pairs per map per composition]
// Optional B7_LOADOUTS points to a new Frontier.Data.B7 export. The checked-in
// sheet is a reproducible snapshot and can be verified against a new UE run.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const root=path.resolve(__dirname,'..');
const read=name=>fs.readFileSync(path.join(root,'Content','FrontierData',name));
const campaign=JSON.parse(read('Campaign.json')), routes=read('ColonyRoutes.bin');
const exposed=process.argv.includes('--exposed'),legacy=process.argv.includes('--legacy-medic');
const flags=[...(exposed?['--exposed']:[]),...(legacy?['--legacy-medic']:[])];
const [seed=20261227,samples=1000,teams=Math.min(100,samples)]=process.argv.slice(2).filter(s=>!flags.includes(s)).map(Number);
assert(Number.isInteger(seed)&&seed>0&&seed<=0xffffffff);
assert(samples%4===0&&samples>0&&samples<=1000);
assert(teams%4===0&&teams>0&&teams<=samples);
assert.equal(campaign.classes.length,6);
assert.equal(routes.toString('ascii',0,4),'FCR5');
let pos=4;
const int=()=>routes.readInt32LE((pos+=4)-4),num=()=>routes.readFloatLE((pos+=4)-4);
function skip(size){assert(size>=0&&pos+size<=routes.length);pos+=size;}
const input=[[samples,teams,seed].join(' ')];
const sheet=fs.readFileSync(process.env.B7_LOADOUTS||path.join(__dirname,'B7Loadouts.csv'),'utf8').trim().split(/\r?\n/);
assert.equal(sheet.length,13);
const headings=sheet.shift().split(',');
const builds=sheet.map(row=>{
    const f=row.split(',');
    assert.equal(f.length,19);
    assert(f.every((v,i)=>i===4?/^[a-zA-Z0-9_-]+$/.test(v):v.length&&Number.isFinite(+v)));
    input.push(f.join(' '));
    return Object.fromEntries(headings.map((name,i)=>[name,i===4?f[i]:+f[i]]));
});
function send(...values){assert(values.every(Number.isFinite));input.push(values.join(' '));}
// This historical 1..15 comparison consumes the original file (1..16).
// IDs 17..21 use VoyageRoutes.bin and are covered in UE CampaignPressure.
for(const m of campaign.maps.filter(entry=>entry.id<=16)){
    const posts=[];
    if(m.id!==1){
        assert.equal(int(),m.id);assert.equal(int(),m.sectors);skip(4*int());
        const objectives=int();assert.equal(objectives,m.objectives.length);
        for(let i=0;i<objectives;i++){skip(12);skip(int());skip(int());skip(4);}
        skip(12*int());const count=int();assert(count>0 && count<=100);
        for(let i=0;i<count;i++){
            const x=num();skip(4);const z=num();
            const sector=m.id===2?(x<4400?0:x<9400?1:x<15500?2:x<20700?3:4):Math.floor(x/5000);
            assert(sector>=0 && sector<m.sectors-1);
            posts.push([sector,x,Number(z>220)]);
        }
    }
    if(m.id>15) continue;
    send(m.id,m.hp,m.armor,posts.length,m.objectives.length);
    send(...m.objectives.map(j=>j.seconds));
    posts.forEach(p=>send(...p));
}
assert.equal(pos,routes.length);
const out=path.join(process.env.FRONTIER_TEST_OUTPUT || path.join(root,'Saved'),'B7',seed+'-'+samples+'-'+teams+(exposed?'-exposed':'')+(legacy?'-legacy':''));
fs.mkdirSync(out,{recursive:true});
const src=path.join(__dirname,'B7.cpp'),win=process.platform==='win32';
const exe=path.join(out,win?'B7.exe':'B7');
if(win){
    const latest=dir=>path.join(dir,fs.readdirSync(dir).filter(n=>/^\d+\.\d+/.test(n)).sort((a,b)=>a.localeCompare(b,'en',{numeric:true})).at(-1));
    const kit=path.join(process.env['ProgramFiles(x86)'],'Windows Kits','10');
    const vc=process.env.VCToolsInstallDir||latest(path.join(process.env.ProgramFiles,'Microsoft Visual Studio','18','Community','VC','Tools','MSVC'));
    const inc=latest(path.join(kit,'Include')),lib=path.join(kit,'Lib',path.basename(inc));
    const tools=path.join(vc,'bin','Hostx64','x64');
    const env={...process.env,INCLUDE:[path.join(vc,'include'),...['ucrt','shared','um'].map(d=>path.join(inc,d))].join(';'),
        LIB:[path.join(vc,'lib','x64'),...['ucrt','um'].map(d=>path.join(lib,d,'x64'))].join(';')};
    execFileSync(path.join(tools,'cl.exe'),['/nologo','/std:c++17','/W4','/WX','/EHsc','/utf-8','/O2',src,'/Fe:'+exe],{cwd:out,env,stdio:'inherit'});
}else execFileSync(process.env.CXX||'c++',['-std=c++17','-Wall','-Wextra','-Werror','-O2',src,'-o',exe],{cwd:out,stdio:'inherit'});
const fields='mode sample map tier assist leader role won field boss shots hits small large bossKits kills jobs elapsed arena useful bossDmg healed overflow self given prevented hurt'.split(' ');
const range=execFileSync(exe,['--range'],{input:input.join('\n')+'\n',encoding:'utf8'}).trim().split(/\r?\n/).map(line=>line.split(',').map(Number));
const rangeRows=['# Zasięg i skuteczność broni w B7','',
    'Cel nieruchomy o promieniu 56 cm i wysokości 198 cm, bez pancerza i osłon. Każda komórka pokazuje średni DPS z 64 minutowych serii z przeładowaniem i błędem celowania. Wszystkie klasy korzystają z tych samych losowań umiejętności gracza. Bez mocy klasowych, leczenia, ruchu i czasu dojścia. Zero oznacza odległość poza zasięgiem. To pomiar modelu broni z wyposażeniem, nie prognoza wyniku misji.',
    '', 'Ziarno '+seed+'. Odtworzenie przez `node Tools/B7.cjs '+seed+' 4 4`.',''];
assert.equal(range.length,144);
for(const tier of [0,1]) for(const aim of [1,0]){
    rangeRows.push('## Poziom '+(tier?15:1)+' · '+(aim?'asysta':'ręczne Pro'),'',
        '| Klasa | 4 m | 9 m | 12 m | 20 m | 28 m | 40 m |','|---|---:|---:|---:|---:|---:|---:|');
    for(const [role,name] of ['Zwiadowca','Szturmowiec','Medyk','Technik','Tytan','Taran'].entries()){
        const row=range.filter(([t,a,r])=>t===tier&&a===aim&&r===role);
        assert.deepEqual(row.map(x=>x[3]),[4,9,12,20,28,40]);
        rangeRows.push('| '+name+' | '+row.map(x=>x[4].toFixed(1).replace('.',',')).join(' | ')+' |');
    }
    rangeRows.push('');
}
fs.writeFileSync(path.join(out,'B7-Zasieg.md'),rangeRows.join('\n'));
console.time('B7 native');
const result=execFileSync(exe,flags,{input:input.join('\n')+'\n',encoding:'utf8',maxBuffer:128*1024*1024});
console.timeEnd('B7 native');
fs.writeFileSync(path.join(out,'trials.csv'),fields.join(',')+'\n'+result);
const rows=result.trim().split(/\r?\n/);
assert.equal(rows.length,15*(samples*6*2+teams*4*2*3));
console.log(out,rows.length);
require('./B7Report.cjs')({out,seed,samples,teams,campaign,fields,rows,builds,exposed,legacy});
