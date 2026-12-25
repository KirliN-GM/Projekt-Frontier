// Run node --test Tools/FrontierRig.test.cjs. Requires a C++17 compiler.
// Check the frozen FGP1 archive and the complete live UE catalog separately.
// No Unity installation or exported GLBs are required.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { weapons, output } = require('./FrontierRig.cjs');
const campaign = require('../Content/FrontierData/Campaign.json');

const catalog = fs.readFileSync(output);
function parse(data) {
    assert.equal(data.subarray(0,4).toString('ascii'),'FGP1');
    assert.equal(data.readUInt32LE(4),weapons.length);
    let at=8;
    const all=new Map();
    for(let i=0;i<weapons.length;++i) {
        const name = data.toString('ascii',at,at+20).split('\0')[0];
        assert(!all.has(name));
        const count=data.readUInt16LE(at+20);
        const indices=data.readUInt16LE(at+22);
        const kind=data.readUInt16LE(at+24);
        assert(count>=3 && count<8192 && indices%3===0 && indices>0 && indices<49152);
        const span=[30,26,28].map(offset=>data.readUInt16LE(at+offset)/100);
        assert(span.every(n=>n>0));
        at+=32;
        const verts=data.subarray(at,at+16*count);
        at+=16*count;
        const faces=data.subarray(at,at+2*indices);
        at+=2*indices;
        for(let j=0;j<indices;j++) assert(faces.readUInt16LE(j*2)<count,name);
        all.set(name,{verts,faces,kind,span,count,indices});
    }
    assert.equal(at,data.length);
    return all;
}

test('all 33 original Unity profiles retain their distinct indexed geometry',()=>{
    const models=parse(catalog);
    assert.equal(models.size,33);
    const shapes=new Set();
    for (const w of weapons) {
        const m=models.get(w.id);
        assert.equal(m.kind,w.category);
        const coords=Array.from({length:m.count},(_,i)=>m.verts.subarray(i*16,i*16+6));
        shapes.add(Buffer.concat(coords).toString('base64'));
        assert(m.indices/3<5000);
    }
    assert.equal(shapes.size,models.size);
});

test('each archived barrel terminates at the grip-relative socket and has finite normals',()=>{
    for (const [,m] of parse(catalog)) {
        const end=[];
        let stock=0;
        for(let i=0;i<m.count;++i){
            const z=m.verts.readUInt16LE(i*16)/65535;
            stock=Math.max(z,stock);
            const N=[6,8,10].map(j=>m.verts.readInt16LE(i*16+j)/32767);
            assert(Math.abs(Math.hypot(...N)-1)<.001);
            if(z*m.span[0]<.0999) end.push(m.verts.readInt16LE(i*16+4)/32767);
        }
        assert(end.length>0);
        assert(Math.abs(Math.min(...end)+Math.max(...end))<.001);
        assert.equal(stock,1);
    }
});

test('archived first-person weapon profiles leave space around the reticle at every pitch',()=>{
    for (const [,m] of parse(catalog)) {
        const roles = ({0:[2],1:[1],2:[0],5:[4],7:[3]})[m.kind];
        for (const role of roles) {
            const heavy=role===4;
            const front=heavy ? (m.kind===7?71.9:36) : [76,53,36,56][role];
            const rear=heavy ? -20.5 : role===2 ? -12.5 : -19.1;
            const width=heavy ? 30 : role===3 ? 16.6 : 9.6;
            // The camera and grip share the same pitch, so clearance is measured
            // in camera space. Allow additional room for recoil and turn.
            for(let i=0;i<m.count;++i) {
                const x=front-m.verts.readUInt16LE(16*i)/65535*(front-rear);
                const y=m.verts.readInt16LE(16*i+2)/32767*width*.5;
                const z=m.verts.readInt16LE(16*i+4)/32767*Math.min(heavy?28:21.4,m.span[2]*(heavy?1.12:.91))+(heavy?-18:10.7);
                for(const deg of [-26,0,6]){
                    const t=deg*Math.PI/180;
                    const ahead=(heavy?50:41)+x*Math.cos(t)-z*Math.sin(t)-3;
                    const right=(heavy?45:21)+y-4;
                    assert(ahead>10 && right/Math.max(ahead+6,1)>.05);
                }
            }
        }
    }
});

test('reject truncated catalogs and invalid vertex indices',()=>{
    assert.throws(()=>parse(catalog.subarray(0,catalog.length-1)));
    const copy=Buffer.from(catalog);
    copy.writeUInt16LE(65535,copy.length-2);
    assert.throws(()=>parse(copy));
});

