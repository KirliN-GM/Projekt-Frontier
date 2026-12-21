// Offline, Node >=18. From the repository root:
// node FrontierUE/Tools/MigrateData.cjs [--check]
// node --test FrontierUE/Tools/Data.test.cjs
//
// The importer reads the project's specific Unity YAML and C# declarations as text.
// It never evaluates source, invokes Unity, or modifies Assets. New syntax, new
// formulas or a changed catalog shape require review. The normalized input hashes
// also flag changes outside the extracted fields when running --check in CI.
//
// Meters, seconds, percentages (0..100). A map's hp/armor belong to the boss.
// Player armor is a percentage. Class DPS is continuous starting fire with no
// talents, powers or attachments, following Dokumentacja/Symulacja.cjs. Gear.rate
// is the raw inventory stat. Ranks use FoeCatalog indexes, not FoeDifficulty.
// Boss rotations index maps[].attacks followed by maps[].specials, switching
// at <= integrityThresholds (remaining HP + armor divided by their initial sum).
// Enemy stats are per map, not a deployment count. Encounter layouts, scripts,
// mission triggers (including the escort), models and saves need separate ports.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {createHash} = require('node:crypto');

const assets = path.resolve(__dirname, '../../Project Frontier/Assets');
const output = path.resolve(__dirname, '../Content/FrontierData/Campaign.json');
const read = file => fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, '').replace(/\r\n?/g, '\n');
const f = Math.fround;
const clean = n => Number(n.toFixed(7));
const clamp = (n, lo, hi) => Math.min(hi, Math.max(lo, n));
// Unity's Mathf.RoundToInt rounds midpoint values to the nearest even integer.
const round = n => n % 1 === .5 ? 2 * Math.round((n - .5) / 2) : Math.round(n);
const strings = text => Array.from(text.matchAll(/"([^"\\]*)"/g), m => m[1]);
const numbers = text => text.split(',').map(s => numeric(s.trim()));
const label = ([namePL, nameEN]) => {
    assert.ok(namePL && nameEN, 'Missing PL/EN text');
    return {namePL, nameEN};
};

function numeric(s) {
    assert.match(s, /^-?\d*\.?\d+f?$/);
    return Number(s.replace(/f$/, ''));
}
function match(text, pattern) {
    const found = text.match(pattern);
    assert.ok(found, 'Unsupported or missing Unity declaration ' + pattern);
    return found.slice(1);
}
function field(text, key) {
    return numeric(match(text, new RegExp('\\b' + key + '\\s*[=:]\\s*([-\\d.]+f?)\\b'))[0]);
}
function array(text, name) {
    return match(text, new RegExp('\\b' + name + '\\s*=\\s*\\{([\\s\\S]*?)\\}\\s*;'))[0];
}
function size(list, n, key) {
    assert.equal(list.length, n, key + ' count');
    return list;
}
function guard(text, fragment) {
    assert.ok(text.replace(/\s+/g, '').includes(fragment.replace(/\s+/g, '')),
        'Review changed Unity formula before exporting ' + fragment);
}

function equipment(gear, scripts, rules) {
    const kinds = match(scripts, /enum GearKind\s*\{([^}]+)\}/)[0].split(',').map(k => k.trim());
    const slots = match(scripts, /enum GearSlot\s*\{([^}]+)\}/)[0].split(',').map(k => k.trim());
    const playable = match(scripts, /bool Playable[^;]*category is ([^;]+);/)[0].split(' or ').map(k => k.trim().slice(9));
    const entries = gear.split(/^  - id: /m).slice(1).map(block => {
        const id = match(block, /^([\w-]+)\n/)[0];
        const stats = Object.fromEntries(['category','slot','range','damage','rate','accuracy','reload','capacity','level']
            .map(key => [key, field(block, key)]));
        const kind = kinds[stats.category], slotName = slots[stats.slot];
        assert.ok(kind && slotName && stats.level > 0, 'Invalid gear ' + id);
        const modelGuid = match(block, /model: \{fileID: \d+, guid: ([a-f0-9]{32}),/)[0];
        return {id, ...stats, kind, slotName, playable: playable.includes(kind), modelGuid};
    });
    assert.equal(new Set(entries.map(g => g.id)).size, entries.length);
    const categories = kinds.map((kind, id) => ({
        id, kind, ...label(['WeaponPL','WeaponEN'].map(key => strings(array(rules, key))[id]))
    }));
    return {
        categories,
        weapons: entries.filter(g => g.category < kinds.indexOf('Module')),
        modules: entries.filter(g => g.kind === 'Module'),
        utilities: entries.filter(g => g.kind === 'Utility')
    };
}

