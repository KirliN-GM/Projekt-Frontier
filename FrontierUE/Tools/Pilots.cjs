// Run node FrontierUE/Tools/Pilots.cjs [--check].
// Rigid visual proxies in a relaxed firing stance. Positions are metres from the
// soles in Unity axes (right, up, forward). Angles are UE degrees after ZXY remap.
// A cylinder's local Y is the long axis. All sizes are full lengths.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { createHash } = require('node:crypto');
const assets = process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname, '../../Project Frontier/Assets');
const data = path.resolve(__dirname, '../Content/FrontierData');
const output = path.join(data, 'Pilots.json');
const sides = [-1, 1];
const r = x => +x.toFixed(5);
const add = (a,b) => a.map((v,i)=>r(v+b[i]));
const sub = (a,b) => a.map((v,i)=>v-b[i]);
const mid = (a,b) => a.map((v,i)=>(v+b[i])/2);
const norm = v => Math.hypot(...v);
const deg = 180/Math.PI;
const color = (a,b,c) => Buffer.from([a,b,c].map(Number)).toString('hex').toUpperCase();
const read = f => fs.readFileSync(path.join(assets,f),'utf8').replace(/\r\n/g,'\n');
const scout = f => read('Campaign/Scout/'+f+'.cs');
const poses = ['Scout/Recon','FrontierLobby/Resources/Assault','FrontierLobby/Resources/Medic','FrontierLobby/Resources/Technician'];
const hashes = {};

// Unity serializes inverse bind matrices. The four suits share an upright rig
// with identity bind rotations and a pivot exactly one metre above the deck.
function rig(index) {
    const source = poses[index] + '.asset';
    const raw = read(source);
    const header = raw.slice(0, raw.indexOf('  m_IndexBuffer:'));
    hashes[source] = createHash('sha256').update(header).digest('hex');
    const bind = header.slice(header.indexOf('  m_BindPose:'),header.indexOf('  m_BoneNameHashes:'));
    const bones = bind.split('  - e00: ').slice(1).map(block=>{
        const m = [Number(block.split('\n')[0]), ...Array.from(block.matchAll(/e\d\d: (.+)/g),v=>Number(v[1]))];
        assert.equal(m.length,16);
        m.forEach((v,i)=>{ if (i%4!==3 || i===15) assert.equal(v, i%5===0?1:0, 'Review rotated bind pose in '+source); });
        return [-m[3],1-m[7],-m[11]].map(r);
    });
    const limits = Array.from(header.matchAll(/m_(Min|Max): \{x: ([^,]+), y: ([^,]+), z: ([^}]+)\}/g),m=>m.slice(2).map(Number));
    assert.equal(bones.length,19);
    assert.equal(limits.length,38);
    const span = i => sub(limits[i*2+1], limits[i*2]).map(r);
    return {bones,span};
}