// Build the actual exporter instead of relying on a previously generated copy
// of Catalog.json. Verification runs in memory and never replaces an export.
function liveProfiles() {
    const root=path.resolve(__dirname,'..');
    const cwd=path.resolve(process.env.FRONTIER_TEST_OUTPUT || path.join(root,'Saved'));
    fs.mkdirSync(cwd,{recursive:true});
    const source=path.join(__dirname,'ExportArms.cpp');
    const base=path.join(cwd,'FrontierRigTest-'+process.pid);
    const windows=process.platform==='win32';
    const exe=windows?base+'.exe':base;
    try {
        if(windows) {
            const latest=(dir,valid=()=>true)=>path.join(dir,fs.readdirSync(dir)
                .filter(name=>/^\d+\.\d+/.test(name) && valid(name))
                .sort((a,b)=>a.localeCompare(b,'en',{numeric:true})).at(-1));
            const x86=process.env['ProgramFiles(x86)'];
            const kit=path.join(x86,'Windows Kits','10');
            const vc=process.env.VCToolsInstallDir || latest(path.join(execFileSync(
                path.join(x86,'Microsoft Visual Studio','Installer','vswhere.exe'),
                ['-latest','-products','*','-requires','Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                    '-property','installationPath'],{encoding:'utf8'}).trim(),'VC','Tools','MSVC'));
            const inc=latest(path.join(kit,'Include'),n=>fs.existsSync(path.join(kit,'Lib',n,'um','x64','kernel32.lib')));
            const lib=path.join(kit,'Lib',path.basename(inc));
            const env={...process.env,
                INCLUDE:[path.join(vc,'include'),...['ucrt','shared','um'].map(d=>path.join(inc,d))].join(';'),
                LIB:[path.join(vc,'lib','x64'),...['ucrt','um'].map(d=>path.join(lib,d,'x64'))].join(';')};
            execFileSync(path.join(vc,'bin','Hostx64','x64','cl.exe'),
                ['/nologo','/std:c++17','/W4','/WX','/permissive-','/EHsc','/utf-8','/O2',source,
                    '/Fo:'+base+'.obj','/Fe:'+exe],{cwd,env,stdio:'inherit'});
        } else {
            execFileSync(process.env.CXX || 'c++',
                ['-std=c++17','-Wall','-Wextra','-Werror','-O2',source,'-o',exe],{cwd,stdio:'inherit'});
        }
        return execFileSync(exe,['--verify-rig'],{cwd,encoding:'utf8'}).trim().split(/\r?\n/);
    } finally {
        fs.rmSync(exe,{force:true});
        if(windows) fs.rmSync(base+'.obj',{force:true});
    }
}

test('live UE catalog covers all six roles, every grade and both geometry detail levels',()=>{
    const kinds=[2,1,0,7,5,3];
    assert.equal(campaign.classes.length,kinds.length);
    const imported=new Map(campaign.weapons.map(w=>[w.id,w]));
    assert.equal(imported.size,campaign.weapons.length);
    const checked=new Map();
    for(const line of liveProfiles()) {
        const [id,...fields]=line.split(' ');
        assert.match(id,/^[a-zA-Z0-9_-]+$/);
        assert.equal(fields.length,5,line);
        const [kind,fresh,role,grade,detail]=fields.map(Number);
        assert(Number.isInteger(kind) && kind>=0 && kind<=8,line);
        assert.equal(role,kinds.indexOf(kind),id);
        assert.equal(fresh,Number(!imported.has(id)),id);
        if(!fresh) {
            assert.equal(imported.get(id).category,kind,id);
            assert.equal(imported.get(id).playable,role>=0,id);
        }
        if(!checked.has(id)) checked.set(id,{kind,role,fresh,samples:new Set()});
        const report=checked.get(id);
        assert.equal(report.kind,kind,id);
        assert(Number.isInteger(grade) && grade>=0 && grade<6 && (detail===0 || detail===1),line);
        const key=2*grade+detail;
        assert(!report.samples.has(key),line);
        report.samples.add(key);
    }
    for(const id of imported.keys()) assert(checked.has(id),id);
    for(const [id,report] of checked) assert.equal(report.samples.size,12,id);
    const active=[...checked].filter(([,r])=>r.role>=0);
    assert.equal(active.filter(([,r])=>!r.fresh).length,36);
    assert.equal(active.filter(([,r])=>r.fresh).length,24);
    assert.deepEqual(active.filter(([,r])=>r.role===5 && !r.fresh).map(([id])=>id).sort(),
        ['Basil','Cinder','Rook']);
    assert.equal(active.filter(([,r])=>r.role===5).length,7);
    assert.equal(checked.get(campaign.classes[5].weapon)?.role,5);
    for(const [role] of kinds.entries()) assert(active.some(([,r])=>r.role===role));
});