function players(gear, scene, lib, shoot, projectile, titan, specs, menu) {
    const names = Array.from(array(menu, 'names').matchAll(/T\("([^"]+)","([^"]+)"\)/g), m => label(m.slice(1)));
    const profiles = Array.from(specs.matchAll(/new\((\d+,\d+,\d+,\d+,\d+),"([^"]+)","([^"]+)"\)/g));
    size(names, 5, 'role names');
    size(profiles, 5, 'class specs');
    const starter = match(lib, /string Starter[^{]+\{([^}]+)\}/)[0];
    const roles = Array.from(match(lib, /enum FrontierRole\s*\{([^}]+)\}/)[0].matchAll(/(\w+)=(\d+)/g));
    guard(shoot, 'Mathf.Clamp(Mathf.Sqrt(Mathf.Max(.01f,basis.rate)/6f),.55f,1.35f)');
    guard(shoot, 'Mathf.Clamp(1f+(basis.damage*basis.rate-132f)/760f,.9f,1.14f)');
    guard(shoot, 'originalRate*p.cadence*2f*(titan?CycloneLaser.SpeedMultiplier:1f)');
    guard(lib, 'GearKind.Rifle => .8f, GearKind.SMG => .75f, _ => 1f');
    guard(lib, 'FrontierRole.Heavy && category == GearKind.Laser');
    return roles.map(([, role, key], id) => {
        assert.equal(id, +key);
        const [hp, speedPct, armor, duration, cooldown] = numbers(profiles[id][1]);
        const weapon = match(starter, new RegExp((id === 0 ? '_' : 'FrontierRole\\.' + role) + '\\s*=>\\s*"([^"]+)"'))[0];
        const w = gear.weapons.find(g => g.id === weapon);
        assert.ok(w?.playable, 'Invalid starter ' + weapon);
        const heavy = role === 'Heavy';
        const classScale = heavy ? 1 : field(shoot.replaceAll('=>', '='), 'FrontierRole\\.' + role);
        const cadence = clamp(Math.sqrt(w.rate / 6), .55, 1.35);
        const power = clamp(1 + (w.damage * w.rate - 132) / 760, .9, 1.14);
        const hit = field(projectile,'damage') * power / cadence * classScale * (heavy ? field(titan,'Power') : 1);
        const rate = field(scene,'fireRate') * 2 * cadence * ({SMG:.75, Rifle:.8}[w.kind] ?? 1)
            * (heavy ? field(titan,'SpeedMultiplier') : 1);
        return {
            id, role, ...names[id], hp, speed: field(scene,'moveSpeed') * speedPct / 100, armor,
            weapon, allowedKinds: heavy ? [w.kind,'Laser'] : [w.kind], classScale,
            hit: clean(hit), rate: clean(rate), dps: clean(hit * rate),
            power: {...label(profiles[id].slice(2)), duration, cooldown}
        };
    });
}

// One Move describes the original emitter. Width is an arc for Cut, a spread
// angle for Shot, the safe radius for Nova and the zone size for Blast/Dash.
function attacks(text) {
    return Array.from(text.matchAll(/\b(Cut|Nova|Dash|Shot|Blast|Bomb)\("([^"]+)",\s*"([^"]+)",([^)]+)\)/g),
        ([, kind, namePL, nameEN, args]) => {
            const values = args.split(',').map(s => s.trim().startsWith('Pattern.') ? s.trim().slice(8) : numeric(s.trim()));
            size(values, {Bomb:3,Shot:7}[kind] ?? 5, kind);
            let [reach,width,count,delay,power,angle,interval = 0] = values;
            let speed = 0, pattern = 'Disc';
            switch (kind) {
                case 'Cut': interval = .235; break;
                case 'Nova': interval = .42; break;
                case 'Shot': speed = width; width = angle; break;
                case 'Dash': speed = clean(reach / count); count = 1; break;
                case 'Bomb': delay = width; power = count; count = 1; width = 0; break;
                case 'Blast':
                    pattern = count;
                    count = pattern === 'Pool' ? 3 : pattern === 'Echo' ? 2 : 1;
                    interval = .51;
                    break;
            }
            return {kind, namePL, nameEN, reach, width, count, delay, power, speed, interval, pattern};
        });
}

