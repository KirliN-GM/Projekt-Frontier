// Skrypt archiwalny dla af5df15. Obecny raport generuje node Dokumentacja/Symulacja.cjs wyniki 200.
// Uruchom z katalogu repozytorium poleceniem node Dokumentacja/Balans.cjs
// Model referencyjny. Czyta parametry broni i sceny, pozostałe reguły odtwarza z C#.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const asset = file => fs.readFileSync(path.join(__dirname, '../Project Frontier/Assets', file), 'utf8');
const read = (file, key) => {
  const match = file.match(new RegExp('^\\s*' + key + ': ([-.\\d]+)', 'm'));
  assert.ok(match, key);
  return Number(match[1]);
};
const scene = asset('Scenes/Mapa_2_Hangar.unity');
const baseRate = read(scene, 'fireRate');
const shot = Number(asset('Campaign/Scripts/ProjectileMovement.cs').match(/float damage\s*=\s*([\d.]+)/)[1]);
const baseXp = read(scene, 'firstLevelThreshold');
const xpFactor = 1 + read(scene, 'thresholdGrowthPercent') / 100;
const maxLevel = read(scene, 'maxLevel');
assert.deepEqual([baseRate, shot, baseXp, xpFactor, maxLevel], [5, 25, 100, 1.08, 100]);
const gear = asset('FrontierGear/Resources/GearLibrary.asset').split(/^  - id: /m).slice(1)
  .map(block => ({id: block.split(/\r?\n/)[0], ...Object.fromEntries(
    [...block.matchAll(/^\s*(category|range|damage|rate|level): ([\d.]+)/gm)].map(([,k,v]) => [k, +v])
  )})).filter(g => [0,1,2,5,7].includes(g.category));
const classes = [
  ['Zwiadowca','Horizon',90,5,[2]], ['Szturmowiec','Vektor',120,15,[1]],
  ['Medyk','Mica',100,10,[0]], ['Technik','Atlas',110,20,[5]], ['Tytan','Cyclone',160,0,[5,7]]
];
const clamp = (x, low, high) => Math.min(high, Math.max(low, x));
const round = x => x % 1 === .5 ? 2 * Math.round((x - .5) / 2) : Math.round(x);
const f = Math.fround;
const dec = x => x.toFixed(2).replace('.', ',');
const table = (heading, rows) => {
  console.log('\n' + heading);
  for (const row of rows) console.log('| ' + row.join(' | ') + ' |');
};
// FoeCatalog.BaseDefense używa float i RoundToInt, również na progach połówkowych.
function boss(map) {
  const n = map - 1, hp = 2200 + 480*n;
  const plating = round(f(hp * f(f(.22) + f(f(.018) * n))));
  return {hp: 10*hp, plating: 10*plating, total: 10*(hp + plating)};
}
function foe(map, rank) {
  const hp = round(f(f([64,92,145][rank] * f([1,1.65,2.45][rank])) *
    f(1 + f(f([.085,.10,.115][rank]) * (map-1)))));
  const armor = round(f(hp * f([0,.16,.4][rank])));
  return (hp * (rank ? .8 : 1) + armor) * [1,3,5][rank];
}
assert.deepEqual([boss(1).total,boss(14).total,boss(15).total], [26840,122720,131300]);
const levelCosts = Array.from({length:maxLevel-1}, (_,i) => round(baseXp * xpFactor**i));
const level = xp => {
  for (let i=0; i<levelCosts.length; i++) if ((xp -= levelCosts[i]) < 0) return i+1;
  return maxLevel;
};
let xp = 0, combat = 0, credits = 0;
const maps = Array.from({length:15}, (_,n) => {
  const map = n+1, kills = 300 + 100*n + 10*n*n, quests = 80 + 15*n, kr = 160 + 40*n;
  const start = level(xp);
  xp += kills + quests;
  credits += kr;
  combat += kills;
  return {map, start, end: level(xp), kills, quests, kr, xp, boss: boss(map)};
});
// Referencyjna obsada układu. Różnice z prób w Unity są w Balans.md.
function population(map) {
  if (map === 1) return [18,4,2];
  if (map === 2) return [38,13,6];
  const sectors = map === 3 ? 10 : map <= 5 ? 6 : Math.min(12,map+2);
  let total=1, elite=1, epic=0; // jeden wartownik elitarny przed bossem
  for (let s=1; s<sectors; s++) {
    if (map===3 && s===5) { total+=2; epic+=2; continue; }
    const fork = map>=6 ? s%3===0 : map===3 ? s===3 || s===7 : map===4 ? s===3 || s===4 : s===4;
    total += 2*((s===1 ? 4 : s===2 ? 5 : 6) + Number(fork));
    elite+=2;
    if (s%2===0) epic+=2;
  }
  return [total-elite-epic,elite,epic];
}
let materials = 0;
table('Mapa | zwykli | elita | epicy | z bossem | zagrożenie | oczekiwane materiały z walki i pomocy', maps.map(m => {
  const [common, elite, epic] = population(m.map);
  m.threat = 8 + Math.ceil((elite*3+epic*5)/(m.map===1 ? 1 : 2));
  const amount = (m.map===1 ? common+elite : common*.5+elite*.75) + epic + 1
    + (m.map>=4 ? 5 : 0) + (m.map===13 ? 20 : 0);
  materials += amount;
  return [m.map,common,elite,epic,common+elite+epic+1,m.threat,dec(amount)];
}));
table('Materiały przed fragmentami | złom | stopy | obwody | rdzenie | kryształy | antymateria z fragmentami',
  [[materials,...[.54,.25,.10,.07,.029].map(x => materials*x),materials*.011+3].map(dec)]);
