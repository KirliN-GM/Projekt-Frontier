// node --test FrontierUE/Tools/Media.test.cjs
'use strict';
const assert = require('node:assert/strict');
const path = require('node:path');
const { test } = require('node:test');
const { execFileSync } = require('node:child_process');
const { assets } = require('../Content/FrontierData/Media.json');
const textures = assets.filter(item => item.type === 'Texture2D');
const sounds = assets.filter(item => item.type === 'SoundWave');

test('checked-in inventory matches the Unity sources and their import settings', () => {
  execFileSync(process.execPath, [path.join(__dirname, 'MediaInventory.cjs'), '--check']);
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
