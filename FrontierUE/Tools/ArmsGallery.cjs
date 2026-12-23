// From Saved/Armory, after ExportArms. Requires Node 22+ only.
// The browser file contains the GLBs themselves, compressed one by one for lazy loading.
'use strict';
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const {read,raster,unpack}=require('./ArmsSurface.js');
const all=JSON.parse(fs.readFileSync('Catalog.json','utf8')),items=all.filter(d=>d.selected);
const source=name=>fs.readFileSync(path.join(__dirname,name),'utf8');
const colors=['dce3e8','78e68e','6cbaff','d49aff','ffc352','ff717f'];
const variants=new Map();
const u32=n=>{const b=Buffer.alloc(4);b.writeUInt32BE(n);return b};
function chunk(id,data){
    const body=Buffer.concat([Buffer.from(id),data]);
    return Buffer.concat([u32(data.length),body,u32(zlib.crc32(body))]);
}
function png(w,h,data){
    const scan=Buffer.alloc(h*(1+w*4));
    for(let y=0;y<h;y++)scan.set(data.subarray(y*w*4,(y+1)*w*4),1+y*(1+w*4));
    return Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),
        chunk('IHDR',Buffer.concat([u32(w),u32(h),Buffer.from([8,6,0,0,0])])),
        chunk('IDAT',zlib.deflateSync(scan)),chunk('IEND',Buffer.alloc(0))]);
}
function render(model,w,h,yaw,pitch){
    const src=raster(model,w*2,h*2,yaw,pitch);
    const dst=new Uint8ClampedArray(w*h*4);
    let coverage=0;
    for(let i=0;i<w*h;i++){
        const a=i*4,s=(i+Math.floor(i/w)*w)*8,t=s+w*8;
        const alpha=src[s+3]+src[s+7]+src[t+3]+src[t+7];
        if(alpha){
            for(let c=0;c<3;c++)dst[a+c]=(src[s+c]+src[s+4+c]+src[t+c]+src[t+4+c])*255/alpha;
            dst[a+3]=alpha/4;
            coverage++;
        }
    }
    assert(coverage>w*h*.01,'failed to render '+model.doc.nodes[0].name);
    return dst;
}
// Tiny fixed-pitch panel type, drawn at integral scale so headless renders are
// independent of installed fonts. Each column contains seven LED rows.
const panel={
    A:[126,9,9,9,126],B:[127,73,73,73,54],C:[62,65,65,65,34],D:[127,65,65,65,62],
    E:[127,73,73,73,65],F:[127,9,9,9,1],G:[62,65,73,73,122],H:[127,8,8,8,127],
    I:[65,65,127,65,65],J:[32,64,65,63,1],K:[127,8,20,34,65],L:[127,64,64,64,64],
    M:[127,2,12,2,127],N:[127,4,8,16,127],O:[62,65,65,65,62],P:[127,9,9,9,6],
    Q:[62,65,81,33,94],R:[127,9,25,41,70],S:[38,73,73,73,50],T:[1,1,127,1,1],
    U:[63,64,64,64,63],V:[31,32,64,32,31],W:[127,32,24,32,127],X:[99,20,8,20,99],
    Y:[7,8,112,8,7],Z:[97,81,73,69,67],'/':[96,16,8,4,3]
};
function label(canvas,width,x,y,s,text,color){
    for(const c of text.toUpperCase()){
        if(panel[c])for(let u=0;u<5*s;u++)for(let v=0;v<7*s;v++){
            if(panel[c][Math.floor(u/s)]&(1<<Math.floor(v/s)))canvas.set([...color,255],((y+v)*width+x+u)*4);
        }
        x+=7*s;
    }
}
function sheet(name,list,cols,w,h,angle){
    const rows=Math.ceil(list.length/cols),W=w*cols,H=h*rows,canvas=new Uint8ClampedArray(W*H*4);
    const big=w>=500,small=big?2:1,large=small+1;
    for(let i=0;i<canvas.length;i+=4){canvas[i]=17;canvas[i+1]=24;canvas[i+2]=31;canvas[i+3]=255}
    list.forEach((d,i)=>{
        const m=read(fs.readFileSync(d.file));
        const viewH=Math.round(h*.885),img=render(m,w,viewH,angle,.26);
        const accent=colors[d.grade].match(/../g).map(c=>parseInt(c,16));
        const left=i%cols*w,top=Math.floor(i/cols)*h,pad=Math.round(w*.065);
        for(let y=0;y<h;y++)for(let x=0;x<w;x++){
            const l=(y*w+x)*4,j=((top+y)*W+left+x)*4;
            const a=y<viewH?img[l+3]/255:0;
            const key=Math.max(0,1.1-1.6*((x/w-.42)**2+(y/h-.26)**2));
            const shadow=1-.54*Math.exp(-((x/w-.49)**2*18+(y/h-.79)**2*200));
            const rim=x<2||y<2,tag=x>=pad&&x<pad+3*small&&y>=h-14*large&&y<h-7*large;
            for(let k=0;k<3;k++){
                const back=rim?10:tag?accent[k]:(16+5*k+key*(33+3*k))*shadow;
                canvas[j+k]=a?(a*img[l+k]+(1-a)*back):back;
            }
            canvas[j+3]=255;
        }
        const right=big?d.type+' / '+d.rarity:d.rarity;
        label(canvas,W,left+pad+8*small,top+h-14*large,large,d.id,[219,229,234]);
        label(canvas,W,left+w-pad-right.length*7*small,top+h-14*large+4,small,right,accent);
    });
    if(rows*cols>list.length)label(canvas,W,W-w+Math.floor((w-8*7*3)/2),H-Math.round(h*.56),3,'FRONTIER',[134,209,187]);
    fs.writeFileSync(name+'.png',png(W,H,canvas));
}
function pack(designs){
    const records=[],dictionary=new Map(),sequence=[],preview={};
    for(const d of designs){
        const raw=fs.readFileSync(d.file),m=read(raw);
        assert.equal(d.id,m.doc.nodes[0].name);
        assert.ok(colors[d.grade]);
        assert.equal(m.doc.nodes[0].extras.rarity,d.rarity);
        assert.equal(m.doc.nodes[0].extras.kind,d.type);
        assert.equal(m.indices.length,d.triangles*3);
        assert.equal(m.vertices.length,d.vertices*8);
        preview[d.grade]='data:image/png;base64,'+png(176,82,render(m,176,82,.08,.08)).toString('base64');
        const header=28+raw.readUInt32LE(12);
        const total=d.vertices+m.indices.length,refs=new Uint16Array(total+(total%2));
        assert(d.vertices<65536);
        let last=0;
        for(let i=0;i<d.vertices;i++){
            const p=header+32*i,key=raw.toString('latin1',p,p+32);
            let id=dictionary.get(key);
            if(id===undefined){
                id=dictionary.size;
                dictionary.set(key,id);
                sequence.push(raw.subarray(p,p+32));
            }
            refs[i]=id-last;
            last=id;
        }
        last=0;
        for(let i=0;i<m.indices.length;i++){
            refs[i+d.vertices]=m.indices[i]-last;
            last=m.indices[i];
        }
        records.push(Buffer.from(new Uint32Array([d.grade,header,d.vertices,m.indices.length]).buffer),
            raw.subarray(0,header),Buffer.from(refs.buffer));
    }
    assert(sequence.length<65536);
    const payload=zlib.gzipSync(Buffer.concat([Buffer.from(new Uint32Array([sequence.length]).buffer),...sequence,...records]));
    const check=zlib.gunzipSync(payload);
    for(const d of designs)assert(fs.readFileSync(d.file).equals(unpack(check,d.grade)),d.id+' '+d.rarity+' reconstruction failed');
    return {preview,payload:payload.toString('base64')};
}
for(const d of items){
    const raw=fs.readFileSync(d.file),m=read(raw);
    const pos=new Float32Array(d.vertices*3);
    for(let i=0;i<d.vertices;i++)for(let k=0;k<3;k++)pos[3*i+k]=m.vertices[8*i+k];
    const signature=zlib.crc32(new Uint8Array(pos.buffer));
    if(variants.has(signature))console.warn('Same vertex positions:',d.id,variants.get(signature));
    variants.set(signature,d.id);
    const designs=all.filter(asset=>asset.id===d.id);
    assert(designs.length===1||designs.length===6);
    assert.equal(designs.length,new Set(designs.map(asset=>asset.grade)).size);
    Object.assign(d,pack(designs));
    d.allGrades=designs.length===6;
}
assert.equal(items.length,new Set(items.map(d=>d.id)).size);
const showcase=['Axiom','Parallax','Maelstrom','Wisp','Cataclysm','Daybreak','Crux','Rift','Corona'].map(id=>items.find(d=>d.id===id)).filter(Boolean);
sheet('Showcase',showcase,3,640,355,.48);
sheet('ContactSheet',items,9,318,172,.22);
const html=source('ArmsGallery.html')
    .replace('/*ARMS_SURFACE*/',()=>source('ArmsSurface.js'))
    .replace('/*ARMS_CATALOG*/',()=>JSON.stringify(items));
fs.writeFileSync('Frontier.html',html);
console.log(items.length+' gallery entries, '+variants.size+' unique vertex layouts, '+all.length+' GLBs recovered byte-for-byte, '+(Buffer.byteLength(html)/1048576).toFixed(1)+' MiB offline.');