table('Mapa | PŻ + osłona | suma | PD walki | boss | PD zadań | KR zadań | PD razem narastająco | poziomy',
  maps.map(m => [m.map, m.boss.hp+' + '+m.boss.plating, m.boss.total, m.kills, Math.floor(m.kills*.15),
    m.quests,m.kr,m.xp,m.start+' → '+m.end]));
console.log({combat, xp, credits, expectedKR: credits + 550*maps.length, solo: level(combat), partial: level(maps.reduce((sum,m) =>
  sum + Math.floor(m.kills*.15) + 50 + 10*(m.map-1),0))});
table('Próg | PD łącznie | dodatkowe pełne zwycięstwa na 15', [30,35,40,50,100].map(l => {
  const need = levelCosts.slice(0,l-1).reduce((a,b) => a+b);
  return [l, need, Math.max(0, Math.ceil((need - xp) / 3950))];
}));
const profiles = classes.map(([name,id,hp,armor,kinds]) => {
  const w = gear.find(g => g.id === id);
  const titan = name === 'Tytan';
  const base = clamp(Math.sqrt(w.rate / 6),.55,1.35);
  const power = clamp(1 + (w.damage*w.rate-132)/760,.9,1.14);
  const hit = shot * power / base * (titan ? .55 : 1);
  const rate = baseRate*2 * base * ([.75,.8][w.category] ?? 1) * (titan ? 2.5 : 1);
  const ttk = (life, multiplier=1, cadence=1) => (Math.ceil(life/(hit*multiplier))-1)/(rate*cadence);
  const ehp = hp / (1 - armor/100);
  return {name,id,kinds,range:w.range,ehp,hit,rate,dps:hit*rate,ttk};
});
table('Klasa | broń | zasięg | EHP 1 | EHP wejście 15 | trafienie | na s | DPS | TTK 1, 7, 14, 15 | TTK 15 epicka +6 i montaż 2 | 60% czasu',
  profiles.map(p => {
    const tuned = p.ttk(boss(15).total,1.24*1.09,1.09);
    return [p.name,p.id,p.range,...[p.ehp,p.ehp*1.02**(maps.at(-1).start-1),p.hit,p.rate,p.dps,
      ...[1,7,14,15].map(m => p.ttk(boss(m).total)),tuned,tuned/.6].map(dec)];
  }));
table('Mapa | ranga | suma | TTK w kolejności klas', [1,8,15].flatMap(m => [0,1,2].map(rank =>
  [m,rank,dec(foe(m,rank)),...profiles.map(p => dec(p.ttk(foe(m,rank))))])));
