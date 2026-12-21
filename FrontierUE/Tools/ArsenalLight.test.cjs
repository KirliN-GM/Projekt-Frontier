// Run node --test FrontierUE/Tools/ArsenalLight.test.cjs.
// The test reconstructs the atlas in memory, even on a clean checkout without Saved/.
'use strict';
const {test} = require('node:test');
const assert = require('node:assert/strict');
const {build, uv, spillFalloff, shoulder, width, height} = require('./ArsenalLight.cjs');
const {pixels,stats}=build();

function at(x,z) {
    const [u,v]=uv(x,z);
    assert(u>=0 && u<1 && v>=0 && v<1);
    const offset=18+3*(Math.floor(u*width)+width*Math.floor(v*height));
    return [pixels[offset+2],pixels[offset+1],pixels[offset]];
}

test('uncompressed linear RGB texture, top-left origin, +Z down and +X right',()=>{
    assert.deepEqual(uv(-39,-18),[0,0]);
    assert.deepEqual(uv(39,632),[1,1]);
    assert.deepEqual(uv(0,307),[.5,.5]);
    assert.equal(pixels[2],2);
    assert.equal(pixels.readUInt16LE(12),512);
    assert.equal(pixels.readUInt16LE(14),4096);
    assert.equal(pixels[16],24);
    assert.equal(pixels[17],0x20);
    assert.equal(pixels.length,18+512*4096*3);
    assert.deepEqual(at(0,-17.5),[61,66,79]);
    assert.deepEqual(at(0,631.5),[61,66,79]);
});

test('Spill16 centre, falloff, edge and soft clipping',()=>{
    assert.equal(spillFalloff(0,0),1);
    assert.equal(spillFalloff(-.5,.5),.25);
    assert.equal(spillFalloff(.5,0),.5625);
    assert.equal(spillFalloff(1,0),0);
    assert.equal(spillFalloff(0,1.01),0);
    assert.equal(shoulder(.7),.7);
    assert(shoulder(1)>.7 && shoulder(1.91)<1 && shoulder(1.91)>shoulder(1));
});

test('all generated sectors contribute the expected lights and shadow footprints',()=>{
    assert.deepEqual(stats,{spills:380,shadows:1181,slabs:32,entry:7,gantries:5,fixtures:89,wallLights:160});
    for(const [x,z] of [[-7.93,2.17],[-5.92,16.17],[1,376]]) assert(Math.max(...at(x,z))<30);
    for(const z of [75,175,275,425,525]) {
        assert(Math.max(...at(0,z))<35);
        const [r,g,b]=at(6.85,z);
        assert(b>g && g>r && b>80);
    }
});

test('warm and cool pools use the correct channels and longitudinal order',()=>{
    const [red,,blue]=at(0,25);
    assert(red>blue+25);
    const [cold,,sky]=at(7.5,4.1);
    assert(sky>cold+50);
    for(const side of [-1,1]) {
        for(let i=0;i<4;i++) {
            const [r,g,b]=at(side*10,557+17*i);
            assert(i%2 ? r>g && g>b : r<g && g<b);
            assert(Math.max(r,b)>240);
        }
    }
    assert(at(5.5,6.8)[2] > at(-5.5,6.8)[2]+100);
});
