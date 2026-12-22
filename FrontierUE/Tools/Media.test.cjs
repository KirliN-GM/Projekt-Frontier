// node --test FrontierUE/Tools/Media.test.cjs
'use strict';
const assert = require('node:assert/strict');
const path = require('node:path');
const { test } = require('node:test');
const { execFileSync } = require('node:child_process');
const { assets } = require('../Content/FrontierData/Media.json');
const { textureSettings } = require('./MediaInventory.cjs');
const textures = assets.filter(item => item.type === 'Texture2D');
const sounds = assets.filter(item => item.type === 'SoundWave');

test('checked-in inventory matches the Unity sources and their import settings', () => {
  execFileSync(process.execPath, [path.join(__dirname, 'MediaInventory.cjs'), '--check']);
});

test('only the three deck atlases normalize regenerated Unity mip and wrap defaults', () => {
  const defaults = 'textureType: 0\nsRGBTexture: 1\nenableMipMap: 1\nwrapU: 0\nwrapV: 0\nfilterMode: 1';
  const tile = { srgb: true, mipmaps: false, clampU: true, clampV: true, filter: 'bilinear' };
  for (const name of ['kitArt', 'menuArt', 'planetAtlas']) {
    const source = 'Hangar/Resources/' + name + '.png';
    const entry = textures.find(item => item.source === source);
    for (const [k,v] of Object.entries(tile)) assert.equal(entry[k], v);
    assert.deepEqual(textureSettings(source, defaults), tile);
    assert.deepEqual(textureSettings(source, defaults.replace('filterMode: 1', 'filterMode: 2')),
      { ...tile, filter: 'trilinear' });
    assert.deepEqual(textureSettings(source, defaults.replace('wrapU: 0', 'wrapU: 1')),
      { ...tile, mipmaps: true, clampV: false });
    assert.throws(() => textureSettings(source, defaults.replace('wrapV: 0', '')), /wrapV/);
  }
  assert.deepEqual(textureSettings('Other/planetAtlas.png', defaults),
    { ...tile, mipmaps: true, clampU: false, clampV: false });
});

test('each package has a unique path and keeps its source stem for Interchange', () => {
  assert.equal(new Set(assets.map(item => item.package.toLowerCase())).size, assets.length);
  assert.equal(textures.length, 31);
  assert.equal(sounds.length, 54);
  for (const item of assets) {
    const { name } = path.posix.parse(item.source);
    const folder = item.type === 'Texture2D' ? 'Textures' : 'Audio';
    assert.equal(item.package, '/Game/Frontier/' + folder + '/' + name);
    assert.doesNotMatch(item.source, /^(TextMesh Pro|TutorialInfo|_Recovery)\//);
  }
});

test('keep linear maps, independent texture address modes, atlas mip settings and map 16', () => {
  const texture = name => textures.find(item => item.package === '/Game/Frontier/Textures/' + name);
  assert.equal(textures.filter(item => !item.srgb).length, 7);
  assert.equal(texture('NereidaCurrent').srgb, false);
  assert.equal(texture('DuneClouds').clampU, false);
  assert.equal(texture('DuneClouds').clampV, true);
  assert.equal(texture('DuneSandTread').clampU, true);
  assert.equal(texture('DuneSandTread').clampV, false);
  assert.equal(texture('FrontierFaces').mipmaps, false);
  const arsenal = texture('RedArsenal');
  assert.deepEqual([arsenal.width, arsenal.height, arsenal.srgb], [1024, 512, true]);
});

test('Class radio, surface footsteps, effects and loot sounds have playable PCM frames', () => {
  const counts = {};
  for (const sound of sounds) {
    const folder = path.posix.basename(path.posix.dirname(sound.source));
    counts[folder] = (counts[folder] || 0) + 1;
    assert.ok(sound.frames > 0 && sound.sampleRate > 0 && [1, 2].includes(sound.channels));
  }
  assert.deepEqual(counts, { FrontierRewards: 1, FrontierAudio: 24, FrontierRadio: 5, FrontierSteps: 24 });
});