function tables() {
    const src = {};
    for(const k of ['HeavyRig','HeavySuit','CycloneRig','ScoutEmitter','ScoutGear','ScoutMotion']) {
        src[k]=scout(k);
        hashes[k+'.cs'] = createHash('sha256').update(src[k]).digest('hex');
    }
    function palette(s) {
        return Object.fromEntries([...s.matchAll(/\b(\w+)\s*=\s*new(?: Color32)?\(\s*(\d+),\s*(\d+),\s*(\d+),\s*\d+\)/g)]
            .map(([_,key,...rgb])=>[key,color(...rgb)]));
    }
    const t = palette(src.HeavyRig);
    const gun = palette([src.CycloneRig, src.ScoutEmitter,src.ScoutGear].join('\n'));
    const muzzle = Object.fromEntries([...src.ScoutEmitter.slice(src.ScoutEmitter.indexOf('static float Muzzle')).split('};')[0]
        .matchAll(/(?:FrontierRole\.)?(\w+)=>([\d.]+)f/g)].map(m=>[m[1],+m[2]]));
    const axis = +src.CycloneRig.match(/const float Axis=([-\d.]+)f/)[1];
    const ports = key => src.ScoutGear.match(new RegExp(key+' = new Vector3\\(([^)]+)\\)'))[1].split(',').map(parseFloat);
    const ready = [...src.ScoutMotion.matchAll(/ready = new Vector3\(([\d.]+)f,\s*([-\d.]+)f\s*\+[^,]+,\s*([\d.]+)f/g)]
        .map(m=>m.slice(1).map(Number));
    assert.equal(ready.length,2,'Check weapon socket positions');
    assert.match(src.CycloneRig,/float x=-\.091f\*Mathf\.Sin\(a\), y=Axis\+\.091f\*Mathf\.Cos\(a\)/);
    const heavy = key => src.HeavyRig.match(new RegExp('rig\\.'+key+'(?:\\[i\\])?\\.localPosition = new Vector3\\(([^)]+)\\)'))[1]
        .split(',').map(s=>parseFloat(s.replace('s*','')));
    return {t,gun,muzzle,axis,ready,heavy,support:ports('SupportCenter'),yoke:ports('CycloneSupportCenter')};
}

// Individual palettes follow ScoutViews.png, assault.jpg, medic.jpg and tech.jpg.
// Plates and joint housings stay legible in Frontier's elevated camera.
const paint = [
    ['C6B9AB','443B36','81694E','EAA345','F7EEE0'],
    ['485461','22262D','AA9A76','FA3822','778693'],
    ['E7EAF1','262732','982434','FF4C25','B8BDCB'],
    ['898276','433F39','80573F','BFF5FF','C8C4B7']
];

function make(spec,skeleton,lut) {
    const {id,role,namePL,weapon}=spec;
    const breacher=id===5, heavy=id===4 || breacher, scout=id===0, medic=id===2, tech=id===3, assault=id===1;
    const {bones:b,span}=skeleton;
    const {t,gun:g,axis}=lut;
    const [shell,dark,web,light,trim] = heavy ? [t.Shirt,t.Joint,t.Belt,t.Light,t.Bone] : paint[id];
    const shoulder = heavy ? add(b[1],lut.heavy('arms')) : b[14];
    const thigh = heavy ? add(b[0],lut.heavy('thighs')) : b[11];
    const head = heavy ? add(b[1],lut.heavy('head')) : b[2];
    const hip=b[0], elbowY=heavy ? shoulder[1]+lut.heavy('elbows')[1] : b[15][1];
    const grip=breacher?[.12,1.46,.37]:add([0,shoulder[1],0],lut.ready[+heavy]);
    const front = breacher ? .5 : heavy ? .782 : (lut.muzzle[role] ?? lut.muzzle._);
    const muzzle=add(grip,[0,heavy && !breacher ? axis : .107,front]);
    const mirror = ([x,y,z])=>[-x,y,z];
    const pivots={body:hip,head,armL:mirror(shoulder),armR:shoulder,legL:mirror(thigh),legR:thigh,weapon:grip};
    if (heavy && !breacher) pivots.rotor=add(grip,[0,axis,.296]);
    const parts=[];
    let kind='body';
    function piece(shape,color,pos,size,yaw=0,pitch=0,roll=0) {
        assert.match(color,/^[A-F0-9]{6}$/);
        assert(pos.every(Number.isFinite) && size.every(x=>Number.isFinite(x) && x>0));
        parts.push({kind,shape,p:pos.map(r),s:size.map(r),yaw:r(yaw),pitch:r(pitch),roll:r(roll),color});
    }
    function box(c,p,s,...a) {piece('Cube',c,p,s,...a);}
    function oval(c,p,s,...a) {piece('Sphere',c,p,s,...a);}
    function tube(c,p,s,...a) {piece('Cylinder',c,p,s,...a);}
    // In UE the local up axis points along a cylinder. Aim the local Y axis
    // of an upright part from a to b (yaw about up, pitch about its right).
    function limb(c,a,b,width,extra=.02,shape='Cylinder') {
        const [x,y,z]=sub(b,a);
        piece(shape,c,mid(a,b),[width,norm(sub(b,a))+extra,width],
            Math.atan2(x,z)*deg,-Math.atan2(Math.hypot(x,z),y)*deg);
    }
    function longitudinal(c,p,length,diameter) {tube(c,p,[diameter,length,diameter],0,-90);}
    function lateral(c,p,length,diameter) {tube(c,p,[diameter,length,diameter],90,-90);}

    // Native UE class. Lightweight socket reference for the migration tooling.
    // The full articulated field and studio suit is authored in FrontierAvatarBreacher.h.
    if(breacher) {
        const plate='29484B', rubber='10161B', metal='39454C';
        oval(rubber,hip,[.52,.32,.34]);
        oval(metal,[0,1.454,0],[.55,.59,.39]);
        box(plate,[0,1.528,.167],[.45,.29,.066]);
        box(plate,[0,1.49,-.23],[.38,.46,.14]);
        for(let i=0;i<5;i++)tube('C22919',[-.19+.036*i,1.456+.01*i,.242],[.032,.105,.032]);
        kind='head';
        oval(metal,[0,1.904,0],[.32,.34,.34]);
        box(rubber,[0,1.895,.15],[.256,.167,.044]);
        box('FFAC26',[0,1.912,.181],[.237,.03,.023]);
        for(const s of sides) {
            kind=s<0?'legL':'legR';
            limb(rubber,pivots[kind],[s*.17,.14,0],.208);
            box(plate,[s*.17,.334,.084],[.154,.33,.083]);
            box(rubber,[s*.17,.047,.061],[.203,.094,.36]);
            kind=s<0?'armL':'armR';
            const elbow=[s*.339,1.33,.095], hand=s<0?[.098,1.488,.613]:grip;
            limb(rubber,pivots[kind],elbow,.206);
            limb(plate,elbow,hand,.17);
            oval(rubber,hand,[.14,.136,.14]);
            box(plate,[s*.354,1.654,0],[.284,.255,.324]);
            if(s<0) for(const y of [1.619,1.69])box('F5AE21',[-.352,y,.168],[.184,.032,.016],0,0,23);
        }
        kind='weapon';
        box(metal,add(grip,[0,.068,.04]),[.086,.126,.356]);
        longitudinal(rubber,add(grip,[0,.107,.33]),.34,.056);
        longitudinal(rubber,add(grip,[0,.056,.28]),.23,.038);
        return {id,namePL,weapon,pivots,muzzle,parts};
    }

    // Belt, abdominal layer, chest, collar. No geometry participates in gameplay collision.
    oval(heavy?t.Pants:dark,hip,heavy?[.51,.29,.34]:[.407,.30,.31]);
    tube(shell,[0,1.343,0],heavy?[.46,.40,.31]:[.362,.38,.28]);
    oval(shell,[0,1.536,0],heavy?[.67,.393,.388]:[span(1)[0],.384,.34]);
    tube(web,[0,1.191,0],heavy?[.50,.086,.36]:[.427,.088,.324]);
    box(heavy?t.Iron:trim,[0,1.19,.175],[.12,.071,.036]);
    box(heavy?t.Joint:dark,[0,1.19,.197],[.066,.038,.016]);
    tube(heavy?t.Skin:dark,[0,1.726,0],[.212,.177,.203]);
    if(heavy) {
        // HeavySuit.Torso: neck, single cross-strap and the asymmetric rear coupler.
        for (const q of sides) {
            box(t.Belt,[-.036,1.449,q*.183],[.073,.434,.038],0,q*15,-39);
            box(t.Iron,[.13,1.624,q*.196],[.098,.124,.044],0,0,-33);
            box(t.Copper,[.13,1.624,q*.224],[.068,.064,.02],0,0,-33);
            box(t.Joint,[.012,1.567,q*.206],[.103,.104,.04],0,0,45);
            box(t.Light,[.012,1.567,q*.231],[.066,.07,.015],0,0,45);
            box(t.Iron,[.012,1.567,q*.243],[.034,.036,.012],0,0,45);
        }
        box(t.Joint,[.135,1.42,-.151],[.128,.175,.1],-21,5,-8);
        for (const q of sides) box(t.Light,[.163+.021*q,1.42,-.214+.008*q],[.016,.111,.014],-21,5,-8);
        limb(t.Copper,[.14,1.521,-.192],[.315,1.62,-.09],.042);
        box(t.Sash,[.288,1.045,-.07],[.082,.334,.194],0,13,-8);
        box(t.Sash,[.311,.821,-.14],[.048,.221,.173],0,13,5);
    } else {
        const width=span(1)[0];
        box(scout?dark:shell,[0,1.503,.136],[width*.77,.228,.088]);
        box(scout?shell:dark,[0,1.525,.185],[width*.61,.145,.024]);
        box(light,[0,1.565,.203],[.098,.026,.014]);
        box(dark,[0,1.5,-.172],[.297,.333,.136]);
        box(shell,[0,1.501,-.236],[.247,.273,.056]);
        if (medic) {
            for(const z of [.213,-.271]) {
                box(web,[0,1.548,z],[.063,.181,.019]);
                box(web,[0,1.548,z],[.172,.057,.022]);
                box(light,[0,1.548,z+Math.sign(z)*.013],[.048,.041,.013]);
            }
            lateral(web,[0,1.196,-.195],.30,.135);
        } else if (tech) {
            for(let i=0;i<5;i++) box(i===1?light:trim,[0,1.355+i*.064,-.272],[.19-i*.014,.041,.034]);
            for(const side of sides) limb(web,[side*.084,1.312,.162],[side*.175,1.666,.126],.026);
        } else {
            for(let i=0;i<3;i++) box(i===0?light:dark,[0,1.463+i*.052,-.269],[.155,.021,.018]);
            if (assault) box(web,[0,1.021,.17],[.199,.168,.075]);
        }
    }

    kind='head';
    const face=(x,y,z)=>add(head,[x,y,z]);
    if (heavy) {
        // The default Titan has a cropped haircut, a beard and a temple implant.
        oval(t.Skin,face(0,.115,.013),[.224,.27,.273]);
        oval(t.Hair,face(0,.204,-.001),[.234,.106,.266]);
        oval(t.Hair,face(0,.017,.089),[.181,.091,.132]);
        oval(t.Skin,face(0,.083,.147),[.044,.063,.042]);
        box(t.Joint,face(.109,.13,.045),[.032,.073,.073],0,-18);
        lateral(t.Light,face(.13,.134,.047),.017,.041);
        box(t.Joint,face(0,.048,-.109),[.081,.102,.037]);
        box(t.Light,face(0,.048,-.132),[.052,.014,.013]);
        for (const q of sides) {
            box(q>0?t.Light:t.Hair,face(q*.043,.111,.139),[.04,.014,.014],q*16);
            oval(t.Skin,face(q*.109,.095,-.004),[.037,.076,.049]);
        }
    } else {
        const [w,h,d]=span(2);
        oval(shell,face(0,.157,-.006),[w,h*.982,d*.905]);
        oval(dark,face(0,.132,.093),[w*.81,.207,.193]);
        if (scout || tech) {
            oval(scout?light:'C48B4C',face(0,.166,.144),[w*.724,.127,.106]);
            if (scout) {
                longitudinal(dark,face(0,.062,.191),.092,.105);
                longitudinal(trim,face(0,.062,.238),.009,.069);
                for(const q of sides) oval(shell,face(q*.139,.117,.05),[.064,.231,.196],0,0,-q*8);
            } else {
                for (let i=-1;i<=1;i++) box(trim,face(.038*i,.06,.182),[.018,.091,.025],0,6,i*8);
            }
        } else {
            box(medic?web:trim,face(0,.247,.057),[.066,.126,.221],0,-13);
            box(medic?web:trim,face(0,.124,.181),[.061,.132,.032]);
            if (medic) box(light,face(0,.165,.204),[.065,.024,.015]);
            else for (const q of sides) box(light,face(.066*q,.161,.169),[.024,.049,.017],q*26,0,q*26);
        }
        for (const q of sides) {
            lateral(dark,face(.142*q,.117,0),.049,.104);
            lateral(trim,face(.169*q,.117,0),.012,.059);
        }
    }

    for(const q of sides) {
        const name = q<0?'L':'R';
        kind='body';
        box(heavy?t.Leather:web,[q*.118,1.176,-.165],[.145,.126,.088],-q*18);
        box(heavy?t.Iron:trim,[q*.121,1.185,-.218],[.044,.059,.02],-q*18);
        if (!heavy) {
            box(web,[q*.16,1.579,.112],[.061,.254,.067],q*22,0,q*15);
            box(web,[q*.192,1.197,.079],[.102,.14,.123],q*18);
            if (assault || scout) box(web,[q*.091,1.21,.167],[.094,.137,.086]);
            if (scout) box(shell,[q*.187,.881,-.009],[.117,.636,.314],0,-6,q*8);
            if (assault) box(shell,[q*.196,1.054,.024],[.116,.249,.259],0,-4,q*15);
        }

        kind='leg'+name;
        const knee=[q*(heavy?.16:b[12][0]),b[12][1],.035];
        const ankle=[q*(heavy?.17:b[13][0]),b[13][1],0];
        const width=heavy?.267:span(11)[0]*.936, shin=heavy?.214:span(12)[0];
        limb(heavy?t.Pants:dark,pivots[kind],knee,width,.092,'Sphere');
        limb(heavy?t.Fabric:dark,knee,ankle,shin,.07);
        if (heavy || medic || tech)
            box(heavy?t.Fabric:shell,[q*(thigh[0]+width*.488),.906,.013],[.087,.255,.201],0,0,q*6);
        box(scout?web:trim,[knee[0],.645,.135],[width*.72,.169,.069]);
        box(heavy?t.Bone:shell,[ankle[0],.386,.114],[shin*.75,.245,.056],0,-4);
        box(heavy?t.Amber:light,[ankle[0],.385,.145],[.023,.102,.017],0,-4);
        if (tech) lateral(trim,[q*.23,.627,.027],.064,.138);
        if (assault) for (const sign of sides) box(light,[knee[0]+.022*sign,.648,.173],[.022,.071,.016],0,0,sign*38);
        const boot=heavy?[.232,.363]:[span(13)[0],span(13)[2]];
        box(heavy?t.Rubber:dark,[ankle[0],.03,.066],[boot[0],.06,boot[1]]);
        box(heavy?t.Belt:shell,[ankle[0],.116,.04],[boot[0]*.94,.137,boot[1]*.824]);
        box(heavy?t.Iron:trim,[ankle[0],.101,.184],[boot[0]*.94,.083,.111]);
        box(heavy?t.Amber:web,[ankle[0],.102,-.111],[.099,.02,.026]);

        kind='arm'+name;
        const metal=heavy && q>0;
        const hand=q>0 ? grip : add(grip,heavy ? lut.yoke : lut.support);
        const shoulderP=pivots[kind];
        const elbow=[q*(heavy?(metal?.464:.281):.26),elbowY+(q<0?.069:0),q<0?.228:.125];
        const sleeve=heavy ? metal?t.Iron:t.Skin : dark;
        const upper=heavy?.242:span(14)[0]*.75;
        const lower=heavy?.18:span(15)[0]*.847;
        limb(sleeve,shoulderP,elbow,upper,.114,'Sphere');
        limb(sleeve,elbow,hand,lower,.038);
        oval(sleeve,elbow,[lower*1.08,lower*1.09,lower*1.06]);
        oval(dark,hand,[.137,.144,.139]);
        if (heavy) {
            if (metal) {
                oval(t.Amber,add(shoulderP,[.022,0,0]),[.382,.318,.386]);
                tube(t.Light,add(shoulderP,[.02,-.087,0]),[.367,.023,.37]);
                box(t.Iron,add(shoulderP,[.026,.144,0]),[.111,.036,.16]);
                for(let j=-1;j<=1;j++) box(t.Ivory,add(shoulderP,[.202,.017,.05*j]),[.033,.125,.024],0,-34,6);
                lateral(t.Joint,elbow,.228,.226);
                lateral(t.Light,add(elbow,[.118,0,0]),.038,.144);
                lateral(t.Copper,add(elbow,[.14,0,0]),.019,.087);
                limb(t.Bone,add(elbow,[0,.016,.03]),add(hand,[0,.016,-.046]),.198,0);
                lateral(t.Light,add(hand,[.048,0,0]),.083,.116);
            } else {
                oval(t.Skin,add(shoulderP,[-.029,0,0]),[.306,.284,.318]);
                oval(t.Skin,mid(shoulderP,elbow),[.245,.32,.249]);
                limb(t.Copper,mid(mid(elbow,hand),hand),hand,.181,-.012);
            }
        } else {
            oval(medic?web:shell,add(shoulderP,[q*.037,0,0]),[upper*1.32,.206,.24]);
            box(shell,add(shoulderP,[q*.077,.026,0]),[.136,.129,.229],0,0,-q*14);
            lateral(tech?trim:light,add(shoulderP,[q*.149,.012,.008]),.014,tech?.126:.069);
            limb(trim,mid(elbow,hand),hand,lower*1.035,-.028);
            if (tech) lateral(trim,add(elbow,[q*.063,0,0]),.036,.123);
        }
    }

    kind='weapon';
    const at=(x,y,z)=>add(grip,[x,y,z]);
    const barrel=(start,end,diam,c,x=0,y=heavy?axis:.107)=>
        longitudinal(c,at(x,y,(start+end)/2),end-start,diam);
    if(heavy) {
        // CycloneRig.BuildHousing and BuildWheel. Separate the rotating cluster
        // from the rigid six-port ceramic housing and its lateral carry handle.
        barrel(-.201,.293,.276,g.Gunmetal);
        box(g.Graphite,at(0,0,0),[.192,.048,.056]);
        limb(g.Alloy,add(grip,lut.yoke),at(-.079,.024,.044),.052);
        box(g.Ceramic,add(grip,lut.yoke),[.201,.054,.047]);
        for (const q of sides) {
            box(g.Ceramic,at(q*.118,axis,-.059),[.096,.222,.21]);
            box(g.Ceramic,at(q*.12,axis,.157),[.099,.246,.191]);
            box(g.Oxide,at(q*.156,axis,.126),[.054,.176,.052]);
            box(g.Gauge,at(q*.169,axis,.036),[.022,.19,.016]);
            box(g.Oxide,at(q*.114,-.065,.146),[.073,.024,.076]);
        }
        barrel(.258,.314,.322,g.Graphite);
        kind='rotor';
        barrel(.297,.746,.104,g.Gunmetal);
        barrel(.515,.574,.29,g.Graphite);
        barrel(.551,.565,.298,g.CeramicEdge);
        barrel(.703,.733,.272,g.Recess);
        for(let i=0;i<6;i++) {
            const a=i*Math.PI/3, x=-.091*Math.sin(a), y=axis+.091*Math.cos(a);
            barrel(.296,.748,.082,g.Gunmetal,x,y);
            barrel(.392,.462,.09,i?g.Alloy:g.Oxide,x,y);
            barrel(.727,.776,.09,g.CeramicEdge,x,y);
            barrel(.776,.781,.066,g.Recess,x,y);
            barrel(.781,front,.045,g.Gauge,x,y);
        }
    } else {
        box(g.Graphite,grip,[.048,.151,.054]);
        box(g.slate,at(0,.098,.067),[.094,.12,.43]);
        box(g.ivory,at(0,.142,.077),[.101,.045,.367]);
        box(g.Gunmetal,at(0,.114,-.139),[.073,.118,.123]);
        box(g.Recess,at(0,-.013,.084),[.069,.158,.095],0,8);
        for (const q of sides) box(g.Glow,at(.049*q,.113,.11),[.009,.019,.199]);
        if (medic) {
            for(let i=0;i<4;i++) {
                const f=i*Math.PI/2;
                box(g.brass,at(.065*Math.sin(f),.107+.065*Math.cos(f),.273),[i%2?.022:.081,i%2?.081:.022,.029]);
            }
            oval(g.Glow,at(0,.107,.301),[.064,.081,.118]);
        } else {
            barrel(.18,.34,.076,g.Gunmetal);
            if (scout) {
                barrel(.333,.65,.038,g.Graphite);
                barrel(.336,.395,.066,g.Alloy);
                barrel(.597,front,.062,g.Graphite);
                barrel(.606,.622,.066,g.Gold);
                box(g.Graphite,at(0,.177,.061),[.026,.045,.162]);
                barrel(-.117,.189,.057,g.Gunmetal,0,.204);
                barrel(.117,.19,.074,g.Graphite,0,.204);
                barrel(.19,.194,.054,g.Glow,0,.204);
            } else if (tech) {
                barrel(.319,front,.13,g.Gunmetal);
                for(let j=0;j<5;j++) barrel(.335+.035*j,.348+.035*j,.144,g.Graphite);
                barrel(.5,.524,.15,g.Oxide);
                for(const q of sides) {
                    barrel(.128,.344,.082,g.Alloy,q*.081);
                    barrel(.29,.312,.086,g.Oxide,q*.081);
                    barrel(.344,.35,.058,g.Charge,q*.081);
                }
            } else {
                barrel(.31,front,.051,g.Graphite);
                barrel(.321,.425,.089,g.Alloy);
                barrel(.469,front,.067,g.Gunmetal);
                box(g.Graphite,at(0,.187,.085),[.058,.044,.054]);
                box(g.Charge,at(0,.187,.054),[.044,.029,.008]);
            }
            barrel(front-.002,front+.002,tech?.091:.028,g.Glow);
        }
    }
    return {id,namePL,weapon,pivots,muzzle,parts};
}

function build() {
    const classes = JSON.parse(fs.readFileSync(path.join(data,'Campaign.json'),'utf8')).classes;
    assert.deepEqual(classes.map(c=>[c.id,c.role,c.weapon]),[
        [0,'Scout','Horizon'],[1,'Assault','Vektor'],[2,'Medic','Mica'],[3,'Technician','Atlas'],[4,'Heavy','Cyclone'],
        [5,'Breacher','Breach']]);
    const rigs=poses.map((_,i)=>rig(i)), lut=tables();
    for (const suit of rigs) assert.deepEqual(suit.bones,rigs[0].bones);
    return {pilots:classes.map(c=>make(c,rigs[c.id>=4?0:c.id],lut)),sourceHashes:{...hashes}};
}

function serialize(result) {
    return JSON.stringify(result).replaceAll('{"kind":','\n{"kind":')+'\n';
}

if (require.main===module) {
    const result=build(), text=serialize(result);
    const args=process.argv.slice(2);
    if (args.length) {
        assert.deepEqual(args,['--check']);
        assert(fs.readFileSync(output,'utf8').replace(/\r\n/g,'\n')===text,
            'Stale Pilots.json. Review source changes, then run Pilots.cjs.');
    } else fs.writeFileSync(output,text);
    console.log('Pilots OK: '+result.pilots.map(p=>p.namePL+' '+p.parts.length).join(', ')+'.');
}
module.exports={build,serialize,output};