function loot(t) {
  const bonus = max => Math.floor((max*t + Math.floor((12+t)/2))/(12+t));
  const b = bonus(15), armor = (40+b)/100, gun = (30+b)/100, mod = (8+Math.floor((b*7+7)/15))/100;
  const common = (2500-bonus(1500))/10000, rare = (1300+bonus(1000))/10000;
  const epic = (500+bonus(700))/10000, legendary = (170+bonus(330))/10000;
  const uncommon = 1-common-rare-epic-legendary;
  return {armor,gun,mod,legendary,grades:[common,uncommon,rare,epic,legendary]};
}
table('Zagrożenie | pancerz | broń | moduł | klasy jakości (%) | skrzynie na slot legendarny | sześć slotów', [8,12,40,68,80].map(t => {
  const l = loot(t), slot = 18/(l.legendary*l.armor);
  return [t,...[l.armor,l.gun,l.mod,...l.grades].map(p => dec(100*p)),dec(slot),dec(slot*2.45)];
}));
const reference = loot(maps.at(-1).threat);
const choices = (p,l) => {
  const available = gear.filter(w => w.level <= l);
  return [available.filter(w => p.kinds.includes(w.category)).length, available.length];
};
table('Klasa | kwalifikujące się modele | szansa zgodnej broni (%) | legendarnej (%) | brak zgodnej przez 15 map (%)',
  profiles.map(p => {
    const [n,d] = choices(p, maps.at(-1).end);
    const chance = reference.gun*n/d;
    const none = maps.reduce((q,m) => {
      const [a,b] = choices(p,m.end);
      return q * (1-loot(m.threat).gun*a/b);
    },1);
    return [p.name,n+'/'+d,...[chance,chance*reference.legendary,none].map(x => dec(100*x))];
  }));
const late = maps.filter(m => m.map>=13 && m.end>=25);
const none = late.reduce((q,m) => q*(1-loot(m.threat).legendary),1);
const noItem = late.reduce((q,m) => {
  const l = loot(m.threat);
  return q*(1-l.legendary*(1-(1-l.gun)*(1-l.armor)*(1-l.mod)));
},1);
console.log({legendaryGrade:dec(100*(1-none)),legendaryItem:dec(100*(1-noItem))});
const glacier = asset('FrontierGear/FoeCatalog.cs').match(/Blast\("[^"]+","Glacier split",[^,]+,[^,]+,Pattern.Glacier,[^,]+,([\d.]+)/);
assert.ok(glacier, 'Brak ataku Strażnika Szronu');
table('Faza | siła ataku lodowca | ile bezpośrednich trafień do porażki na poz. 40',
  [0,1,2].map(phase => {
    const damage = Number(glacier[1])*(1+.055*14)*(1+.04*phase);
    return [phase+1,dec(damage),...profiles.map(p => Math.ceil((p.ehp*1.02**39)/damage))];
  }));
function bill(limit) {
  const materials = [0,0,0,0,0,0];
  let kr=0;
  [12,10,16,20,24,28].forEach((base,site) => {
    for(let n=site===0?1:0; n<limit; n++) {
      const total = base + 4*n + (site===0 ? n*n : Math.floor((n*n+1)/2));
      kr += 8*base + n*(50+9*n);
      const extras = [n>=3 ? Math.floor(total*24/100) : 0, n>=6 ? Math.floor(total*9/100) : 0,
        n>=10 ? Math.floor(total*35/1000) : 0,n>=14 ? Math.max(1,Math.floor(total*8/1000)) : 0,n>=17 ? 1 : 0];
      materials[0] += total;
      extras.forEach((v,i) => { materials[0] -= v; materials[i+1] += v; });
    }
  });
  return [limit,kr,...materials,materials.reduce((a,b) => a+b)];
}
table('Poziom bazy | KR | 6 materiałów | łącznie', [1,3,4,5,6,10,15,20].map(bill));
assert.deepEqual([combat, xp, credits, level(xp), materials], [25150,27925,6600,41,980.5]);
assert.equal(reference.legendary,.0451);
assert.deepEqual(profiles.map(p => dec(p.dps)),['231,58','200,00','187,65','285,00','391,88']);
assert.deepEqual(bill(20), [20,207884,10168,3544,1235,400,53,18,15418]);
