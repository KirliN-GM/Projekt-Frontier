'use strict';
// Articulation groups for colonial ordnance, autonomous loaders, and reclaimed cyberfauna.
const {add,mix,mul,sub,unit,cross,metal,glow,T,X,Z}=require('./FaunaSculpt.cjs');
const {sin,cos,max,min,PI,abs}=Math;
const iron=metal(0x303540,37),boot=metal(0x141923,23),chrome=metal(0xb7b9b8),steel=metal(0x687078),copper=metal(0xae7350),tire=metal(0x101419,24);
const red=glow(0xff3a2d),sky=glow(0x3cdaf8),white=glow(0xfdeac4),gold=glow(0xff9f33),green=glow(0x8bef81);
const sides=[-1,1];
const models={
    // base coat, trim, beam color, assembly form
    19:[0x657055,0xc79936,red,'bastion'],
    20:[0xc48528,0xffbc36,white,'loader'],
    21:[0x262933,0xc13e37,red,'rotor'],
    22:[0x495943,0xd4a240,sky,'prism'],
    23:[0x545e48,0xb03d2c,red,'mine'],
    24:[0x31343b,0x346789,red,'enforcer'],
    25:[0x667357,0x8ba36f,red,'sentry'],
    26:[0x3b4148,0xb45c2b,gold,'regent'],
    29:[0xc9d2d3,0xce812d,sky,'storm'],
    32:[0x964223,0xe39c4b,gold,'forge'],
    33:[0x4e6466,0xc97838,gold,'scrap'],
    35:[0x56566c,0xcfac68,gold,'arbiter'],
    36:[0x827030,0xe8a546,red,'overseer'],
    37:[0xb8c3c4,0x318799,sky,'curator'],
    38:[0x5f3d37,0xeca647,gold,'smelter'],
    39:[0x4a4665,0xb64173,sky,'siren'],
    40:[0x8aa1b1,0x36557d,sky,'frost'],
    41:[0x654445,0xb13934,red,'commander'],
    42:[0xbcc4c9,0x9b3632,red,'rhino'],
    43:[0x494a50,0x9c3228,gold,'lion'],
    44:[0x4a645e,0xb9a577,green,'stag']
};
function machine(m){
    const [paint,rim,L,kind]=models[m.id],coat=metal(paint),stripe=metal(rim);
    const is=(...k)=>k.includes(kind);
    const animal=m.id>=42,drone=is('storm','arbiter','rotor','siren'),compact=is('enforcer','sentry'),tall=is('stag','sentry');
    m.flying=drone;
    const walker=is('bastion','prism','mine','curator','smelter','frost','scrap'),biped=!animal&&!drone&&!walker;
    const hv=is('overseer','forge','commander','loader','regent'),huge=is('rhino','lion','regent');
    const h=tall?101:compact?77:animal?69:drone?94:walker?(is('mine')?43:67):95;
    const w=animal?27:drone?31:compact?17:is('mine')?21:walker?31:36;
    const z=animal?28:compact?21:hv?38:is('prism')?35:25,x=animal?56:walker?33:compact?16:31;
    const root=m.joint(-1,[0,0,h],({s,b,w,a,k,d})=>[1.4*s+3*w*s+39*d,1.3*b+4*w*s-9*a+10*k+13*d,b*1.4+1.6*s*w,-4*k-4*a,0,s*(drone?5:1)+2*b*w-a*3-h*.37*d]);
    const o=m.oval.bind(m),box=m.panel.bind(m),rod=m.rod.bind(m),tube=m.strand.bind(m),tooth=m.tooth.bind(m);
    const pipe=(j,P,r,c=boot)=>tube(j,P,P.map(()=>r),c,'cable');
    const socket=(j,p,dir,r,c,cap=false)=>m.lamp(j,p,dir,r,c,cap,steel,tire);
    const plate=(j,a,b,r,c,q=.8)=>tube(j,[a,b],[r,q*r],c,'oct',.78);
    function cylinder(j,a,b,r,c,ends=chrome) {
        // The narrow jacket terminates inside its caps. Stacking the ends on
        // a common plane causes grazing-angle flicker on a rotating shaft.
        rod(j,mix(a,b,.08),mix(a,b,.91),r,c);
        rod(j,a,mix(a,b,.12),r*1.13,ends);
        rod(j,mix(a,b,.85),b,r*1.12,ends);
    }
    function hazard(j,p,r,side,alongY=false){
        const W=2*r/5;
        box(j,p,alongY?[.45,r,3]:[r,.45,3],boot);
        for(let i=0;i<5;i++){
            const t=(i-2)*W;
            box(j,add(p,alongY?[.54,t,0]:[t,side*.54,0]),alongY?[.34,.27*W,3]:[.27*W,.34,3],stripe,alongY?[-24,0,0]:[0,-24,0]);
        }
    }
    function vent(j,p,side,width,height,n,vertical=false){
        box(j,p,[width,.97,height],tire);
        for(let i=0;i<n;i++){
            const t=((i+.5)*2/n-1);
            const q=add(p,[vertical?t*width:0,side*(1.15+.09*sin(i)),vertical?0:t*height]);
            box(j,q,vertical?[width/n*.56,1.03,height*.83]:[width*.91,.82,height/n*.55],steel,vertical?[0,-11,0]:[12*side,0,0]);
        }
    }
    // Floating retainer, armored jacket, separate working rod.
    function piston(j,A,B,r){
        cylinder(j,A,mix(A,B,.64),r,iron,steel);
        rod(j,mix(A,B,.63),B,r*.51,chrome);
        rod(j,mix(A,B,.26),mix(A,B,.5),r*1.03,stripe);
    }
    function gun(j,p,size,barrels,offset=0){
        const q=(x,y=0,z=0)=>add(p,mul([x,y,z],size));
        box(j,q(-8),[16*size,9*size,10*size],coat);
        cylinder(j,q(0),q(14),9*size,iron,stripe);
        for(let i=0;i<barrels;i++){
            const a=T*i/barrels+offset,r=barrels===1?5.8:barrels>4?1.95:2.7;
            const y=barrels===1?0:5.7*cos(a),z=barrels===1?0:5.7*sin(a),end=barrels===1?49:42;
            cylinder(j,q(11,y,z),q(end,y,z),r*size,boot,steel);
            rod(j,q(end,y,z),q(end+.8,y,z),r*.78*size,tire);
            rod(j,q(end+.8,y,z),q(end+1,y,z),r*.43*size,L);
        }
        cylinder(j,q(28),q(33),size*(barrels>1?8.7:7),iron,chrome);
        box(j,q(-5,0,10),[8*size,3.8*size,2.4*size],iron);
        box(j,q(3,0,10),[.82*size,2.9*size,1.4*size],L);
    }
    function pod(j,p,side,size){
        const q=(x,y=0,z=0)=>add(p,mul([x,y,z],size));
        box(j,p,[18*size,11*size,14*size],coat);
        box(j,q(18),[2*size,10*size,13*size],iron);
        for(let i=0;i<3;i++)for(const g of sides){
            const z=8.2*(i-1),y=4.8*g;
            rod(j,q(19,y,z),q(21,y,z),3.7*size,steel);
            rod(j,q(21,y,z),q(22,y,z),2.95*size,boot);
            o(j,q(22,y,z),[1.6*size,1.95*size,1.95*size],L);
        }
        vent(j,q(-1,side*11),side,11*size,7*size,4);
        box(j,q(0,0,14),[15*size,4*size,1.2*size],stripe);
    }
    function auger(j,p){
        const axis=unit([1,0,-.27]),f=t=>add(p,mul(axis,t));
        cylinder(j,p,f(13),15,iron,stripe);
        rod(j,f(11),f(57),16,steel,.31);
        for(let i=0;i<6;i++)rod(j,f(14+i*6.6),f(17+i*6.6),15-i*2.15,boot,14-i*2.15);
        for(let start=0;start<2;start++)for(let i=0;i<8;i++){
            const turn=t=>{
                const a=t*.95+PI*start,r=14.85-1.67*t;
                return add(f(14+4.9*t),mul([.26*cos(a),sin(a),.965*cos(a)],r));
            };
            plate(j,turn(i),turn(i+1),3.4-.26*i,i%2?chrome:steel,1);
        }
    }
    // Main hull and rail. Hydraulic legs share the local base with their hinges.
    const C=(a,b,c)=>[a,b,h+c];
    if(drone||compact||is('mine')){
        o(root,C(0,0,0),[x*1.08,w,z],coat,[0,0,0],.85);
        cylinder(root,C(0,0,-z*.32),C(0,0,-z*.08),w*1.015,iron,steel);
        rod(root,C(0,0,-z*.58),C(0,0,-z*.52),w*.932,stripe);
        for(const side of sides){
            const y=side*w;
            socket(root,C(-2,y,2),[0,side,0],w*.45,boot);
            box(root,C(-x*.21,y*.87,-z*.55),[x*.42,4,4],iron);
            pipe(root,[C(-x*.56,y*.74,-6),C(-x*.32,y*1.18,-15),C(6,y*.91,-14)],1.27);
        }
        if(drone){
            cylinder(root,C(0,0,-z*.65),C(0,0,-z*1.16),w*.64,iron);
            rod(root,C(0,0,-z*1.17),C(0,0,-z*1.28),w*.57,L,w*.44);
        }
    }else if(animal){
        o(root,C(0,0,0),[x,w,z],iron,[0,-6,0],.71);
        for(const side of sides){
            for(let i=-1;i<=1;i++){
                const p=C(i*27,side*w*.67,i*6);
                box(root,p,[16,11,23],i===0?steel:coat,[side*13,-12,0]);
                box(root,add(p,[2,side*11,4]),[11,2.5,13],i===1?stripe:iron,[side*14,-12,0]);
                for(let k=0;k<3;k++)box(root,add(p,[4-5*k,side*13.5,3]),[1.1,1.55,7],steel,[side*13,-12,0]);
            }
            pipe(root,[C(-33,side*21,-9),C(-14,side*28,-24),C(21,side*24,-19),C(38,side*17,5)],3.5);
            socket(root,C(18,side*w,4),[0,side,0],10,L);
        }
    }else{
        box(root,C(0,0,0),[x,w,z],iron);
        box(root,C(-x*.15,0,z*.2),[x*.98,w*1.06,z*.86],coat);
        box(root,C(2,0,z*.95),[x*.84,w*.86,4],stripe);
        for(const side of sides){
            const y=w*side;
            box(root,C(2,y*.99,1),[x*.87,5,z*.78],coat,[side*6,0,0]);
            vent(root,C(-4,y*1.025+side*5,5),side,x*.56,z*.41,6);
            hazard(root,C(1,y*1.03+side*5,-z*.47),x*.61,side);
            pipe(root,[C(-x*.65,y*.98,-z*.61),C(-x*.25,y*1.12,-z*1.2),C(4,y,-z*.88)],2.4);
            box(root,C(x*.85,y*.88,0),[6,4,z*.85],stripe);
        }
        cylinder(root,C(0,0,-z*1.19),C(0,0,-z*.71),w*.78,steel,boot);
    }
    const headBase=C(animal?35:x*.76,0,animal?13:z*.21);
    const head=m.joint(root,headBase,({s,b,a,k,d})=>[1.4*s,1.8*s-6*a+9*k+14*d,6*b,-3*k]);
    if(animal){
        const stag=is('stag'),rhino=is('rhino');
        const P=(u,v,q)=>C(53+u,v,(stag?41:16)+q);
        cylinder(head,C(32,0,10),P(4,0,0),stag?11:21,steel,iron);
        o(head,P(8,0,4),[21,stag?12:22,stag?15:23],coat,[0,13,0],.58);
        box(head,P(25,0,-2),[14,stag?9:17,14],iron,[0,16,0]);
        box(head,P(27,0,-14),[12,stag?9:14,4],stripe,[0,12,0]);
        box(head,P(34,0,-4),[7,stag?9:15,6],boot,[0,12,0]);
        for(const side of sides){
            const F=(x,y,z)=>P(x,y*side,z);
            box(head,F(12,stag?10:17,10),[13,5,8],stripe,[side*-6,27,0]);
            box(head,F(22,stag?11:18,7),[7,2.7,2.45],L,[0,23,side*-9]);
            const eye=F(27,stag?11:19,8);
            socket(head,eye,unit([1,side*.44,0]),stag?3.5:5,L,L);
            // Frontal sensors and split nose armour.
            box(head,F(39,stag?4:8,-6),[2.5,stag?3:6,3.8],iron,[0,14,0]);
            socket(head,F(42,stag?4:8,-6),X,stag?1.7:2.5,boot);
            if(!stag){
                for(let i=0;i<3;i++){
                    const p=F(38,2.4+i*4,-12);
                    plate(head,p,add(p,[2,0,i===2?-8:-4]),2.2,i===2?chrome:steel,.36);
                }
                box(head,F(38,7,-15),[2,5.5,.9],L);
            }
            for(let k=0;k<4;k++){
                const start=F(18+k*4,stag?7:13,-10);
                rod(head,start,add(start,[0,side*(stag?3:6),0]),1.2,steel);
            }
            socket(head,F(0,stag?12:21,1),[0,side,0],stag?5:8,boot);
            box(head,F(-6,stag?8:16,21),[7,5,12],iron,[side*-21,-21,0]);
            if(stag){
                const horn=[F(1,6,13),F(-16,18,24),F(-22,38,33),F(-13,51,60)];
                tube(head,horn,[5,4,2.95,.28],stripe,'oct');
                for(let k=0;k<3;k++){
                    const base=mix(horn[1],horn[2],.3*k);
                    plate(head,base,add(base,[18,side*(3+k),17+k*4]),2.4,chrome,.21);
                    o(head,base,[2,3,2],L);
                }
            }else{
                for(let i=0;i<4;i++)tooth(head,F(i*4+17,14,-7),F(i*4+21,13,-21+(i%3)*4),2.3,chrome);
                tooth(head,F(-5,23,4),F(-19,31,-13),8,stripe);
            }
        }
        if(rhino){
            plate(head,P(32,0,5),P(54,0,28),10,chrome,.21);
            plate(head,P(14,0,19),P(28,0,38),6.4,stripe,.31);
        }else if(is('lion')){
            for(let i=0;i<19;i++){
                const a=T*i/19,u=cos(a),v=sin(a);
                const p=C(49,25*u,15+25*v),e=add(p,[-31,25*u,25*v]);
                plate(root,p,e,8,i%3?stripe:chrome,.54);
                plate(root,p,add(e,[7,5*u,5*v]),4,iron,.46);
                const dir=unit([1,u*.6,v*.6]);
                o(root,add(p,mul(dir,1.63)),[1.42,1.42,1.42],L);
                m.fine(()=>socket(root,p,dir,3.8,L));
            }
            socket(root,C(34,0,33),Z,14,L,L);
        }
        const tail=m.joint(root,C(-46,0,8),({s,b,k})=>[0,14*b-23*k,23*s]);
        const end=C(-92,0,-13);
        pipe(tail,[C(-39,0,8),C(-72,0,3),C(-86,0,-12),end],3.9);
        plate(tail,end,C(-103,0,-3),5,stripe,.28);
    }else if(hv){
        // Recessed blast glass, roof lip, work lamps and chevrons of a converted cargo loader.
        box(head,C(x,0,2),[7,w*.66,z*.79],boot,[0,-5,0]);
        box(head,C(x+4,0,5),[5,w*.51,z*.61],metal(0x374855),[0,-7,0]);
        box(head,C(x+8,0,z*.62),[6,w*.61,3.5],steel);
        hazard(head,C(x+8,0,-z*.56),w*.53,0,true);
        for(const side of sides){
            box(head,C(x+9,side*w*.29,z*.23),[2,w*.20,2],L);
            box(head,C(x+10,side*w*.54,4),[1.5,2.2,z*.56],steel,[0,-5,0]);
            socket(head,C(x+1,side*w*.78,-z*.43),X,5.3,white);
            m.fine(()=>{
                for(let i=0;i<4;i++){
                    const z0=-10+i*11;
                    const s=C(x+12-.086*z0,side*w*.54,z0);
                    rod(head,add(s,[-3,0,0]),s,1.15,iron);
                    rod(head,s,add(s,[.36,0,0]),.71,chrome);
                }
            });
        }
        box(head,C(x+10,1,-6),[1.41,12.5,6.6],iron,[0,-7,0]);
        for(let i=0;i<4;i++){
            const z=-10+i*2.7;
            box(head,C(x+11-z*.12,1,z),[.87,10.4,.74],i===3?steel:boot,[0,-7,0]);
        }
        // Recessed thermal fins and maintenance markings along the cab roof.
        box(root,C(-7,1,z*1.08),[13,20,1.8],iron);
        for(let i=0;i<7;i++)box(root,C(-17+i*3.4,1,z*1.14),[1.1,18,1.6],i===0?stripe:steel,[0,-11,0]);
        m.fine(()=>{
            for(const side of sides){
                const A=C(13,side*27,z*1.02),B=add(A,[0,-side*3,4]);
                rod(root,A,B,1.8,iron);
                socket(root,B,Z,2.3,L,L);
            }
        });
    }else{
        const q=(u,v,q)=>C(x*.8+u,v,z*.14+q);
        box(head,q(0,0,1),[x*.33,w*.82,z*.43],boot,[0,-7,0]);
        if(compact||is('mine')){
            for(let i=-2;i<=2;i++){
                const p=q(x*.32-i*i*.35,i*5.6,i*i*1.52-2.5);
                socket(head,p,X,2.84,L,L);
            }
            box(head,q(x*.31,0,11),[1.61,6.6,2.3],steel);
            box(head,q(x*.39,0,11),[1,4.7,1],L);
        }else{
            for(const side of sides){
                box(head,q(x*.32,side*w*.42,4),[1.53,w*.26,2],L,[side*-13,0,0]);
                box(head,q(x*.27,side*w*.44,-5),[1.46,w*.23,1.4],steel);
            }
            socket(head,q(x*.37,0,1),X,w*.25,L,L);
        }
    }
    if(!drone){
        const pairs=biped?1:2;
        for(const side of sides)for(let k=0;k<pairs;k++){
            const front=k===0,phase=(side>0?PI:0)+(front?0:PI),sprawl=walker?42:0;
            const upper=C((pairs>1?(front?1:-1)*x*.64:0),side*w*.75,animal?-6:-z*.93);
            const knee=[upper[0]+(animal?(front?-12:15):walker?(front?19:-19):11),side*(w+sprawl),walker?h*.73:h*.42];
            const ankle=[knee[0]+(animal?(front?18:-23):walker?(front?10:-10):-12),knee[1]+side*(walker?16:tall?1:4),10];
            const swing=m.joint(root,upper,({theta,w,d,k})=>[side*d*23,cos(theta+phase)*w*(animal?19:13)+14*d+5*k,walker?side*w*5*cos(theta+phase):0,0,0,w*5*max(0,sin(theta+phase))]);
            const calf=m.joint(swing,knee,({theta,w,d})=>[0,-20*max(0,sin(theta+phase))*w-32*d,0]);
            const r=compact?5.6:is('mine','stag')?5:animal?12:hv?14:10;
            const hinge=(j,p,rr)=>{
                const A=add(p,[0,-side*rr,0]),B=add(p,[0,side*rr,0]);
                cylinder(j,A,B,rr,iron,steel);
                socket(j,B,[0,side,0],rr*.72,coat);
            };
            hinge(swing,upper,r*1.18);hinge(calf,knee,r);
            plate(swing,upper,knee,r*1.18,coat);
            plate(calf,knee,ankle,r*.86,iron,.62);
            const sideR=[0,side*.74*r,0];
            piston(calf,add(knee,sideR),add(ankle,sideR),r*.32);
            const edge=add(mix(knee,ankle,.5),[r*.64,0,0]);
            box(calf,edge,[r*.42,r*.76,r*1.23],stripe,[0,front&&walker?-12:14,0]);
            box(calf,ankle,[r*1.29,r*.86,5.4],boot);
            box(calf,add(ankle,[r*.38,0,-3]),[r*1.53,r*1.14,4.7],coat);
            for(let i=-1;i<=1;i++){
                const p=add(ankle,[r,i*.7*r,-1]);
                plate(calf,p,add(p,[r*.96,i*1.5,-8]),r*.31,steel,.51);
            }
            m.fine(()=>{for(let i=0;i<7;i++){
                const a=T*i/7;
                rod(calf,add(knee,[r*.86*cos(a),side*r,r*.86*sin(a)]),add(knee,[r*.86*cos(a),side*r*1.18,r*.86*sin(a)]),r*.075,chrome);
            }});
        }
    }
    if(hv){
        for(const side of sides){
            const f=(a,b,c)=>C(a,b*side,c);
            const shoulder=f(-4,w+6,21),elbow=f(-8,w+30,52),wrist=f(43,w+37,-6);
            const arm=m.joint(root,shoulder,({theta,s,a,k,d})=>[side*(2*s+11*a+35*d),side*5*cos(theta)-21*a+16*k,side*(2*s+8*a)]);
            const fore=m.joint(arm,elbow,({b,a,k,d})=>[0,3*b+14*a-8*k+19*d,side*(2*b+6*a-5*k)]);
            cylinder(arm,shoulder,elbow,14,coat,iron);
            cylinder(fore,add(elbow,[0,-side*11,0]),add(elbow,[0,side*12,0]),13,iron,stripe);
            socket(fore,add(elbow,[0,side*12,0]),[0,side,0],9,boot);
            plate(fore,elbow,wrist,11,coat,1.04);
            piston(fore,add(elbow,[-7,side*8,0]),add(wrist,[-9,side*9,0]),5);
            pipe(fore,[elbow,add(elbow,[17,-side*2,9]),add(wrist,[6,0,17]),wrist],2.65);
            box(fore,wrist,[14,15,12],stripe);
            if(is('overseer')&&side<0){
                // Chain winch and hinged grapnel unique to Rusthaven.
                cylinder(fore,wrist,add(wrist,[18,0,0]),19,steel,boot);
                for(let i=0;i<6;i++)rod(fore,add(wrist,[i*3,0,0]),add(wrist,[i*3+1,0,0]),20,copper);
                const hub=add(wrist,[16,0,0]),end=add(hub,[9,0,-34]);
                const chain=m.joint(fore,hub,({s,w,a,k})=>[3*s,8*s+10*w-24*a+29*k,3*s]);
                pipe(chain,[hub,add(hub,[3,0,-20]),end],2.7,iron);
                cylinder(chain,end,add(end,[0,0,-14]),7,iron,stripe);
                for(let i=0;i<3;i++){
                    const a=i*T/3;
                    const hook=(r,t)=>add(end,[r*cos(a),r*sin(a),t]);
                    tube(chain,[hook(2,-11),hook(11,-13),hook(17,-4),hook(16,6)],[5,4,3.3,.51],steel,'oct');
                }
            }else if(side>0&&!is('commander')){
                const spindle=m.joint(fore,wrist,({theta,k})=>[theta*360/T+23*k,0,0]);
                auger(spindle,wrist);
            }else if(is('commander')){
                if(side>0)gun(fore,wrist,1.89,6);
                else {box(fore,wrist,[11,32,49],coat);box(fore,add(wrist,[9,0,0]),[5,26,38],stripe);hazard(fore,add(wrist,[14,0,0]),20,0,true);}
            }else if(is('forge')){
                cylinder(fore,wrist,add(wrist,[27,0,-16]),21,iron,stripe);
                hazard(fore,add(wrist,[34,0,-15]),12,0,true);
            }else for(const v of sides){
                const base=add(wrist,[7,0,9*v]),A=add(base,[20,0,11*v]),B=add(base,[36,0,-5*v]);
                const clamp=m.joint(fore,base,({a,k})=>[0,v*(-21*a+13*k),0]);
                plate(clamp,base,A,9,coat);
                plate(clamp,A,B,8,steel,.18);
            }
        }
        if(!is('loader'))for(const side of sides)pod(root,C(-9,side*22,52),side,.92);
        if(is('regent')){
            const base=C(11,0,41);
            for(let k=-2;k<=2;k++){
                const end=add(base,[2,11*k,44-abs(k)*8]);
                plate(root,add(base,[0,7*k,0]),end,6,copper,.45);
                socket(root,end,X,3.8,L);
            }
        }
        if(is('forge')){
            for(const side of sides){
                const p=C(-23,side*11,33),end=add(p,[-18,side*5,54]);
                cylinder(root,p,end,9,iron,stripe);
                socket(root,end,unit(sub(end,p)),9,L,L);
                for(let k=0;k<4;k++)rod(root,mix(p,end,.5+.08*k),mix(p,end,.52+.08*k),9.2,L);
            }
        }
        if(is('regent','overseer'))for(let i=-2;i<=2;i++){
            const p=C(-28,i*12,34);cylinder(root,p,add(p,[-19,0,36-abs(i)*5]),5,steel,stripe);
        }
    }else if(compact){
        // Both gauntlets hold one receiver, recoiling about a single common shoulder axis.
        const arms=m.joint(root,C(0,0,-9),({b,a,k,d})=>[0,4*b-9*a-12*k+39*d,0,-4*k]);
        for(const side of sides){
            const shoulder=C(0,side*w,-6),elbow=C(4,side*(w+8),-25),wrist=C(side>0?35:12,side*4,-19);
            socket(arms,shoulder,[0,side,0],9,coat);
            cylinder(arms,shoulder,elbow,5.6,iron,steel);
            plate(arms,elbow,wrist,6.8,coat,.67);
            o(arms,wrist,[5,6,5],boot);
        }
        gun(arms,C(23,0,-16),is('enforcer')?.88:.68,1);
        box(arms,C(19,0,-27),[5,3.6,8],iron,[0,-11,0]);
        if(is('enforcer'))gun(arms,C(31,0,-24),.4,1);
        rod(root,C(-6,11,7),C(-10,14,34),1,iron,.54);
        o(root,C(-10,14,34),[1.6,1.6,1.6],L);
    }else if(!animal){
        const mount=m.joint(root,C(-4,0,z),({s,a,k,d})=>[0,3*s-11*a+7*k+16*d,9*s,-8*k]);
        if(is('curator')){
            const base=C(1,0,23),eye=C(2,0,52);
            cylinder(mount,base,eye,11,steel,stripe);
            o(mount,eye,[22,26,23],coat);
            socket(mount,add(eye,[18,0,1]),X,17,L,L);
            for(const side of sides){
                const hinge=add(eye,[0,side*21,2]),tip=add(eye,[-7,side*43,22]);
                cylinder(mount,hinge,tip,5,iron,stripe);
                box(mount,tip,[3,8,19],coat,[-37*side,0,0]);
                box(mount,add(tip,[3,0,0]),[1,6,16],L,[-37*side,0,0]);
                const hip=C(13,side*34,5);
                cylinder(mount,hip,add(hip,[11,side*21,11]),9,coat);
                gun(mount,add(hip,[16,side*18,10]),1,3);
            }
        }else if(is('bastion')){
            for(const side of sides){
                gun(mount,C(17,side*11,z+13),1.08,1);
                pod(mount,C(-5,side*(w+10),12),side,.95);
            }
        }else if(is('prism')){
            box(mount,C(-6,0,47),[26,18,12],iron);
            for(const side of sides){
                box(mount,C(31,side*9,48),[61,7.3,10],coat);
                box(mount,C(35,side*16,48),[47,1.85,3.1],L);
                box(mount,C(83,side*9,48),[8,8,11],iron);
                vent(mount,C(-3,side*17,48),side,13,6,4,true);
            }
            rod(mount,C(11,0,48),C(87,0,48),3.7,L);
        }else if(is('mine')){
            gun(mount,C(19,0,-15),.47,1);
            for(const side of sides){
                cylinder(root,C(-15,side*13,1),C(-27,side*16,24),6,iron,stripe);
                box(root,C(0,side*13,19),[8,4,2],L);
            }
        }else if(is('rotor','siren')){
            for(const side of sides){
                const p=C(18,side*27,-4);
                if(is('rotor'))gun(mount,p,.97,5);
                else{
                    rod(mount,p,add(p,[23,0,0]),9,coat,19);
                    socket(mount,add(p,[23,0,0]),X,19,L,iron);
                }
                if(is('siren')){
                    // Fan of resonating lamellae and a fastened radome.
                    const bracket=C(-15,side*19,3);
                    for(let n=0;n<6;n++){
                        const a=n*.36-.95;
                        const e=C(-36+14*cos(a),side*(31+46*cos(a)),8+57*sin(a));
                        plate(mount,bracket,e,6.1,coat,.74);
                        plate(mount,mix(bracket,e,.58),e,3.8,stripe,.4);
                        socket(mount,e,X,4,L,L);
                    }
                    rod(root,C(4,side*11,18),C(1,side*14,31),4,iron);
                    o(root,C(1,side*14,31),[9,9,10],stripe);
                }
                const A=C(-8,side*22,12),B=C(-24,side*42,43);
                cylinder(root,A,B,10,iron,stripe);
                socket(root,B,unit(sub(B,A)),10,red);
            }
        }else if(is('arbiter')){
            // A vertical blade carousel, each polished spine backed by a dark edge.
            const ring=m.joint(root,C(0,0,0),({theta,a})=>[360*theta/T+12*a,0,-11]);
            for(let i=0;i<6;i++){
                const a=T*i/6,P=(x,y,z)=>C(x,cos(a)*y-sin(a)*z,sin(a)*y+cos(a)*z);
                cylinder(ring,P(-13,15,0),P(-13,46,0),6,steel,stripe);
                socket(ring,P(-8,45,0),X,6,L,L);
                plate(ring,P(-14,42,-7),P(-10,69,11),9,coat,.82);
                plate(ring,P(-10,69,11),P(-4,76,44),8,chrome,.08);
                plate(ring,P(-5,47,3),P(-1,66,21),3.7,stripe,.37);
            }
            for(const side of sides)gun(mount,C(17,side*27,1),.81,1);
        }else if(is('storm')){
            for(let band=0;band<2;band++){
                const ring=m.joint(root,C(0,0,0),({theta,a})=>[(band?1:-1)*360*theta/T,0,(band?1:-1)*(26+17*a)]);
                const point=t=>C(band*9-5,cos(t)*(57-6*band),sin(t)*(57-6*band));
                for(let i=0;i<18;i++){
                    const a=i*T/18,p=point(a),q=point(a+T/18);
                    plate(ring,p,q,6,band?coat:stripe,1);
                    if(i%3===0){
                        socket(ring,p,X,5,L);
                        plate(ring,p,add(p,[-11,21*cos(a),21*sin(a)]),5,chrome,.14);
                    }
                }
            }
        }else if(is('scrap')){
            cylinder(mount,C(-8,0,16),C(-37,0,87),9,stripe,boot);
            const end=C(41,0,66);plate(mount,C(-37,0,87),end,9,coat);
            rod(mount,end,C(41,0,41),2,iron);
            cylinder(mount,C(41,0,38),C(41,0,50),15,iron,stripe);
            auger(mount,C(18,27,13));gun(mount,C(12,-29,15),1.21,3);
        }else if(is('smelter')){
            cylinder(mount,C(0,0,19),C(0,0,51),30,iron,stripe);
            rod(mount,C(0,0,49),C(0,0,52),26,L);
            for(let i=0;i<10;i++){
                const a=T*i/10;
                rod(mount,C(30*cos(a),30*sin(a),16),C(31*cos(a),31*sin(a),55),3.6,coat);
            }
            for(const side of sides)gun(mount,C(11,side*35,14),1.05,3);
        }else if(is('frost')){
            for(const side of sides){
                pod(mount,C(8,side*28,28),side,1.18);
                for(let i=0;i<5;i++){
                    const p=C(19-i*10,side*17,34);
                    plate(mount,p,add(p,[-31,side*(12+i*3),28+i*4]),8,chrome,.07);
                }
            }
        }
    }
    if(!animal&&!drone&&!compact&&!is('mine'))m.fine(()=>{
        // Individual countersunk fasteners along reachable service panels.
        for(const side of sides)for(let i=0;i<6;i++){
            const p=C(x*(i-2.5)*.24,side*(w+4),z*.63);
            rod(root,p,add(p,[0,side*2.2,0]),1.2,boot,1.4);
            rod(root,add(p,[0,side*2.2,0]),add(p,[0,side*2.6,0]),.85,chrome);
        }
    });
}
module.exports={machine,models};