function statTable(count, rank, weight, id) {
    return Array.from({length:count}, (_, step) => {
        const scale = [1,3,5,10][rank];
        const boss = rank === 3;
        const base = boss ? 2200 + 480 * step : round(f(
            f([64,92,145][weight] * f([1,1.65,2.45][rank])) * f(1 + f(f([.085,.10,.115][rank]) * step))));
        const ratio = boss ? f(f(.22) + f(f(.018) * step)) : f([0,.16,.4][rank]);
        const hp = base * scale * [1,.8,.8,.7][rank];
        const speed = [3.76,3.25,2.56,3.44][weight] * (1 + .024 * step) * (id === 13 ? .67 : 1);
        return {map:step+1, hp:clean(hp), armor:round(f(base * ratio)) * scale, speed:clean(speed)};
    });
}

function bestiary(catalog, agent, guide, count) {
    guard(catalog, 'hp=2200+480*step');
    guard(catalog, 'RoundToInt(hp*(.22f+.018f*step))');
    guard(catalog, '3=>10, 2=>5, 1=>3, _=>1');
    guard(catalog, '3=>.7f, 1 or 2=>.8f, _=>1f');
    guard(catalog, 'RoundToInt((spec.weight==0?64:spec.weight==1?92:145)*(spec.rank==0?1:spec.rank==1?1.65f:2.45f)*(1+(spec.rank==0?.085f:spec.rank==1?.10f:.115f)*step))');
    guard(catalog, 'RoundToInt(hp*(spec.rank==0?0:spec.rank==1?.16f:.4f))');
    guard(agent, 'Speed=(Weight switch {0=>3.76f,1=>3.25f,2=>2.56f,_=>3.44f})*(1+.024f*(Map-1))');
    guard(agent, 'if(Id==13)Speed*=.67f');
    guard(catalog, 'new(Style.Cut,pl,en,reach,arc,count,delay,power,0,.235f)');
    guard(catalog, 'new(Style.Nova,pl,en,reach,safe,count,delay,power,0,.42f)');
    guard(catalog, 'new(Style.Shot,pl,en,reach,angle,count,delay,power,speed,interval)');
    guard(catalog, 'new(Style.Blast,pl,en,reach,size,pattern==Pattern.Pool?3:pattern==Pattern.Echo?2:1,delay,power,0,.51f,pattern)');
    guard(catalog, 'new(Style.Dash,pl,en,reach,width,1,delay,power,reach/duration)');
    guard(catalog, 'new(Style.Bomb,pl,en,reach,0,1,delay,power)');
    const names = strings(array(guide, 'GuideNames'));
    const weapons = strings(array(guide, 'GuideWeapons'));
    const units = array(catalog, 'Units').split(/^\s*new\("/m).slice(1);
    return units.map((block, id) => {
        const [namePL, weaponPL, r, w] = match(block, /^([^"]+)","([^"]+)",(\d),(\d)/);
        const rank = +r, weight = +w;
        return {id, ...label([namePL, names[id]]), weaponPL, weaponEN:weapons[id],
            rank, weight, difficulty:['Standard','Elite','Epic','Boss'][rank],
            attacks: attacks(block), stats:statTable(count, rank, weight, id)};
    });
}

function variants(text) {
    // Strings are quoted (including apostrophes), and actions never nest.
    return array(text,'catalogue').split(/^\s*\{\s*$/m).slice(1).map(group => {
        const offers = group.split(/^\s*new\("/m).slice(1);
        return size(offers, 3, 'side missions per map').map((block, id) => {
            const actions = [];
            const rest = ('"' + block).replace(/new\(K\.(\w+),"([^"]+)","([^"]+)"(?:,(seconds:)?(-?\d+))?\)/g,
                (_, kind, namePL, nameEN, seconds, value) => {
                    actions.push({kind,namePL,nameEN,circuit:seconds ? 0 : +(value ?? 0),seconds:seconds ? +value : 0});
                    return '';
                });
            assert.ok(!rest.includes('new(K.'), 'Unsupported interaction in ' + rest);
            const names = strings(rest);
            assert.ok([2,4].includes(names.length), 'Invalid side mission text');
            return {id, ...label(names), actions, requestPL:names[2] ?? '', requestEN:names[3] ?? ''};
        });
    });
}

function travelText(travel, fn) {
    const body = match(travel, new RegExp('string ' + fn + '\\(int map\\)[^{]+\\{([^}]+)\\}'))[0];
    const rows = new Map();
    for (const [, k, pl, en] of body.matchAll(/(\d+|_)\s*=>\s*(?:T\()?"([^"]+)"(?:,"([^"]+)")?/g)) {
        rows.set(k === '_' ? 1 : +k, label([pl, en ?? pl]));
    }
    return rows;
}

function bossSpecials(phases) {
    guard(phases, 'echo==null?1.72f:1.85f,echo==null?1:2,1.77f,echo==null?19:12,interval:1.12f');
    guard(phases, 'integrity<=.33334f?2:integrity<=.66667f?1:0');
    guard(phases, 'second=new Move[]{a,k[0],k[1],k[2],k[3]}');
    guard(phases, 'third=new Move[]{b,k[0],k[1],a,k[2],k[3]}');
    return Array.from(array(phases,'all').matchAll(/new\((\d+),(.+?)\)/g), ([, key, body], i) => {
        assert.equal(+key, i+1);
        const [pl,en,cells,finalPL,finalEN,finalCells] = size(strings(body), 6, 'phase grid values');
        const common = {kind:'Blast', pattern:'BossGrid', reach:36, delay:1.77, speed:0, interval:1.12};
        return [
            {...common, ...label([pl,en]), cells, width:1.72, count:1, power:19},
            {...common, ...label([finalPL,finalEN]), cells:finalCells, echoCells:cells, width:1.85, count:2, power:12}
        ];
    });
}

// GantryGuard supplies combat bridge sectors. Surface generation and collision
// checks remain the responsibility of the Unreal level implementation.
function bridges(source) {
    const rows = new Map();
    for (const [, map, condition] of source.matchAll(/(\d+) => sector is ([^,]+),/g)) {
        const range = condition.match(/^>=(\d+) and <=(\d+) and not (\d+)$/);
        const sectors = range
            ? Array.from({length: +range[2] - +range[1] + 1}, (_,i) => i + +range[1]).filter(x => x !== +range[3])
            : condition.split(' or ').map(numeric);
        rows.set(+map, sectors);
    }
    assert.equal(rows.size,5);
    return rows;
}

function worldData({travel, colony, gantry, hud, contracts, balance, stories, conditions, phases, catalog, agent, enemies, count}) {
    const bridgeMap = bridges(gantry);
    guard(stories, 'int first=map==2?1:0');
    const titles = travelText(travel, 'Name');
    const desc = travelText(travel, 'Description');
    const indoor = match(conditions, /Indoor\(int map\)=>map is ([\d or]+);/)[0].split(' or ').map(Number);
    const accents = new Map(Array.from(travel.matchAll(/(\d+|_)\s*=> new Color32\(([\d,]+)\)/g),
        ([, k, v]) => [k === '_' ? 1 : +k, numbers(v)]));
    const goals = Array.from(array(contracts,'goals').matchAll(/\("([^"]+)","([^"]+)"\)/g));
    const side = variants(stories);
    const sectors = (key, a, b) => [strings(array(hud,a)),strings(array(hud,b)),
        ...Array.from(array(colony,key).matchAll(/new\[\]\{([^}]+)\}/g), m => strings(m[1]))];
    const pl = sectors('pl','Polish','Basin'), en = sectors('en','English','Desert');
    const names = new Map(Array.from(colony.matchAll(/T\("([^"]+)","([^"]+)"\)/g), m => [m[1], m[2]]));
    guard(colony, '1=>"Regent"');
    names.set('Regent','Regent');
    const bosses = array(catalog, 'Bosses').split(/^\s*new\(/m).slice(1);
    const specials = bossSpecials(phases);
    for (const list of [goals,side,pl,en,bosses,specials]) size(list, count, 'map records');
    guard(balance, 'return 300+100*step+10*step*step');
    guard(balance, 'boss=pool*15/100');
    guard(contracts, 'side?30+5*(map-1):50+10*(map-1)');
    guard(contracts, 'side?60+15*(map-1):100+25*(map-1)');
    guard(agent, 'Protection(FoeCatalog.RankHealth(1450,Rank),580*multiplier)');
    return bosses.map((body, i) => {
        const id = i+1;
        const [key,bossPL] = match(body, /^(\d+),\s*"([^"]+)"/);
        const bossId = +key;
        assert.equal(enemies[bossId].rank, 3, 'Boss rank');
        const {hp, armor} = enemies[bossId].stats[i];
        const killXP = 300 + 100*i + 10*i*i;
        const sectorNames = pl[i].map((name, j) => ({id:j+1, ...label([name,en[i][j]])}));
        const [_,missionPL,missionEN] = goals[i];
        return {
            id, ...titles.get(id), descriptionPL:desc.get(id).namePL, descriptionEN:desc.get(id).nameEN,
            accentRGBA:accents.get(id), indoor:indoor.includes(id),
            bossId, bossPL, bossEN:names.get(bossPL), hp, armor,
            sectors:sectorNames.length, sectorNames, bridgeSectors:bridgeMap.get(id) ?? [],
            missionPL, missionEN, mainXP:50+10*i, mainCredits:100+25*i,
            sideXP:30+5*i, sideCredits:60+15*i, killXP, bossXP:Math.floor(killXP * .15),
            initialSideMission:id === 2 ? 1 : 0, sideMissions:side[i], attacks:attacks(body), specials:specials[i],
            ...(id === 3 ? {press:{sector:5,namePL:'Prasa',nameEN:names.get('Prasa'),hp:5800,armor:2900,
                attacks:attacks(array(catalog,'Press'))}} : {})
        };
    });
}

// One chest roll on victory. Gear rolls are independent given the same grade.
// Rounded bonus = floor((maximum * threat + floor((12+threat)/2)) / (12+threat)).
// Common loses its bonus, Rare through Mythic gain theirs only if unlocked,
// Uncommon receives the remainder. Material draws are independent of chests.
function drops(rules, chest, lib, balance) {
    const firstMap = numbers(array(rules,'FirstMap')), firstLevel = numbers(array(rules,'FirstLevel'));
    const grades = match(lib, /enum Grade\s*\{([^}]+)\}/)[0].split(',').map(g => g.trim());
    const gradeNames = strings(array(chest,'Names'));
    const materialPL = strings(array(chest,'Polish')), materialEN = strings(array(chest,'English'));
    const thresholds = Array.from(chest.matchAll(/roll<(\d+)\?Grade\./g), m => +m[1]).concat(10000);
    guard(rules, 'GearBonus(int threat) => Bonus(threat,15)');
    guard(rules, '(maximum*(long)threat+(12L+threat)/2)/(12L+threat)');
    guard(rules, 'if(map<4)return Grade.Uncommon');
    guard(chest, 'ModulePercent+(bonus*7+7)/15');
    guard(chest, 'if(this.map<2');
    guard(chest, 'credits=Random.Range(100,1001)');
    guard(chest, 'Random.Range(1,6)');
    guard(balance, 'map<=1 ? 100');
    guard(balance, 'FoeDifficulty.Standard=>50,FoeDifficulty.Veteran=>65,FoeDifficulty.Elite=>75,_=>100');
    guard(rules, 'FoeDifficulty.Veteran=>1,FoeDifficulty.Elite=>3,FoeDifficulty.Epic=>5,FoeDifficulty.Boss=>8,_=>0');
    return {
        victoryChestPercent:field(rules,'VictoryChestPercent'), armorPercent:field(chest,'ArmorPercent'),
        weaponPercent:field(chest,'WeaponPercent'), modulePercent:field(chest,'ModulePercent'),
        premiumPercent:field(chest,'PremiumPercent'), creditsMin:100, creditsMax:1000, premiumMin:1, premiumMax:5,
        moduleFirstMap:2, moduleBonusMax:7, gearBonusMax:15, halfBonusThreat:12,
        threatPoints:{Standard:0,Veteran:1,Elite:3,Epic:5,Boss:8},
        firstMapMaterialPercent:100, materialPercent:{Standard:50,Veteran:65,Elite:75,Epic:100,Boss:100},
        materials:grades.map((_, id) => ({id, ...label([materialPL[id],materialEN[id]]),
            weight:thresholds[id] - (thresholds[id-1] ?? 0)})),
        grades:grades.map((nameEN,id) => {
            const base = {id, ...label([gradeNames[id],nameEN]), firstMap:firstMap[id], firstLevel:firstLevel[id]};
            if (id === 1) return {...base, remainder:true};
            const [weight, bonus] = id === 0 ? match(rules, /roll<(\d+)-Bonus\(threat,(\d+)\)/)
                : match(rules, new RegExp('Grade\\.' + nameEN + ',map,level\\).*?fromTop-=(\\d+)\\+Bonus\\(threat,(\\d+)\\)'));
            return {...base, weight:+weight, maxDelta:id ? +bonus : -bonus};
        })
    };
}

function build(load = name => read(path.join(assets, name))) {
    const sourceHashes = {};
    function source(name) {
        const text = load(name);
        sourceHashes[name] = createHash('sha256').update(text).digest('hex');
        return text;
    }
    const hangar = key => source('Campaign/Hangar/' + key + '.cs');
    const gear = key => source('FrontierGear/' + key + '.cs');
    const script = key => source('Campaign/Scripts/' + key + '.cs');
    const travel = hangar('MissionTravel'), count = field(travel, 'MapCount');
    const balance = hangar('MissionBalance'), catalog = gear('FoeCatalog'), agent = gear('FoeAgent');
    const lib = gear('GearLibrary'), rules = gear('LootRules');
    const scene = source('Scenes/Mapa_2_Hangar.unity');
    const gantry = hangar('GantryGuard');
    const bag = gear('GearBag');
    guard(bag, 'bag.Add(GearLibrary.Starter(bag.role),Grade.Common)');
    guard(bag, 's.rate*=GearLibrary.RateScale(def.category)');
    guard(balance, 'FoeDifficulty.Boss=>0, FoeDifficulty.Epic=>17, FoeDifficulty.Elite=>9, FoeDifficulty.Veteran=>7, _=>5');
    const items = equipment(source('FrontierGear/Resources/GearLibrary.asset'), lib, rules);
    const classes = players(items, scene, lib, script('WeaponShooting'), script('ProjectileMovement'),
        source('Campaign/Scout/CycloneLaser.cs'), source('FrontierLobby/ClassPower.cs') + '\n' + hangar('HeavyPilot'), gear('OutfitMenu'));
    const enemies = bestiary(catalog, agent, gear('Bestiary'), count);
    const maps = worldData({
        travel, gantry, colony:hangar('ColonyPath'), hud:hangar('MissionHud'), contracts:hangar('MissionContracts'),
        balance, stories:hangar('MissionVariants'), conditions:hangar('CampaignConditions'),
        phases:gear('BossPhases'), catalog, agent, enemies, count
    });
    const data = {
        schemaVersion:1, maps, classes, ...items, enemies,
        gantry:{rise:field(gantry,'Rise'),half:field(gantry,'Half'),low:field(gantry,'Low'),high:field(gantry,'High'),
            galleryDepth:field(gantry,'GalleryDepth'),galleryEnd:field(gantry,'GalleryEnd')},
        xpWeights:{Standard:5,Veteran:7,Elite:9,Epic:17,Boss:0},
        bossPhases:{integrityThresholds:[.66667,.33334], rotations:[[0,1,2,3],[4,0,1,2,3],[5,0,1,4,2,3]]},
        loot:drops(rules, gear('RoundLoot'), lib, balance),
        progression:{maxLevel:field(scene,'maxLevel'),firstLevelThreshold:field(scene,'firstLevelThreshold'),
            thresholdGrowthPercent:field(scene,'thresholdGrowthPercent')},
        sourceHashes
    };
    validate(data);
    return data;
}

function validate(data) {
    const {maps, classes, enemies, weapons, modules, utilities, loot} = data;
    size(maps,16,'maps'); size(classes,5,'classes'); size(enemies,26,'enemies');
    size(weapons,53,'weapons'); size(modules,124,'modules'); size(utilities,63,'utilities');
    size(loot.grades,6,'grades');
    assert.equal(loot.materials.reduce((sum,m) => sum + m.weight, 0), 10000);
    for (const [k,v] of Object.entries(loot)) {
        if (k.endsWith('Percent') && typeof v === 'number') assert.ok(v >= 0 && v <= 100, k);
    }
    const moves = [];
    for (const [i,m] of maps.entries()) {
        assert.equal(m.id, i+1);
        assert.ok(m.namePL && m.nameEN && m.bossPL && m.bossEN && m.missionPL && m.missionEN, 'Incomplete map ' + m.id);
        assert.ok(m.bridgeSectors.every(s => Number.isInteger(s) && s >= 1 && s < m.sectors));
        size(m.accentRGBA,4,'accent');
        assert.equal(m.sectors, [5,5,10,6,6][i] ?? Math.min(12, i+3));
        size(m.sectorNames,m.sectors,'sectors');
        assert.ok(m.hp > (maps[i-1]?.hp ?? 0) && m.armor > (maps[i-1]?.armor ?? 0));
        size(m.sideMissions,3,'side missions');
        moves.push(...size(m.attacks,4,'boss moves'), ...size(m.specials,2,'special moves'));
    }
    moves.push(...size(maps[2].press.attacks,2,'press moves'));
    for (const unit of enemies) {
        size(unit.stats,maps.length,'enemy stats');
        assert.ok(unit.stats.every(s => s.hp > 0 && s.armor >= 0 && s.speed > 0), unit.namePL);
        moves.push(...size(unit.attacks,unit.rank === 3 ? 0 : 2,'attacks'));
    }
    for (const key of ['namePL','nameEN']) assert.equal(new Set(moves.map(m => m[key])).size,moves.length);
    for (const move of moves) {
        assert.ok(move.power > 0 && move.delay > 0 && move.reach > 0 && Number.isInteger(move.count)
            && move.count >= 1 && move.width >= 0 && move.speed >= 0, move.namePL);
    }
    for (const p of classes) {
        assert.ok(p.hp > 0 && p.speed > 0 && p.rate > 0 && p.dps > 0 && p.hit > 0);
        assert.ok(Math.abs(p.hit * p.rate - p.dps) < .001);
    }
    JSON.stringify(data, (key,v) => {
        assert.ok(v !== undefined && (typeof v !== 'number' || Number.isFinite(v)), 'Invalid field ' + key);
        return v;
    });
}

function main(args) {
    assert.ok(!args.length || (args.length === 1 && args[0] === '--check'), 'Usage: node MigrateData.cjs [--check]');
    const data = build();
    const text = JSON.stringify(data,null,2) + '\n';
    if (args.length) {
        if (read(output) !== text) throw new Error('Campaign.json differs from Unity inputs. Review and run MigrateData.cjs.');
    } else {
        fs.mkdirSync(path.dirname(output), {recursive:true});
        fs.writeFileSync(output,text);
    }
    console.log((args.length ? 'Verified' : 'Exported') + ' Campaign.json',
        data.maps.length, 'maps,', data.classes.length, 'classes,', data.weapons.length, 'weapons,', data.enemies.length, 'species');
}

module.exports = {build,validate,read,assets,output};
if (require.main === module) main(process.argv.slice(2));
