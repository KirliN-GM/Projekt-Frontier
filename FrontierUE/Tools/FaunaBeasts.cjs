'use strict';
// Sculpture vocabulary for burrowers, winged fauna, cliff crawlers and brood mothers.
// Each morph has its own articulated appendages and independent idle/stride poses.
const {add,mix,mul,flesh,metal,glow,T,X,Z}=require('./FaunaSculpt.cjs');
const {sin,cos,max,min,abs,PI,sqrt}=Math;
const bone=flesh(0xead6ac),black=metal(0x151825),throat=flesh(0x320f20),gum=flesh(0xa65252),ruby=flesh(0xb72338);
const pearl=glow(0xfafde0),gold=glow(0xffb529),red=glow(0xff4539),ice=glow(0x58ddff),lime=glow(0xc8fe4b);
const both=[-1,1];
const morphs={
    // Cuticle, mantle, plated ridges, sensory glow, locomotion/weapon form
    0:[0x302a3f,0x535162,0x9b8a92,ice,'reaper'],
    1:[0x212542,0x373f6c,0x714964,gold,'bat'],
    2:[0x55403e,0xb6a5a2,0xe9dbce,gold,'crown'],
    3:[0x726556,0xb09d80,0xe5d1a9,red,'hermit'],
    4:[0x241d2c,0x443b4a,0x6d6783,red,'widow'],
    5:[0x743135,0xb74339,0xd78b56,lime,'spark'],
    6:[0x4a615d,0xacb9a2,0xd3caac,red,'scorpion'],
    7:[0x925957,0xca988c,0xe0c2b9,gold,'maw'],
    8:[0x17192d,0x282e48,0x4a5872,red,'leaper'],
    9:[0x742f44,0xbc6761,0xe79b78,ice,'fin'],
    10:[0x555443,0x85836c,0xbaaa8c,gold,'horn'],
    11:[0x271f2c,0x3f4054,0x6d708a,ice,'tyrant'],
    12:[0x403441,0x524759,0xaf8471,ice,'borer'],
    13:[0x54323c,0x9e4b45,0xc88963,gold,'blister'],
    14:[0x441d28,0x79393c,0xc75b39,lime,'cinder'],
    15:[0x756257,0xb7af8c,0xd5c8ae,red,'talon'],
    16:[0x342d32,0x48464b,0x6e715f,gold,'hound'],
    17:[0x8e5e47,0xad8560,0xdec390,red,'howler'],
    18:[0x372a27,0x756051,0xb38a5e,gold,'quill'],
    27:[0x4a2925,0xa3583e,0xe8a958,gold,'queen'],
    28:[0x142e41,0x236071,0x72b5ad,ice,'abyss'],
    30:[0x383728,0x5e663e,0x9cbd5c,gold,'root'],
    31:[0x33394c,0x536d8d,0xc0e1e2,ice,'ice'],
    34:[0x583153,0x944869,0xfa9b89,ice,'fungus'],
    45:[0x2d2627,0x4d4647,0x93685d,gold,'brute'],
    46:[0x242532,0x344655,0x7d8f8c,red,'ray'],
    47:[0x855840,0xb68051,0xe3bc78,ice,'sand']
};
function beast(m) {
    const [c0,c1,c2,l,kind]=morphs[m.id],skin=flesh(c0),shell=flesh(c1),tip=flesh(c2);
    const is=(...k)=>k.includes(kind);
    const fly=is('bat','fin','ray','quill','blister');
    m.flying=fly;
    const crab=is('reaper','crown','hermit','widow','spark','scorpion','cinder','queen','abyss','root','fungus');
    const two=is('brute','tyrant','cinder'),worm=is('borer','maw','sand'),heavy=is('brute','horn','ice','tyrant');
    const high=is('reaper','widow','scorpion'),giant=is('crown','queen','root','fungus','abyss');
    const h=fly?105:two?98:worm?40:crab?(high?61:51):heavy?77:62;
    const rx=two?33:worm?45:crab?(giant?56:41):fly?37:55,ry=giant?43:two?36:worm?28:fly?18:crab?29:heavy?33:25,rz=two?42:giant?34:worm?26:crab?23:fly?15:heavy?37:25;
    const root=m.joint(-1,[0,0,h],({s,b,w,a,k,d})=>[s*(1+w*3)+29*d,1.8*s+1.6*b*w-10*a+9*k+21*d,2*b+2*s*w,9*k-6*a,0,(fly?5:1.55)*s+2*b*w-6*a-h*.36*d]);
    const o=m.oval.bind(m),t=m.tooth.bind(m),sweep=m.strand.bind(m);
    // Lobed muscle under the shell. Side folds follow the rib cage rather than a global noise map.
    o(root,[0,0,h],[rx,ry,rz],skin,[0,two?-11:4,0],.93,1);
    o(root,[-rx*.27,0,h+rz*.32],[rx*.84,ry*1.03,rz*.84],shell,[0,-6,0],.83,1);
    for(const side of both){
        for(let i=0;i<5;i++){
            const x=rx*(.48-i*.27),y=side*ry*(1-.047*(i-2)**2);
            o(root,[x,y*.81,h+rz*.11],[rx*.23,ry*.24,rz*.75],i%2?shell:skin,[side*15,-31,0],.88,2);
            if(i%2===0)o(root,[x,y*.994,h+rz*.31],[3,2.1,2.4],l);
        }
    }
    const neckX=rx*.84,neckZ=h+rz*(two?.67:worm?.83:fly?0:.18);
    const largeMouth=is('crown','queen','brute','maw','sand','leaper','horn','ice','tyrant');
    const hw=is('brute')?34:largeMouth?(giant?39:worm?27:heavy?30:24):fly?15:crab?19:two?20:21;
    const [hx,hz]=[neckX+hw*.42,neckZ];
    const head=m.joint(root,[neckX-hw*.32,0,hz],({s,b,a,k,d})=>[2*b,-3*s-17*a+12*k+25*d,4*s,hw*.18*k,0,1.2*b]);
    o(head,[hx-hw*.41,0,hz],[hw*1.20,hw*.84,hw*.84],skin,[0,7,0],.91,2);
    o(head,[hx,0,hz+hw*.18],[hw*1.06,hw,hw*.81],shell,[0,6,0],is('brute')?.78:.93,1);
    const jawZ=hz-hw*.21,open=is('brute')?.225:is('maw')?.88:largeMouth?.63:.36;
    const mouthC=[hx+hw*.78,0,jawZ];
    // Two tooth rows are anchored on opposite jaws. Each lower row opens with its own joint.
    const jaw=m.joint(head,[hx,0,jawZ],({s,a,k,d})=>[0,2*s+22*a-7*k+16*d,0]);
    o(head,mouthC,[hw*.46,hw*.88,hw*open],throat,[0,6,0],.86,2);
    o(head,[hx+hw*1.11,0,jawZ],[hw*.151,hw*.68,hw*open*.78],black);
    for(const sign of both){
        const j=sign>0?head:jaw;
        const lip=[hx+hw*.69,0,jawZ+sign*hw*(open*.77+.09)];
        o(j,lip,[hw*.55,hw*.89,hw*.26],sign>0?shell:skin,[0,sign*-4,0],.8,1);
        o(j,[lip[0]+hw*.31,0,lip[2]-sign*.11*hw],[hw*.31,hw*.81,hw*.16],gum,[0,0,0],.84,2);
        const count=is('brute')?11:largeMouth?13:9;
        for(let i=0;i<count;i++){
            const u=2*i/(count-1)-1;
            const y=u*.74,x=1.255-.37*y*y,z=.79*open-.11*y*y+sign*(is('brute')?.16*y*y:0);
            const size=hw*(is('brute')?.145:.087);
            const long=is('brute')?.2:open*(.46+.24*(1+sin(7*i+sign))+.51*(i%4===0));
            const a=[hx+hw*x,hw*y,jawZ+sign*hw*z];
            if(is('brute'))o(j,add(a,[0,0,-sign*hw*.082]),[size,size*.65,size*1.2],bone,[0,-8,y*42],.55,1);
            else t(j,a,add(a,[-hw*.068,-y*hw*.086,-sign*hw*long]),size,bone,[hw*.066,0,0]);
        }
    }
    if(is('maw','sand','queen','hermit','leaper','tyrant')){
        const tongue=m.joint(jaw,mouthC,({s,a,k})=>[0,s*7-13*a-24*k,11*s]);
        sweep(tongue,[mouthC,add(mouthC,[hw*.69,0,-hw*.25]),add(mouthC,[hw*1.2,hw*.09,-hw*.56]),add(mouthC,[hw*1.49,hw*.33,-hw*.31])],[hw*.16,hw*.145,hw*.091,.45],ruby);
    }
    for(const side of both){
        const S=(a,b,c)=>[hx+a*hw,b*side*hw,hz+c*hw];
        if(!is('brute','maw','borer')){
            const eyes=crab||is('sand','cinder')?3:2;
            for(let i=0;i<eyes;i++){
                const v=i/(eyes-1),q=S(.85-.36*v,.38+.44*v,.29+.15*v);
                const r=hw*(i===0?.178:.117),lead=[.75,.51*side,.29];
                o(head,q,[r*1.47,r*1.4,r*1.55],skin);
                o(head,add(q,mul(lead,.87*r)),[r,r*1.12,r],is('crown','queen','reaper')?black:l);
                o(head,add(q,mul(lead,1.7*r)),[r*.36,r*.3,r*.26],pearl);
            }
            sweep(head,[S(1.02,.16,.41),S(.8,.57,.60),S(.23,.89,.76),S(-.41,.94,.87)],[1.3,hw*.133,hw*.19,.28],tip,'horn');
        }else for(let i=0;i<5;i++){
            const v=i*.16;
            o(head,S(.58-v*.51,.77+v*.21,.19+v*.28),[2.2,2.8,2.9],i%2?skin:tip);
        }
        // Curved cheek hooks and sabre teeth on the frontal predators.
        if(!is('brute','bat','fin','ray','blister','quill')){
            sweep(head,[S(.03,.78,.08),S(.66,.93,-.12),S(1.33,.85,-.44),S(1.45,.49,-.80)],[hw*.22,hw*.17,hw*.10,.27],is('widow','tyrant')?tip:bone,'horn');
        }
        if(is('horn','ice','tyrant','howler','crown','queen','quill','reaper')){
            const highHorn=is('ice','horn','howler')?1.64:1.10;
            t(head,S(-.04,.64,.65),S(-1.07,1.06,highHorn),.27*hw,tip,[3,0,4]);
            t(head,S(-.21,.69,.32),S(-1.11,1.28,.51),.21*hw,tip,[2,side*3,0]);
        }
        if(is('bat','ray','leaper','fin','spark','sand')){
            sweep(head,[S(.61,.47,.71),S(1.12,.51,1.1),S(1.7,.64,1.2),S(2,.76,.9)],[2.1,1.5,1.1,.42],gum,'horn');
            o(head,S(2,.76,.9),[1.9,1.7,1.8],l);
        }
        if(is('widow')){
            for(let i=0;i<3;i++){
                const p=S(.52-i*.23,.66+i*.06,.89+i*.16);
                o(head,p,[4.9,5.1,5.2],skin);
                o(head,add(p,[3,side*1.6,2]),[3.2,3.8,3.7],l);
                o(head,add(p,[5,side*3,3]),[1.4,1.4,1.4],pearl);
            }
        }
        if(is('borer')){
            for(let i=0;i<4;i++){
                const a=(i/3-.5)*2.34,b=a+.61;
                const p=S(.58,.8*cos(a),.8*sin(a));
                sweep(head,[p,S(1.09,.92*cos(a),.92*sin(a)),S(1.68,.7*cos(b),.7*sin(b)),S(2.27,.23*cos(b),.23*sin(b))],[5,4.7,3.2,.35],tip,'horn');
            }
        }
        if(is('ice')){
            for(let i=0;i<4;i++){
                const p=S(.27-i*.34,.73,.68);
                t(head,p,add(p,[-33,side*(15+4*i),36+i*5]),7.5,tip);
                t(head,p,add(p,[-28,side*(20+4*i),34+i*3]),4.1,l);
            }
        }
        if(is('queen')){
            // Bony hood with a separate fringe, hinged with the skull.
            o(head,S(-.36,.71,.42),[11,28,34],shell,[side*-25,-13,0],.72,2);
            for(let i=0;i<7;i++){
                const a=i*.31-.33,p=S(-.13,.71+.57*cos(a),.52+.71*sin(a));
                t(head,p,add(p,[-27,side*24*cos(a),27*sin(a)]),6.3,tip);
                o(head,p,[4.1,4,4],l);
            }
        }
    }
    if(is('horn','ice','howler','tyrant','talon','sand')){
        sweep(head,[[hx,0,hz+.6*hw],[hx+.4*hw,0,hz+.93*hw],[hx+1.4*hw,0,hz+1.6*hw]],[hw*.37,hw*.27,.26],tip,'horn',.87);
    }
    if(is('brute')){
        // Crestless bruiser, heavy traps, rough growths embedded across the shoulder girdle.
        for(const side of both){
            o(root,[0,side*26,h+28],[33,24,28],skin,[0,-13,0],1,2);
            for(let i=0;i<9;i++){
                const a=i*T/9;
                o(root,[12+14*sin(a),side*(42+3*cos(a)),h+36+13*cos(a)],[3.3,3.8,4],i%2?shell:tip);
            }
            for(let i=0;i<6;i++){
                const p=[15-i*1.7,side*(31+3*i),h+26-3*i];
                sweep(root,[[26,side*(15+2*i),h+33-i*4],p,add(p,[-17,side*5,-11])],[3.9,3.1,.4],shell,'bone');
            }
            m.fine(()=>{
                for(let i=0;i<24;i++){
                    const a=2.4*i,r=sqrt(i/24);
                    const p=[10+13*r*cos(a),side*(47+2*cos(a)-4*r*r),h+37+12*r*sin(a)];
                    o(root,p,[1.8,2,2],i%4?tip:bone);
                }
            });
        }
    }else if(!fly&&!worm){
        const ridges=is('queen','root','reaper','tyrant','crown','ice');
        const rows=ridges?7:4;
        for(let i=0;i<rows;i++){
            const u=i/(rows-1),x=rx*(.64-u*1.56),z=h+rz*(.66+.36*sin(u*PI));
            o(root,[x,0,z],[rx*.28,ry*(.68-.24*u),rz*.27],shell,[0,-15,0],.81,2);
            const len=rz*(ridges?.68+.44*sin(PI*u):.41);
            if(!is('fungus','hound','spark'))t(root,[x,0,z+4],[x-.52*len,0,z+len+4],.24*rz,tip,[1.5,0,1.9]);
            if(giant||high)for(const side of both)t(root,[x,side*.57*ry,z-6],[x-len*.38,side*ry*.96,z+.51*len],.151*rz,tip);
        }
    }
    if(is('quill')){
        for(const side of both)for(let k=0;k<9;k++){
            const p=[15-5*k,side*9,h+12],dir=[-31-2*k,side*(12+4*k),36-2*k];
            t(root,p,add(p,dir),3.7,tip);
            o(root,add(p,mul(dir,.3)),[3.2,3.7,4.2],l);
        }
    }
    if(is('blister','spark','cinder','fungus')){
        const cap=is('fungus');
        for(let i=0;i<12;i++){
            const a=i*2.4,rr=sqrt((i+.5)/12),p=[-.21*rx+cos(a)*rx*.74*rr,sin(a)*ry*.94*rr,h+rz*(1.46-.61*rr*rr)+5*sin(i)];
            const r=ry*(.17+.115*(1+cos(5*i)));
            o(root,p,[r,r,r*(cap?.79:1.13)],i%3?tip:shell,[0,-20,a*12],.93,3);
            o(root,add(p,[r*.4,0,r*(cap?.62:.87)]),[r*.47,r*.42,r*.27],l);
            if(cap)o(root,add(p,[0,0,-.31*r]),[1.4*r,1.4*r,.32*r],shell,[0,0,0],.96,2);
        }
    }
    if(is('blister','spark')){
        const base=[-22,0,h+12],r=is('blister')?19:22;
        o(root,base,[r,r,r],shell,[0,7,0],.95,3);
        for(let i=0;i<10;i++){
            const u=T*i/10;
            const p=add(base,[r*.87*cos(u),r*.87*sin(u),r*.44]);
            o(root,p,[5.7,6,6.1],i%3?tip:l);
        }
        o(root,add(base,[0,0,r*.91]),[r*.51,r*.51,r*.28],l);
    }
    if(is('fungus')){
        for(let i=0;i<5;i++){
            const a=T*i/4,r=i===4?33:21;
            const base=[i===4?-12:32*cos(a)-11,i===4?0:30*sin(a),h+rz*.86];
            const top=add(base,[base[0]*.39,base[1]*.42,i===4?53:27+7*cos(a)]);
            sweep(root,[base,add(mix(base,top,.48),[0,6,0]),top],[10,7,10],skin,'horn');
            o(root,top,[r,r,r*.29],tip,[0,-9,0],.89,2);
            o(root,add(top,[0,0,r*.18]),[r*.95,r*.95,r*.41],shell,[0,-11,0],.85,3);
            for(let j=0;j<9;j++){
                const u=j*T/9;
                o(root,add(top,[r*.78*cos(u),r*.78*sin(u),r*(.32+.17*cos(u))]),[2,2,2.1],l);
            }
        }
    }
    if(is('root')){
        for(const side of both)for(let k=0;k<3;k++){
            const base=[18-26*k,side*(14+5*k),h+21];
            const top=add(base,[-36+14*k,side*(19+8*k),52+13*k]);
            sweep(root,[base,add(base,[9,side*15,23]),add(top,[14,side*-4,-19]),top],[12,8,5,.24],shell,'horn');
            for(let i=0;i<4;i++){
                const p=add(mix(base,top,.34+.14*i),[9,side*3,0]);
                const q=add(p,[i%2?-21:24,side*11,18+3*k]);
                t(root,p,q,5,tip,[3,0,-6]);
                o(root,mix(p,q,.82),[2.8,2.5,4],l);
            }
        }
    }
    if(is('abyss')){
        for(let i=0;i<9;i++){
            const p=[19-9*i,0,h+rz*.84];
            const q=add(p,[-29,0,17+41*sin(PI*i/10)]);
            sweep(root,[p,add(mix(p,q,.63),[8,0,0]),q],[10,9,.26],tip,'horn',.42);
            t(root,p,add(q,[0,1.3,-1]),3.4,l);
        }
        for(const side of both){
            const fin=m.joint(root,[-21,side*22,h+16],({s,k})=>[side*(5*s-21*k),0,side*6*s]);
            o(fin,[-34,side*47,h+13],[45,22,6],shell,[side*13,0,-side*32],.81,2);
            for(let i=0;i<6;i++)t(fin,[-21+i*6,side*25,h+19],[-94+i*10,side*(48+i*6),h+27],5,tip);
        }
    }
    if(is('hermit')){
        o(root,[-21,0,h+17],[38,39,40],shell,[0,-8,0],.96,2);
        for(const side of both){
            const P=Array.from({length:26},(_,i)=>{
                const a=T*i/13,r=37-i*1.32;
                return [-21+cos(a)*r,side*(13+25*sin(i*.067)),h+17+sin(a)*r];
            });
            sweep(root,P,P.map((_,i)=>8-i*.24),tip,'bone');
        }
    }
    if(fly){
        const broad=is('ray','bat');
        for(const side of both){
            for(let k=0;k<(broad?1:2);k++){
                const base=[8-34*k,side*9,h+8];
                const wing=m.joint(root,base,({theta,a,k:snap,d})=>[side*(16*sin(theta+k*1.08)-20*a+16*snap-49*d),0,side*(3*sin(theta)+26*d)]);
                const span=broad?104:72-k*14,deform=is('ray')?-14:19;
                const f=(x,y,z)=>add(base,[x,side*y*span,z]);
                if(broad){
                    const ray=is('ray');
                    // Draw a closed flexible membrane, scalloped at the trailing edge.
                    const surface=(u,v)=>{
                        const taper=sin(PI*v)**.59;
                        const rootX=ray?-49:-17;
                        const midX=rootX*v-(ray?11:4);
                        const chord=(ray?39:28)*taper;
                        const scoop=sin(PI*5*v)**2*(1-u)*taper*(ray?1.8:5.7);
                        return f(midX+chord*u+scoop,v*(ray?1.26:.96),ray?8*sin(PI*v)-26*v:78*v-20*sin(PI*v)+8*u*taper);
                    };
                    m.shape(wing,shell,410,1.3,[10,13],(u,v)=>{
                        const a=T*u,t=sin(PI*v)**.52;
                        const p=surface(cos(a),v);
                        const vein=sin(v*10*PI+cos(a)*2);
                        return [add(p,[0,0,-side*sin(a)*t*(2.5+.45*vein)]),vein*.6];
                    });
                    for(let i=-1;i<=1;i++){
                        const P=Array.from({length:8},(_,k)=>surface(i,k/7));
                        sweep(wing,P,P.map((_,j)=>3.2-.36*j),i===1?tip:skin,'bone');
                    }
                    for(let j=1;j<5;j++){
                        const p=surface(0,j/5),q=surface(-1,j/5);
                        sweep(wing,[p,mix(p,q,.48),q,add(q,[-(ray?13:7),side*5,ray?-2:4])],[2.1,1.5,1,.21],tip);
                        if(ray)o(wing,add(q,[0,0,1]),[3.3,2.5,2],l);
                    }
                    const end=surface(1,1);
                    t(wing,end,add(end,[-21,side*10,ray?-9:16]),4.1,tip);
                    continue;
                }
                // A cambered wing membrane. The battens, tendon and colored stigma
                // rotate together around the same point during a bank and a strike.
                const p=f(-7-k*9,.52,deform*.5),ang=[side*(deform>0?12:-9),-6,side*(broad?11:21+k*14)];
                o(wing,p,[broad?22:14,span*.52,3.1],shell,ang,.94,2);
                for(let i=-1;i<=1;i++){
                    sweep(wing,[base,f(i*16,.22,deform*.27+3),f(i*15-8-k*14,.58,deform*.58+2),f(-17-19*k+i*6,.99,deform+.5)],[2.4,1.75,1.12,.46],i===1?tip:skin);
                }
                t(wing,f(-16,.78,deform*.8),f(-38,1.10,deform+3),5,tip);
                if(!broad)for(let i=1;i<6;i++)o(wing,f(-i*2-k*3,.11*i,deform*i*.13+3),[2.8,4.4,1.35],l,ang);
            }
        }
    }
    // Analogue of the segmented abdomen, with an independent strike on the barb.
    if(is('scorpion','talon','borer','bat','ray','quill','queen','spark')){
        const raised=is('scorpion','queen');
        const base=[-rx*.65,0,h];
        let parent=root,p=base;
        const steps=raised?7:5;
        for(let i=0;i<steps;i++){
            const u=(i+1)/steps,a=2.84*u;
            const end=raised?add(base,[-47*sin(a),0,50*(1-cos(a))]):add(base,[-89*u,16*sin(4*u),is('borer')?27*sin(2.6*u):fly?-52*u:-19*sin(3*u)]);
            const tail=m.joint(parent,p,({theta,a,k,d})=>[0,2*sin(theta-i*.42)+3*a-8*k+6*d,3*cos(theta-i*.68)]);
            const r=(is('borer')?27:raised?11:7)*(1-(is('borer')?.38:.67)*u);
            o(tail,mix(p,end,.5),[r+8,r,r],i%2?skin:shell,[0,raised?(i+.45)*167/steps:0,0],.86,2);
            sweep(tail,[p,end],[r*.89,r*.71],skin);
            if(is('borer')){
                const sp=mix(p,end,.47);
                for(const side of both){
                    const point=add(sp,[0,r*.49*side,r*.71]);
                    t(tail,point,add(point,[-17,8*side,9]),5.8,tip);
                }
                o(tail,add(sp,[1,0,r*.89]),[6.1,5,4],l);
            }
            if(i===steps-1){
                const barb=add(end,raised?[21,0,-24]:[-20,0,-9]);
                t(tail,end,barb,6,tip,[0,0,4]);
                o(tail,end,[7,6,6],l);
            }
            p=end;parent=tail;
        }
    }
    const pairs=fly?1:two?2:crab?(high||is('queen','widow','hermit')?4:3):worm?3:2;
    for(const side of both)for(let i=0;i<pairs;i++){
        const front=i===0,isArm=two&&front;
        const x=rx*(pairs===1?0:.63-1.22*i/(pairs-1)),base=[x,side*.64*ry,h+(isArm?18:two?-26:fly?-5:-5)];
        const dist=crab?(i===0&&is('reaper')?85:55):isArm?39:worm?35:13;
        const knuckle=crab||worm;
        const outward=front?1:i===pairs-1?-1:0;
        const knee=add(base,[knuckle?outward*26:isArm?-7:front?-16:13,side*dist,knuckle?(high?17:8):fly?-10:isArm?-34:-29]);
        const end=[knee[0]+(knuckle?(front?31:-9):isArm?38:front?22:-11),side*(abs(knee[1])+(knuckle?12:isArm?-5:2)),fly?h-32:isArm?(is('brute')?18:38):7];
        const phase=(i+(side>0?1:0))%2*PI;
        const swing=({theta,w,a,k,d})=>[(knuckle?6:1)*side*sin(theta+phase)*w+side*(front?7*a-5*k:0)+side*21*d,
            (knuckle?9:16)*cos(theta+phase)*w+(front?(isArm?-40:-15)*a+(isArm?39:14)*k:0)+11*d,knuckle?outward*side*8*w*cos(theta+phase):0,
            0,0,5*w*max(0,sin(theta+phase))];
        const leg=m.joint(root,base,swing);
        const shin=m.joint(leg,knee,({theta,w,a,k,d})=>[3*side*w*cos(theta+phase),-18*w*max(0,sin(theta+phase))+(front?16*a-12*k:0)+18*d,0]);
        const r=(isArm?20:knuckle?7.2:fly?3.7:heavy?17:10)*(front?1.07:.91);
        o(leg,base,[r*1.12,r*1.2,r*1.2],shell,[0,0,0],.84,2);
        sweep(leg,[base,mix(base,knee,.47),knee],[r*.93,r*1.12,r*.7],skin,'bone',1.18);
        o(shin,knee,[r*.98,r*.93,r*.9],shell,[0,0,0],.92,1);
        sweep(shin,[knee,add(mix(knee,end,.4),[knuckle?7:1,side*4,1]),end],[r*.84,r*.99,r*(knuckle?.27:.62)],shell,'bone',1.1);
        if(knuckle||isArm){
            const ext=knuckle?.68:1.04;
            t(shin,knee,add(knee,[-12*ext,side*9,13*ext]),r*.46,tip);
            if((front&&crab)||is('tyrant')){
                const length=is('reaper','cinder')?42:21;
                sweep(shin,[knee,add(knee,[24,side*10,-13]),add(end,[length,side*4,11]),add(end,[6,-side*7,-4])],[r*.46,r*.75,r*.46,.31],tip,'scythe',.48);
                if(is('reaper','cinder'))sweep(shin,[knee,add(knee,[26,side*6,6]),add(end,[length+9,side*3,32]),add(end,[length+5,-side*3,10])],[r*.51,r*.81,r*.42,.4],shell,'scythe',.64);
            }
        }
        if(!knuckle&&!fly)o(shin,end,[r*1.22,r*.89,r*.58],skin,[0,0,0],.74,2);
        if(knuckle&&front)o(shin,end,[r*.42,r*.44,r*.37],skin);
        const digits=knuckle?(front?2:1):isArm?4:3;
        for(let k=0;k<digits;k++){
            const u=digits===1?0:2*k/(digits-1)-1;
            const from=add(end,[knuckle?0:r*.6,u*r*(knuckle?.23:.63),0]);
            t(shin,from,add(from,[knuckle?12:1.39*r,u*5,fly?-9:isArm?-17:-6.9]),r*(knuckle?.31:.28),is('widow','tyrant')?tip:bone,[1,0,3]);
        }
    }
    if(is('hound','tyrant','howler')){
        const iron=metal(0x27323b),copper=metal(0xb68451);
        const center=[0,0,h+rz+9];
        const saddle=m.joint(root,center,({s,a,k})=>[0,-6*a+8*k,10*s,-8*k]);
        for(const side of both){
            const p=add(center,[0,side*(ry*.61),0]);
            m.panel(saddle,p,[19,9,10],iron);
            const q=add(p,[32,0,0]);
            if(is('howler')){
                m.rod(saddle,p,q,4,iron,14);
                m.lamp(saddle,q,X,14,l,iron,copper,iron);
                for(let i=0;i<3;i++)m.rod(saddle,add(p,[-18+i*6,0,0]),add(p,[-29+i*6,0,32-8*i]),3.3,copper);
            }else{
                m.rod(saddle,p,q,6,iron);
                m.lamp(saddle,q,X,6,l,false,copper,iron);
            }
            for(let i=0;i<4;i++)m.panel(saddle,add(p,[i*6-10,side*9,1]),[1.3,1.1,5],copper,[0,-17,0]);
        }
    }
    if(is('maw','sand','abyss','fungus')){
        const n=is('sand')?3:6;
        for(let i=0;i<n;i++){
            const a=T*i/n;
            const p=[hx,cos(a)*hw,hz+sin(a)*hw];
            const arm=m.joint(head,p,({theta,a,k})=>[8*sin(theta+i),sin(i)*(23*a-19*k),cos(i)*(23*a-24*k)]);
            const vec=(x,r)=>[hx+x*hw,cos(a)*hw*r,hz+sin(a)*hw*r];
            if(is('sand')){
                sweep(arm,[p,vec(.52,1.26),vec(1.27,1.32),vec(1.84,1.02),vec(2.12,.39)],[12,11,8.5,5,.32],tip,'scythe',.79);
                for(let q=0;q<4;q++)t(arm,vec(.72+q*.27,1.22),vec(.83+q*.27,.76),3.7,bone);
            }else sweep(arm,[p,vec(.52,1.26),vec(1.27,1.32),vec(1.74,1.02),vec(1.62,.65)],[7,6,4.5,3,.18],i%2?shell:tip,'horn');
            o(arm,vec(.86,1.31),[3.5,3.6,3.8],l);
        }
    }
    // Fine carapace pores and scar tissue. Speckles follow each morph's mantle.
    m.fine(()=>{
        for(let i=0;i<50;i++){
            const a=2.4*i,z=.09+.86*(i+.5)/50,r=sqrt(1-z*z),v=.85+1.12*(1+sin(12*i));
            const p=[rx*(-.27+.841*r*cos(a)),ry*1.038*r*sin(a),h+rz*(.34+.85*z)];
            o(root,p,[v*1.17,v,v*.76],i%4?tip:skin);
        }
    });
}
module.exports={beast,morphs};
