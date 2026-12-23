const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');

test('Kestrel 07 | Unity airframe, articulated ramp, moving skids and full airlock',()=>{
    const data=fs.readFileSync(path.resolve(__dirname,'../Content/FrontierData/Kestrel.bin'));
    assert.equal(data.toString('ascii',0,4),'KST1');
    assert.equal(data.readUInt32LE(4),10);
    let at=8;
    const sizes=[];
    for(const triangles of [12544,2520,1120,768,216,112,10614,324,324,128]){
        const count=data.readUInt32LE(at),indices=data.readUInt32LE(at+4);
        at+=8;
        assert.ok(count>0 && count<=65535);
        assert.equal(indices,triangles*3);
        const low=[Infinity,Infinity,Infinity],high=[-Infinity,-Infinity,-Infinity],paint=new Set();
        for(let i=0;i<count;i++,at+=19){
            for(let axis=0;axis<3;axis++){
                const v=data.readFloatLE(at+axis*4);
                assert.ok(Number.isFinite(v) && Math.abs(v)<=6000);
                low[axis]=Math.min(low[axis],v);
                high[axis]=Math.max(high[axis],v);
            }
            paint.add(data.readUInt32LE(at+15));
        }
        assert.ok(paint.size>=2);
        for(let i=0;i<indices;i++,at+=2) assert.ok(data.readUInt16LE(at)<count);
        sizes.push({low,high});
    }
    assert.equal(at,data.length);
    assert.ok(sizes[0].high[0]>430 && sizes[0].low[0]<-300);
    assert.ok(sizes[1].low[1]<-235 && sizes[1].high[1]>235);
    assert.ok(Math.abs(sizes[2].low[2])<.001);
    assert.ok(Math.abs(sizes[3].high[2]-224)<.001);
    assert.ok(sizes[4].high[2]>92 && sizes[5].low[2]<-92);
    assert.ok(sizes[6].low[0]<-1800 && sizes[6].high[0]>1000);
    assert.ok(sizes[7].high[1]<1 && sizes[8].low[1]>-1);
});
