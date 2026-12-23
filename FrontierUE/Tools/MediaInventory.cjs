// Run with Node 18+ from any directory. --check never writes to the project.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { createHash } = require('node:crypto');

const assetsRoot = process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname, '../../Project Frontier/Assets');
const manifest = path.resolve(__dirname, '../Content/FrontierData/Media.json');
const excluded = new Set(['TextMesh Pro', 'TutorialInfo', '_Recovery']);
const supported = new Set(['.jpg', '.jpeg', '.png', '.tga', '.wav']);
const deckAtlases = new Set(['Hangar/Resources/menuArt.png', 'Hangar/Resources/kitArt.png',
  'Hangar/Resources/planetAtlas.png']);

function* walk(folder = '') {
  for (const entry of fs.readdirSync(path.join(assetsRoot, folder), { withFileTypes: true })) {
    if (!folder && excluded.has(entry.name)) continue;
    const relative = path.posix.join(folder, entry.name);
    if (entry.isDirectory()) yield* walk(relative);
    else if (entry.isFile() && supported.has(path.extname(entry.name).toLowerCase())) yield relative;
  }
}

// Read dimensions directly to catch Git LFS pointers, truncated files and mislabeled sources.
function dimensions(data, extension) {
  if (extension === '.png') {
    assert.equal(data.subarray(0, 8).toString('hex'), '89504e470d0a1a0a');
    assert.equal(data.toString('ascii', 12, 16), 'IHDR');
    assert.equal(data.toString('ascii', data.length - 8, data.length - 4), 'IEND');
    return [data.readUInt32BE(16), data.readUInt32BE(20)];
  }
  if (extension === '.tga') {
    const w = data.readUInt16LE(12), h = data.readUInt16LE(14);
    assert(data[1] === 0 && data[2] === 2 && [24, 32].includes(data[16]), 'Expected true-color TGA');
    assert(data.length >= 18 + data[0] + w * h * (data[16] / 8), 'Incomplete TGA');
    return [w, h];
  }
  assert.equal(data.readUInt16BE(0), 0xffd8);
  assert.equal(data.readUInt16BE(data.length - 2), 0xffd9);
  for (let offset = 2; offset + 9 < data.length;) {
    assert.equal(data[offset], 0xff);
    while (data[offset] === 0xff) offset++;
    const marker = data[offset++];
    if ([0xc0, 0xc1, 0xc2].includes(marker)) {
      return [data.readUInt16BE(offset + 5), data.readUInt16BE(offset + 3)];
    }
    const length = data.readUInt16BE(offset);
    assert(length >= 2 && marker !== 0xda, 'Missing JPEG frame');
    offset += length;
  }
  throw Error('Invalid JPEG');
}

function wave(data) {
  assert.equal(data.toString('ascii', 0, 4), 'RIFF');
  assert.equal(data.toString('ascii', 8, 12), 'WAVE');
  assert.equal(data.readUInt32LE(4) + 8, data.length);
  let channels, sampleRate, frames;
  for (let i = 12; i + 8 <= data.length;) {
    const chunk = data.toString('ascii', i, i + 4), size = data.readUInt32LE(i + 4);
    i += 8;
    assert(i + size <= data.length, 'Incomplete WAV chunk');
    if (chunk === 'fmt ') {
      assert(size >= 16 && data.readUInt16LE(i) === 1 && data.readUInt16LE(i + 14) === 16, 'Expected 16-bit PCM');
      channels = data.readUInt16LE(i + 2);
      sampleRate = data.readUInt32LE(i + 4);
      assert([1, 2].includes(channels) && sampleRate > 0, 'Invalid WAV format');
    } else if (chunk === 'data') frames = size / (2 * channels);
    i += size + (size % 2);
  }
  assert(Number.isInteger(frames) && frames > 0, 'Invalid WAV frames');
  return { channels, sampleRate, frames };
}

function inspect(source) {
  const full = path.join(assetsRoot, source);
  const bytes = fs.readFileSync(full);
  const meta = fs.readFileSync(full + '.meta', 'utf8');
  const guid = /^guid: ([a-f0-9]{32})\s*$/m.exec(meta)?.[1];
  assert(guid, 'Missing Unity GUID');
  const sha256 = createHash('sha256').update(bytes).digest('hex');
  const extension = path.extname(source);
  const name = path.basename(source, extension);
  assert(/^[a-zA-Z0-9_]+$/.test(name), 'Unreal package name requires manual mapping');
  const audio = extension.toLowerCase() === '.wav';
  const type = audio ? 'SoundWave' : 'Texture2D';
  const packageName = '/Game/Frontier/' + (audio ? 'Audio/' : 'Textures/') + name;
  const entry = { source, guid, sha256, type, package: packageName };
  if (audio) return { ...entry, ...wave(bytes) };

  const [width, height] = dimensions(bytes, extension.toLowerCase());
  assert(width > 0 && height > 0, 'Invalid dimensions');
  return { ...entry, width, height, ...textureSettings(source, meta) };
}

function textureSettings(source, meta) {
  function setting(key, allowed = [0, 1]) {
    const value = Number(new RegExp('^\\s*' + key + ': (-?\\d+)\\s*$', 'm').exec(meta)?.[1]);
    assert(allowed.includes(value), 'Missing or unsupported Unity setting ' + key);
    return value;
  }
  setting('textureType', [0]);
  const options = {
    srgb: Boolean(setting('sRGBTexture')),
    mipmaps: Boolean(setting('enableMipMap')),
    clampU: Boolean(setting('wrapU')),
    clampV: Boolean(setting('wrapV')),
    filter: ['nearest', 'bilinear', 'trilinear'][setting('filterMode', [0, 1, 2])]
  };
  // Unity can regenerate these three UI textures with its default mip + repeat
  // preset. Keep the UE atlas tiles isolated. Leave any other changes visible.
  if (deckAtlases.has(source) && options.mipmaps && !options.clampU && !options.clampV) {
    options.mipmaps = false;
    options.clampU = options.clampV = true;
  }
  return options;
}

if (require.main === module) {
  assert(process.argv.length === 2 || (process.argv.length === 3 && process.argv[2] === '--check'),
    'Usage: node MediaInventory.cjs [--check]');
  const assets = [...walk()].sort().map(source => {
    try { return inspect(source); }
    catch (error) { throw Error(source + ': ' + error.message, { cause: error }); }
  });
  assert(assets.length > 0);
  for (const key of ['package', 'sha256', 'guid']) {
    const seen = new Map();
    for (const asset of assets) {
      const id = asset[key].toLowerCase();
      assert(!seen.has(id), 'Duplicate ' + key + ': ' + asset.source + ' / ' + seen.get(id));
      seen.set(id, asset.source);
    }
  }
  const json = JSON.stringify({ version: 1, assets }, null, 2) + '\n';
  if (process.argv[2] === '--check') {
    assert(fs.readFileSync(manifest, 'utf8').replace(/\r\n/g, '\n') === json,
      'Media.json is stale. Review source changes, then run node MediaInventory.cjs');
  } else {
    fs.mkdirSync(path.dirname(manifest), { recursive: true });
    fs.writeFileSync(manifest, json);
  }
  const waves = assets.filter(a => a.type === 'SoundWave').length;
  console.log('Media.json: %d textures, %d sound waves, %d unique assets', assets.length - waves, waves, assets.length);
}

module.exports = { textureSettings };
