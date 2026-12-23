// Called from both the offline WebGL inspector and the Node contact-sheet renderer.
// Binary layout is deliberately specific to ExportArms.cpp. Never parses third-party GLBs.
'use strict';
const ArmSurface=(()=>{
    // One compressed payload per design. A shared dictionary of exact 32-byte
    // vertices lets the six versions coexist without duplicating whole meshes.
    // Accessors and part boundaries remain independent for every grade.
    function unpack(bytes,grade){
        const words=new Uint32Array(bytes.buffer,bytes.byteOffset,bytes.byteLength/4);
        const refs=new Uint16Array(bytes.buffer,bytes.byteOffset,bytes.byteLength/2);
        let p=1+words[0]*8;
        while(p<words.length){
            const g=words[p++],header=words[p++],v=words[p++],n=words[p++];
            if(g!==grade){p+=header/4+Math.ceil((v+n)/2);continue}
            const out=new Uint32Array(header/4+v*8+n);
            out.set(words.subarray(p,p+header/4));
            let r=2*(p+header/4),j=header/4,k=0;
            for(let i=0;i<v;i++){
                k=(k+refs[r++])&65535;
                let src=1+k*8;
                for(let z=0;z<8;z++)out[j++]=words[src++];
            }
            k=0;
            for(let i=0;i<n;i++)out[j++]=k=(k+refs[r++])&65535;
            return new Uint8Array(out.buffer);
        }
        throw new Error('Missing finish');
    }
    function read(bytes){
        const {buffer,byteOffset,byteLength}=bytes;
        const word=new Uint32Array(buffer,byteOffset,byteLength/4);
        const fail=()=>{throw new Error('Invalid Frontier GLB')};
        if(word[0]!==0x46546c67||word[1]!==2||word[2]!==byteLength||word[3]%4||word[4]!==0x4e4f534a)fail();
        const doc=JSON.parse(new TextDecoder().decode(bytes.subarray(20,20+word[3])));
        const offset=28+word[3],base=doc.bufferViews[1].byteOffset;
        if(word[offset/4-1]!==0x004e4942||word[offset/4-2]!==doc.buffers[0].byteLength||
           offset+doc.buffers[0].byteLength!==byteLength||doc.bufferViews[0].byteStride!==32||
           base!==doc.accessors[0].count*32||base%32||offset+base+doc.bufferViews[1].byteLength!==byteLength)fail();
        const p=byteOffset+offset;
        const vertices=new Float32Array(buffer,p,base/4), colors=new Uint16Array(buffer,p,base/2);
        const indices=new Uint32Array(buffer,p+base,(byteLength-offset-base)/4);
        let cursor=0;
        for(const [i,mesh] of doc.meshes.entries()){
            const a=doc.accessors[mesh.primitives[0].indices];
            if(!(a.count>0)||a.count%3||a.byteOffset!==cursor*4||doc.nodes[doc.nodes[0].children[i]].mesh!==i)fail();
            cursor+=a.count;
        }
        if(cursor!==indices.length)fail();
        const {min,max}=doc.accessors[0];
        return {doc,vertices,colors,indices,center:max.map((c,i)=>(c+min[i])/2),extent:max.map((c,i)=>c-min[i])};
    }
    function camera({extent,center},w,h,yaw,pitch,zoom){
        const c=Math.cos(yaw),s=Math.sin(yaw),u=Math.cos(pitch),v=Math.sin(pitch);
        // Keep framing stable during rotation. Positive depth faces the viewer.
        const height=Math.max(Math.hypot(extent[1],extent[2],.28*extent[0]),
            .9*(Math.abs(s*v)*extent[0]+u*extent[1]+Math.abs(c*v)*extent[2]));
        const scale=.86*zoom*Math.min(w/Math.hypot(extent[0],extent[2]),h/height);
        return {rotation:[c,-s*v,s*u, 0,u,v, -s,-c*v,c*u],scale,center};
    }
    // CPU path for thumbnails and devices without WebGL2. Interpolate the same key,
    // reflected softbox and rim lighting as in the real-time material.
    function raster(m,w,h,yaw=.4,pitch=.29,zoom=1){
        const {vertices:verts,indices,colors}=m;
        const {rotation:r,center:mid,scale}=camera(m,w,h,yaw,pitch,zoom);
        const data=new Uint8ClampedArray(w*h*4);
        const depth=new Float32Array(w*h).fill(-Infinity);
        const points=new Float32Array(verts.length);
        for(let i=0;i<verts.length;i+=8){
            const x=verts[i]-mid[0],y=verts[i+1]-mid[1],z=verts[i+2]-mid[2];
            const a=verts[i+3],b=verts[i+4],c=verts[i+5];
            const u=r[0]*a+r[6]*c, v=r[1]*a+r[4]*b+r[7]*c, t=r[2]*a+r[5]*b+r[8]*c;
            points[i]=w/2+scale*(r[0]*x+r[6]*z);
            points[i+1]=h/2-scale*(r[1]*x+r[4]*y+r[7]*z);
            points[i+2]=scale*(r[2]*x+r[5]*y+r[8]*z);
            const key=Math.max(0,-.46*u+.76*v+.46*t);
            const edge=Math.max(0,.84*u+.51*v-.17*t)**4;
            const spec=.36*Math.max(0,-.27*u+.45*v+.85*t)**24+.22*Math.max(0,.47*u+.38*v+.79*t)**44;
            for(let k=0;k<3;k++){
                const base=colors[2*i+12+k]/65535;
                const f=base*(.55+.24*v+key*(1.09-.06*k))+.165*edge*(.5+.28*k)+spec;
                points[i+3+k]=255*(1.055*Math.pow(Math.max(f,.0002),1/2.4)-.055);
            }
        }
        for(let i=0;i<indices.length;i+=3){
            const p=points,A=indices[i]*8,B=indices[i+1]*8,C=indices[i+2]*8;
            const ax=p[A],ay=p[A+1],bx=p[B],by=p[B+1],cx=p[C],cy=p[C+1];
            const det=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy);
            if(det>=-1e-8)continue;
            const x0=Math.max(0,Math.ceil(Math.min(ax,bx,cx)-.5)),x1=Math.min(w-1,Math.floor(Math.max(ax,bx,cx)-.5));
            const y0=Math.max(0,Math.ceil(Math.min(ay,by,cy)-.5)),y1=Math.min(h-1,Math.floor(Math.max(ay,by,cy)-.5));
            const ux=(by-cy)/det,uy=(cx-bx)/det,vx=(cy-ay)/det,vy=(ax-cx)/det;
            for(let y=y0;y<=y1;y++){
                let u=ux*(x0+.5-cx)+uy*(y+.5-cy),v=vx*(x0+.5-cx)+vy*(y+.5-cy);
                for(let x=x0;x<=x1;x++,u+=ux,v+=vx){
                    const f=1-u-v;
                    if(u<-.000001||v<-.000001||f<-.000001)continue;
                    const j=x+w*y,z=u*p[A+2]+v*p[B+2]+f*p[C+2];
                    if(z<=depth[j])continue;
                    depth[j]=z;
                    for(let k=0;k<3;k++)data[j*4+k]=u*p[A+3+k]+v*p[B+3+k]+f*p[C+3+k];
                    data[j*4+3]=255;
                }
            }
        }
        return data;
    }
    return {read,camera,raster,unpack};
})();
if(typeof module!=='undefined')module.exports=ArmSurface;
