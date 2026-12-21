// node Dokumentacja/Symulacja.cjs [katalog CSV i raportu] [liczba profili na klasę]
// Jedna kampania to kolejne mapy 1–15. Model porównawczy bez uruchamiania Unity.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const out = process.argv[2] || path.resolve('wyniki');
const samples = Number(process.argv[3] || 200);
assert.ok(Number.isInteger(samples) && samples > 0);
fs.mkdirSync(out, {recursive:true});
const asset = s => fs.readFileSync(path.join(__dirname,'../Project Frontier/Assets',s),'utf8');
const number = (src,key) => +src.match(new RegExp('\\b'+key+'\\s*[=:]\\s*([\\d.]+)'))[1];
const clamp = (x,lo,hi) => Math.min(hi, Math.max(lo,x));
const round = x => x % 1 === .5 ? 2 * Math.round((x-.5)/2) : Math.round(x);
const f = Math.fround;
const SEED = 16122026;
// Mulberry32. Osobne strumienie walki, profilu i skrzyni. Restart pojedynku nie
// wpływa na następną mapę, przedmioty ani na profil umiejętności.
function stream(seed) {
  let a = (seed^SEED) >>> 0;
  return () => {
    a = (a+0x6d2b79f5)|0;
    let t = Math.imul(a^(a>>>15),1|a);
    t = t+Math.imul(t^(t>>>7),61|t)^t;
    return ((t^(t>>>14))>>>0)/4294967296;
  };
}
const scene = asset('Scenes/Mapa_2_Hangar.unity');
const baseRate = number(scene,'fireRate');
const shot = number(asset('Campaign/Scripts/ProjectileMovement.cs'),'damage');
const xp0 = number(scene,'firstLevelThreshold'), xpPct = number(scene,'thresholdGrowthPercent');
const costs = Array.from({length:number(scene,'maxLevel')-1},(_,i) =>
  round(xp0*(1+xpPct/100)**i));
function level(xp) {
  for (let i=0;i<costs.length;i++) if ((xp-=costs[i])<0) return i+1;
  return costs.length+1;
}
const gear = asset('FrontierGear/Resources/GearLibrary.asset').split(/^  - id: /m).slice(1)
  .map(block => ({id:block.split(/\r?\n/)[0], ...Object.fromEntries(
    [...block.matchAll(/^\s*(category|slot|range|damage|rate|level): ([\d.]+)/gm)].map(([,k,v])=>[k,+v])
  )}));
const weapon = asset('Campaign/Scripts/WeaponShooting.cs');
const titan = asset('Campaign/Scout/CycloneLaser.cs');
const abilities = asset('Campaign/Hangar/FrontierAbilities.cs');
const wave = number(abilities,'WaveDamage'), orb = number(abilities,'OrbDamage');
const waveCD = number(weapon,'WaveCooldown'), orbCD = number(weapon,'OrbCooldown');
const burst = number(titan,'BurstMultiplier');
const scales = [...weapon.matchAll(/FrontierRole\.(?:Scout|Assault|Medic|Technician)\s*=>\s*([\d.]+)f/g)]
  .map(m=>+m[1]).concat(number(titan,'Power'));
const specs = [...(asset('FrontierLobby/ClassPower.cs')+'\n'+asset('Campaign/Hangar/HeavyPilot.cs'))
  .matchAll(/new\((\d+),(\d+),(\d+),(\d+),(\d+),"/g)].map(m=>m.slice(1).map(Number));
const classes = [
  ['Zwiadowca','Horizon',[2],1], ['Szturmowiec','Vektor',[1],0], ['Medyk','Mica',[0],1],
  ['Technik','Atlas',[5],2], ['Tytan','Cyclone',[5,7],2]
].map(([name,id,kinds,weight],role)=>{
  const w = gear.find(g=>g.id===id);
  const c = clamp(Math.sqrt(w.rate/6),.55,1.35);
  const hit = shot*clamp(1+(w.damage*w.rate-132)/760,.9,1.14)/c;
  const rate = baseRate*2*c*([.75,.8][w.category]??1)*(role===4?number(titan,'SpeedMultiplier'):1);
  const [hp,speed,armor,duration,cd] = specs[role];
  return {role,name,id,kinds,weight,hp,speed:speed*.05,armor,duration,cd,rate,hit};
});
assert.deepEqual(classes.map(p=>round(p.hit*scales[p.role]*p.rate*100)),[23853,25500,25802,24225,24225]);

// Zestawy technik, tempo, zasięg i siła pochodzą bezpośrednio z FoeCatalog.cs.
const catalog=asset('FrontierGear/FoeCatalog.cs');
function moves(src) {
  return [...src.matchAll(/\b(Cut|Nova|Dash|Shot|Blast|Bomb)\("[^"]*",\s*"[^"]*",([^)]+)\)/g)].map(([,kind,args])=>{
    let [reach,width,count,delay,power,angle,interval]=args.split(',').map(s=>s.includes('Pattern.')?s.trim().slice(8):parseFloat(s));
    let speed=0, pattern='';
    if (kind==='Blast') {
      pattern=count;
      count=pattern==='Pool'?3:pattern==='Echo'?2:1;
      interval=.51;
    }
    if (kind==='Bomb') { delay=width; power=count; count=1; width=0; }
    if (kind==='Dash') { speed=reach/count; count=1; }
    if (kind==='Cut') interval=.235;
    if (kind==='Nova') interval=.42;
    if (kind==='Shot') { speed=width; width=angle; }
    return {kind,reach,width,count,delay,power,speed,pattern,interval:interval||0};
  });
}
const [head,encounters] = catalog.split('Encounter[] Bosses=');
const units = head.split(/^        new\("/m).slice(1).map((src,id)=>{
  const [,rank,weight] = src.match(/^[^"]*","[^"]*",(\d),(\d)/);
  return {id,rank:+rank,weight:+weight,kit:moves(src)};
});
const bosses=encounters.split('Move[] Press=')[0].split(/^        new\(/m).slice(1,16).map(src=>{
  const id=parseInt(src,10), kit=moves(src);
  assert.equal(kit.length,4);
  const second={kind:'Blast',reach:36,width:1.72,count:1,delay:1.77,power:19,pattern:'Special',interval:1.12};
  const third={...second,width:1.85,count:2,power:12};
  return {...units[id],kit,rotations:[kit,[second,...kit],[third,kit[0],kit[1],second,kit[2],kit[3]]]};
});
const press={...units[19],kit:moves(encounters.split('Move[] Press=')[1]),press:true};
assert.equal(units.length,26);
assert.equal(bosses.length,15);
assert.ok(units.every(u=>u.rank===3 || u.kit.length===2));
function durability(u,map,post) {
  const step=map-1, r=u.rank;
  if (r===3) {
    const hp=2200+480*step;
    const plate=round(f(hp*f(f(.22)+f(f(.018)*step))));
    return hp*(post?7:10)+plate*10;
  }
  if (u.press) return (1450*.8+580)*5;
  const hp=round(f(f([64,92,145][u.weight]*f([1,1.65,2.45][r]))*f(1+f(f([.085,.10,.115][r])*step))));
  const plate=round(f(hp*f([0,.16,.4][r])));
  return (hp*(r ? .8 : 1)+plate)*[1,3,5][r];
}
assert.deepEqual([durability(bosses[0],1,true),durability(bosses[14],15,true)],[20240,104540]);

// Liczebność z kontroli Frontier / Population w Unity. Khepri ma także wariant z eskortą.
const counts=[25,58,98,60,58,84,96,110,122,132,134,134,134,134,134];
const robots=[20,17,78,18,17,25,77,88,37,106,40,107,107,40,40];
const upper=[0,0,0,0,0,0,0,0,0,0,0,20,6,10,8];
const enc=asset('FrontierGear/FoeEncounters.cs');
const mixes=[...enc.split('Planets =')[1].split('};')[0].matchAll(/new\[\]\{([^}]+)\}/g)].map(m=>m[1].split(',').map(Number));
const fauna=[[1,3,5,8,9,12,13,15,18],[0,6,14,16],[4,7,17]];
const bots=[[23,25],[21,24],[19,22]];
const bridges=[[],[1,2,3,4,5,6,7,9,10,11],[3,6,9],[2,4,7,9,11],[2,5,7,10]];
function population(map,escort=false) {
  const n=map-1,boss=bosses[n],indoor=robots[n]>counts[n]/2;
  const squads=new Map();
  let total=1+(map===3?1:0)+(escort?2:0),machines=+(boss.id>=19)+(map===3?1:0)+(escort?1:0);
  function put(unit,group) {
    if (!group || !squads.has(group)) squads.set(group||-squads.size-1,[unit]);
    else squads.get(group).push(unit);
  }
  function post(id,group,up=false) {
    const rank=units[id].rank;
    const bot=Math.floor(((++total)*(indoor?8:3)+5)/10)>machines;
    if (bot) machines++;
    if (up || bot!==(id>=19)) {
      const pool=(up?(bot?[[25],[21,24],[19,22]]:[[18,3,9,1],[6,14,16],[4,17]]):(bot?bots:fauna))[rank];
      id=pool[((bot?machines:total-machines)+map+id)%pool.length];
    }
    put(up?{...units[id],upper:true}:units[id],group);
  }
  function partner(id,g,i) {
    const rank=units[id].rank;
    const pool=(id>=19?fauna:bots)[rank===3?1:rank];
    post(pool[(map+i)%pool.length],g?g+16:0);
  }
  if (map<3) {
    const area=enc.split(map===1?'Decks =':'Canyon =')[1].split('};')[0];
    let i=0;
    for (const [,id,g] of area.matchAll(/\((\d+),(\d+)\)/g)) {
      post(+id,+g);
      if (map===2) partner(+id,+g,i++);
      if (escort && i===14) { put(units[3],0); put(units[25],0); }
    }
    if (map===2) partner(boss.id,0,i);
  } else {
    const sectors=map===3?10:map<=5?6:Math.min(12,map+2);
    for (let s=1;s<sectors;s++) {
      if (map===3 && s===5) { put(press,0); continue; }
      const fork=map>=6?s%3===0:map===3?s===3 || s===7:map===4?s===3 || s===4:s===4;
      // Na mapie 10 jeden odrzucony punkt. Przybliżamy jego położenie ostatnim sektorem.
      const k=(s===1?4:s===2?5:6)+Number(fork)-Number(map===10 && s===11);
      const epic=s%2===0;
      const size=Math.min(3+(map+s)%3,k-Number(epic));
      for (let i=0;i<k;i++) {
        const group=i<size?s:0;
        const pick=group && i===Math.floor(size/2)?4+s%2:epic && i===k-1?6+(s/2)%2:(s+i)%4;
        const id=mixes[map-3][pick];
        post(id,group,i<2 && bridges[Math.max(0,map-11)].includes(s));
        partner(id,group,s*7+i);
      }
      if (s===sectors-1 || map===3 && s===4) partner(s===sectors-1?boss.id:19,0,s*7+k);
    }
  }
  put(boss,0);
  const waves=[...squads.values()].map(s=>s.sort((a,b)=>a.rank-b.rank));
  const all=waves.flat();
  assert.deepEqual([all.length,all.filter(u=>u.id>=19).length,all.filter(u=>u.upper).length],
    [counts[n]+(escort?2:0),robots[n]+(escort?1:0),upper[n]],'Mapa '+map);
  const ranks=[0,1,2].map(r=>all.filter(u=>u.rank===r).length);
  const [normal,elite,epic]=ranks;
  const threat=8+Math.ceil((3*elite+5*epic)/(map===1?1:2));
  const weight=5*normal+9*elite+17*epic;
  return {waves,ranks,threat,weight};
}
const maps=counts.map((_,n)=>population(n+1));
const convoy=population(2,true);

// Bohater w trakcie mapy. Niezależne zdarzenia walki zbieramy w krokach po 100 ms.
// Stosujemy oznaczenia obszarów, czas dolotu i rozrzut zgodne z FoeCombat.
// Zamiast geometrii 3D oceniamy odległość potrzebną do opuszczenia oznaczenia.
const DT=.1;
function strike(a,p,now,random,pressure) {
  const {u,phase}=a, boss=u.rank===3;
  const kit=boss?u.rotations[phase]:u.kit;
  let m=kit[a.cursor++%kit.length];
  if (u.upper && !['Shot','Blast'].includes(m.kind)) m=kit.find(x=>x.kind==='Shot'||x.kind==='Blast');
  const {kind,count,width,reach,interval}=m;
  const dist=kind==='Cut'?reach*.75:kind==='Nova'?reach*.72:kind==='Bomb'?reach*.55:
    kind==='Dash'?reach*.65:Math.min(reach*.74,boss?14:9.5);
  const t=m.delay*(1-.09*phase);
  const flight=m.speed?dist/m.speed:0;
  const delay=t+flight;
  const gap=(boss?1.16-.19*phase:u.rank===2?1.37:u.rank===1?1.66:1.96)*Math.max(.72,1-.022*p.n);
  a.ready=now+t+(count-1)*interval+Math.max(gap,flight)+(kind==='Dash'?flight:0);
  const pressureScale=u.rank<2?.82+.13*Math.min(1,p.n/9):1;
  const damage=m.power*(1+.055*p.n)*(1+.04*phase)*pressureScale;
  const skill=p.skill;
  const late=random()<(boss ? .01+.04*(1-skill):.06+.09*(1-skill))+.025*(pressure-1);
  const reaction=.14+.16*(1-skill)+.13*random()+(late ? .65+.7*random():0);
  const speed=p.speed*(p.role===1 && now<p.active?1.35:1)*(.68+.32*random());
  const sign=random()<.5?-1:1;
  let dodge=false;
  for (let i=0;i<count;i++) {
    const after=delay+interval*i;
    const d=Math.max(0,after-reaction)*speed;
    let hit;
    if (kind==='Shot') {
      const angle=(i-(count-1)*.5)*width*Math.PI/180;
      hit=Math.abs(d*sign*Math.cos(angle)-dist*Math.sin(angle))<=.44+(boss ? .23:u.id===7 ? .36:u.id===22 ? .125:.156);
    } else if (kind==='Dash') hit=d<=Math.max(width,[.93,1.04,1.24,2.24][u.weight]);
    else if (kind==='Blast') hit=d<=width*(m.pattern==='Echo' && i?1.77:1);
    else hit=dist+d<=reach && (kind!=='Nova'||dist+d>=width);
    if (!hit) continue;
    const at=now+after;
    if (!dodge && at>=p.dodgeReady && after>reaction && random()<.58+.35*skill) {
      // Unik 1 s. Kolejna próba dopiero po odnowieniu, także przy nakładających się salwach.
      p.dodgeAt=Math.max(now+reaction,at-.35);
      p.dodgeReady=p.dodgeAt+8;
      dodge=true;
    }
    a.events.push({at,damage});
  }
  if (kind==='Bomb') a.suicide=now+delay;
  p.cue=now+(pressure>1 ? .47 : .32);
  p.attacks++;
}
function sortie(cfg,map,index,post,escort,skill) {
  const n=map-1, layout=escort?convoy:maps[n];
  const {waves,weight,threat}=layout;
  const budget=300+100*n+10*n*n,side=30+5*n;
  const xpBefore=n*300+50*n*(n-1)+10*n*(n-1)*(2*n-1)/6+80*n+15*n*(n-1)/2;
  const rankAtStart=level(xpBefore);
  const rankAtEnd=level(xpBefore+budget+side+50+10*n);
  const key=1+map+index*32;
  const dice=stream(0x7000000+key);
  const droneAt=13+Math.floor(dice()*12)+(17+Math.floor(dice()*12))*.55;
  const incidents=[droneAt,droneAt+36+Math.floor(dice()*23)];
  incidents.push(incidents[1]+36+Math.floor(dice()*23));
  const heal=incidents.splice(Math.floor(dice()*3),1)[0],shield=incidents[Math.floor(dice()*2)];
  const p={...cfg,n,skill,active:0,ready:0,cue:0,dodgeReady:0,dodgeAt:-5,attacks:0};
  const heavy=cfg.role===4, medic=cfg.role===2;
  const hit=p.hit*(post?scales[p.role]:heavy ? .55:1);
  let mx=p.hp*1.02**(rankAtStart-1),hp=mx;
  let deaths=0,bossDeaths=0,now=0,fight=0,bossTime=0,lastDuel=0,blocked=0,weighted=0;
  let waveAt=0,orbAt=0,immune=0,charge=0,aid=0,serum=45,helped=false;
  let misses=0,hits=0,received=0,insideUntil=0;
  function levelUp() {
    const xp=Math.floor(((budget-Math.floor(budget*.15))*weighted+Math.floor(weight/2))/weight);
    const next=p.hp*1.02**(level(xpBefore+xp+(helped?side:0))-1);
    hp*=next/mx;
    mx=next;
  }
  for (let j=0;j<waves.length;j++) {
    const boss=j===waves.length-1;
    if (j===Math.floor(waves.length/2)) {
      helped=true;
      levelUp();
      if (map>=4) hp=Math.min(mx,hp+35);
    }
    if (map===8 && helped && j%5===0) hp=Math.min(mx,hp+18);
    if (boss && [6,10,14].includes(map)) immune=now+(map===14?6:3);
    const pack=waves[j].map(u=>({u,max:durability(u,map,post),dead:false}));
    let live=pack.length,attempt=0;
    const grouped=live>1;
    while (live>0) {
      if (++attempt>40) { blocked=1;break; }
      const random=stream(0x10000000+key*65536+j*128+attempt);
      p.skill=1-(1-skill)*.9**(attempt-1);
      const start=now;
      const aim=.67+.26*p.skill;
      let bank=0;
      for (const a of pack) {
        if (a.dead) continue;
        const u=a.u;
        const speed=[3.76,3.25,2.56,3.44][u.weight]*(1+.024*n)*(u.id===13 ? .67:1);
        const open=Math.max(0,(8+random()*5-u.kit[0].reach)/speed);
        a.ready=now+Math.max(.7,open);
        a.hp=a.max;
        a.phase=a.cursor=0;
        a.suicide=Infinity;
        a.events=[];
      }
      while (hp>0 && live>0) {
        now+=DT;
        const dodge=now>=p.dodgeAt && now<p.dodgeAt+1;
        if (now>=heal && now<heal+10) hp=Math.min(mx,hp+4*DT);
        if (!dodge && now>=p.ready && (!medic || hp<.86*mx)) {
          p.active=now+p.duration;
          p.ready=now+p.cd;
          if (medic) insideUntil=now+Math.min(p.duration,2+random()*5+2*p.skill);
        }
        const active=now<p.active;
        if (medic && active && !dodge && now<insideUntil) hp=Math.min(mx,hp+mx*.06*DT);
        if (helped && map===9 && hp<mx*.5 && serum>0) {
          const dose=Math.min(.3,mx*.5-hp,serum);
          serum-=dose; hp+=dose;
        }
        if (!dodge && now>=charge) {
          let target;
          for (const a of pack) if (!a.dead) { target=a;break; }
          if (now>=orbAt && !heavy) {
            orbAt=now+orbCD;
            if (random()<aim) for (const a of pack) if (!a.dead && (a===target || random()<.45)) a.hp-=orb;
          }
          if (now>=waveAt) {
            waveAt=now+waveCD;
            if (heavy) {
              charge=now+.41;
              if (random()<aim) target.hp-=90;
            } else for (const a of pack) if (!a.dead) a.hp-=wave;
          }
          if (now>=charge) {
            bank+=DT*p.rate*(heavy&&active?(post?burst:3):1);
            const shots=Math.floor(bank);
            bank-=shots;
            if (shots>0) {
              if (random()<aim) {target.hp-=hit*shots; hits+=shots;}
              else misses+=shots;
            }
          }
        }
        for (const a of pack) {
          if (a.dead || hp<=0) continue;
          if (a.hp>0 && !(p.role===0 && active)) {
            for (let i=a.events.length-1;i>=0;i--) {
              const event=a.events[i];
              if (now<event.at) continue;
              a.events.splice(i,1);
              if (dodge || now<charge || now<immune || now>=shield && now<shield+8) continue;
              const factor=active?([1,.75,1,.5,.4][p.role]):1;
              const loss=event.damage*(1-p.armor*.01)*factor;
              hp-=loss;
              received+=loss;
              if (hp<=0) break;
              if (helped && !aid && ((map===5 && hp<mx*.3) || (map===12 && hp<mx*.4))) {
                aid=map===5?50:65; hp=Math.min(mx,hp+aid);
              }
            }
            if (boss && now>=a.ready) {
              const phase=a.hp/a.max<=.33334?2:a.hp/a.max<=.66667?1:0;
              if (phase>a.phase) {a.phase=phase;a.cursor=0;a.ready=now+1.05;}
            }
            if (now>=a.ready && now>=p.cue && hp>0) strike(a,p,now,random,live);
          } else if (a.hp>0) { a.events.length=0; a.suicide=Infinity; a.ready=Math.max(a.ready,now+.52); }
          if (a.hp<=0 || now>=a.suicide) {
            a.dead=true;
            live--;
            if (!boss) {
              weighted+=[5,9,17][a.u.rank];
              levelUp();
            }
          }
        }
      }
      fight+=now-start;
      if (boss) {bossTime+=now-start;lastDuel=now-start;}
      if (hp<=0) {
        deaths++;
        if (boss) bossDeaths++;
        hp=mx;
        now+=5;
        immune=now+3;
        p.active=charge=0;
        now+=2;
      }
    }
    if (blocked) break;
    now+=grouped?2:1;
  }
  if (!blocked) assert.equal(weighted,weight);
  const result={kampania:index*5+p.role+1,klasa:p.name,mapa:map,profil:+skill.toFixed(4),
    poziomStart:rankAtStart,poziomKoniec:blocked?'':rankAtEnd,wrogowie:layout.ranks.reduce((a,b)=>a+b)+1,
    zagrozenie:threat,sukces:1-blocked,zgony:deaths,zgonyBoss:bossDeaths,walkaS:round(fight),
    bossS:round(bossTime),ostatniPojedynekS:round(lastDuel),ataki:p.attacks,trafienia:hits,pudla:misses,
    otrzymane:round(received)};
  return result;
}

// Wszystkie dalsze losowania poza walką. W starszej wersji RoundChest
// powstawała przy każdym zwycięstwie. Pozostałe warunki są wspólne.
const rules=asset('FrontierGear/LootRules.cs');
const chestSource=asset('FrontierGear/RoundLoot.cs');
const chance=number(rules,'VictoryChestPercent');
const armorChance=number(chestSource,'ArmorPercent');
const weaponChance=number(chestSource,'WeaponPercent');
const moduleChance=number(chestSource,'ModulePercent');
const premiumChance=number(chestSource,'PremiumPercent');
assert.equal(chance,80);
const grades=['Zwykła','Niepospolita','Rzadka','Epicka','Legendarna','Mityczna'];
const kinds=['PM','Karabin','Karabin snajperski','','','Broń ciężka','','Ciężki laser'];
const weights=['Średni','Lekki','Ciężki'];
function tier(roll,m,lv,bonus) {
  if (m<4) return 1;
  if (roll<2500-bonus(1500)) return 0;
  let t=9999-roll;
  if (m>=18 && lv>=35 && (t-=30+bonus(90))<0) return 5;
  if (m>=13 && lv>=25 && (t-=170+bonus(330))<0) return 4;
  if (m>=10 && lv>=15 && (t-=500+bonus(700))<0) return 3;
  if (m>=7 && lv>=7 && (t-=1300+bonus(1000))<0) return 2;
  return 1;
}
const allowed=costs.map((_,i)=>gear.filter(g=>g.level<=i+1));
function reward(p,r,post) {
  const {mapa:m,poziomKoniec:lv,zagrozenie:t}=r;
  const bonus=maximum=>Math.floor((maximum*t+Math.floor((12+t)/2))/(12+t));
  const b=bonus(15);
  const random=stream(0x50000000+r.kampania*16+m), roll=n=>Math.floor(random()*n);
  const drop={skrzynia:0,jakosc:'',kredytySkrzynia:0,premium:0,pancerz:'',slot:'',pasujePancerz:0,
              bron:'',typBroni:'',pasujeBron:0,modul:'',sztuki:0};
  if (!r.sukces || roll(100)>=(post?chance:100)) return drop;
  drop.skrzynia=1;
  drop.jakosc=grades[tier(roll(10000),m,lv,bonus)];
  drop.kredytySkrzynia=100+roll(901);
  if (roll(100)<premiumChance) drop.premium=1+roll(5);
  if (roll(100)<armorChance+b) {
    drop.slot=roll(6);
    const w=roll(3);
    drop.pancerz=weights[w];
    drop.pasujePancerz=+(p.weight===w);
    drop.sztuki++;
  }
  if (roll(100)<weaponChance+b) {
    const pool=allowed[lv-1].filter(g=>kinds[g.category]);
    if (pool.length) {
      const w=pool[roll(pool.length)];
      drop.bron=w.id;
      drop.typBroni=kinds[w.category];
      drop.pasujeBron=+p.kinds.includes(w.category);
      drop.sztuki++;
    }
  }
  if (m>=2) {
    const pool=allowed[lv-1].filter(g=>g.category===9);
    if (pool.length && roll(100)<moduleChance+Math.floor((b*7+7)/15)) {
      drop.modul=pool[roll(pool.length)].id;
      drop.sztuki++;
    }
  }
  return drop;
}
const sum=(rows,k)=>rows.reduce((s,r)=>s+r[k],0);
const cnt=(rows,k)=>rows.reduce((s,r)=>s+Number(Boolean(r[k])),0);
function series(post) {
  const rows=[];
  for (const cfg of classes) {
    const group=[];
    for (let i=0;i<samples;i++) {
      const skill=stream(i+10)();
      for (let map=1;map<=15;map++) {
        const r=sortie(cfg,map,i,post,map===2 && i%3===0,skill);
        const loot=reward(cfg,r,post);
        group.push({wersja:post?'Po':'Przed',...r,...loot});
      }
    }
    console.log(post?'Po':'Przed',cfg.name,group.length,'map',sum(group,'zgony'),'zgonów,',
      sum(group,'zgonyBoss'),'na bossach,',group.length-sum(group,'sukces'),'nieudanych map,',
      sum(group,'skrzynia'),'skrzyń,',sum(group,'sztuki'),'szt. sprzętu');
    rows.push(...group);
  }
  return rows;
}
function csv(file,rows) {
  const cell=x=>typeof x==='number'?String(x).replace('.',','):'"'+String(x).replaceAll('"','""')+'"';
  const lines=rows.map(r=>Object.values(r).map(cell).join(';'));
  lines.unshift(Object.keys(rows[0]).join(';'));
  fs.writeFileSync(path.join(out,file),'\uFEFF'+lines.join('\r\n')+'\r\n');
}
console.time('Symulacja');
const after=series(true), before=series(false);
console.timeEnd('Symulacja');
csv('Symulacja-1000.csv',after.concat(before));

// Testy spójności i zestawienia. Oddzielamy przedmioty, skrzynie i mapy.
assert.equal(after.length,samples*5*15);
assert.equal(before.length,after.length);
for (let i=0;i<after.length;i++) {
  const b=before[i],a=after[i];
  assert.ok(a.kampania===b.kampania && a.mapa===b.mapa && a.profil===b.profil);
  // Zatrzymaj raport zamiast naliczyć postęp po nieudanej mapie.
  assert.ok(a.sukces && b.sukces,'Przekroczono limit 40 podejść. Sprawdź surowe wyniki i ustawienia modelu.');
  assert.ok(!a.skrzynia || a.jakosc===b.jakosc && a.bron===b.bron && a.pancerz===b.pancerz && a.modul===b.modul);
  for (const r of [a,b]) {
    assert.ok(r.zgonyBoss<=r.zgony && r.ataki>0 && r.ostatniPojedynekS>0);
    assert.ok(!r.jakosc || grades.indexOf(r.jakosc)<5);
    assert.equal(r.sztuki,Number(!!r.bron)+Number(!!r.pancerz)+Number(!!r.modul));
    if (!r.skrzynia) assert.equal(r.sztuki+r.kredytySkrzynia+r.premium,0);
    if (r.mapa===15) assert.equal(r.poziomKoniec,41);
    if (r.mapa===1) assert.equal(r.modul,'');
  }
}
function summary(rows) {
  const n=rows.length;
  const s=k=>sum(rows,k), c=k=>cnt(rows,k);
  return {mapy:n,wygrane:s('sukces'),bezZgonu:n-c('zgony'),zgony:s('zgony'),
    zgonyBoss:s('zgonyBoss'),podejsciaBoss:n+s('zgonyBoss'),bossZaPierwszym:n-c('zgonyBoss'),
    udanyPojedynekS:+(s('ostatniPojedynekS')/n).toFixed(1),bossLacznieS:+(s('bossS')/n).toFixed(1),
    skrzynie:s('skrzynia'),skrzynieBezSprzetu:s('skrzynia')-c('sztuki'),mapyZeSprzetem:c('sztuki'),
    przedmioty:s('sztuki'),pancerze:c('pancerz'),pasujacePancerze:s('pasujePancerz'),
    bronie:c('bron'),pasujaceBronie:s('pasujeBron'),moduly:c('modul'),
    ...Object.fromEntries(grades.map(g=>[g,sum(rows.filter(r=>r.jakosc===g),'sztuki')]))};
}
const byMap=(rows,m)=>rows.filter(r=>r.mapa===m);
const summaries=[after,before].flatMap(rows=>counts.map((_,n)=>{
  const part=byMap(rows,n+1);
  return {wersja:part[0].wersja,mapa:n+1,poziomStart:part[0].poziomStart,
          poziomKoniec:part[0].poziomKoniec,...summary(part)};
}));
csv('Mapy-1-15.csv',summaries);
const lines=[];
const add=(...texts)=>lines.push(...texts,'');
const fmt=(x,d=1)=>(x+1e-10).toFixed(d).replace('.',',');
const pct=(x,y)=>y?fmt(100*x/y,2)+'%':'—';
const table=(heads,rows)=>add('| '+heads.join(' | ')+' |','|:--|'+'--:|'.repeat(heads.length-1),
  ...rows.map(row=>'| '+row.join(' | ')+' |'));
const total=summary(after),old=summary(before);
const stats=rows=>{
  const runs=new Map();
  for (const r of rows) runs.set(r.kampania,(runs.get(r.kampania)||0)+r.zgony);
  const a=[...runs.values()].sort((a,b)=>a-b);
  return [a.length,a.filter(x=>x===0).length,a[Math.ceil(a.length*.5)-1],a[Math.ceil(a.length*.9)-1],a.at(-1)];
};
const classData=classes.map(c=>{
  const part=rows=>rows.filter(r=>r.klasa===c.name);
  return {c,rows:part(after),a:summary(part(after)),b:summary(part(before))};
});
const sorted=summaries.slice(0,15).sort((a,b)=>b.zgony-a.zgony);
const first=sorted[0];
console.log(total,old);
add('# Przeżywalność i ekwipunek na mapach 1–15',
  '', 'Model walki solo • '+5*samples+' tras po zmianie i '+5*samples+' tras porównawczych • '+samples+' na klasę w każdej wersji.');
add('Po zmianach wszystkie '+total.mapy+' map ukończono z możliwością odradzania. Bez śmierci ukończono '+
  total.bezZgonu+' ('+pct(total.bezZgonu,total.mapy)+'). Gracze zginęli łącznie '+total.zgony+' razy, w tym '+total.zgonyBoss+
  ' razy przy bossach ('+pct(total.zgonyBoss,total.zgony)+'). Najwięcej zgonów odnotowano na mapie '+first.mapa+
  ' ('+first.zgony+').');
add('Z '+total.skrzynie+' skrzyń ('+pct(total.skrzynie,total.wygrane)+' wygranych) wypadło '+total.przedmioty+
  ' sztuk ekwipunku. Sprzęt trafił do gracza po '+pct(total.mapyZeSprzetem,total.wygrane)+
  ' map. W '+total.skrzynieBezSprzetu+' skrzyniach była tylko waluta. Przed zmianą każda wygrana dawała skrzynię. Ustawienie 80% zmniejsza więc średnią liczbę przedmiotów.');
add('## Wpływ zmian');
table(['Wskaźnik','Przed','Po'],[
 ['Ukończone mapy',old.wygrane,total.wygrane],
 ['Mapy bez zgonu',old.bezZgonu,total.bezZgonu],
 ['Zgony poza bossem',old.zgony-old.zgonyBoss,total.zgony-total.zgonyBoss],
 ['Zgony przy bossie',old.zgonyBoss,total.zgonyBoss],
 ['Zgony łącznie',old.zgony,total.zgony],
 ['Podejścia do bossów',old.podejsciaBoss,total.podejsciaBoss],
 ['Boss za pierwszym razem',pct(old.bossZaPierwszym,old.mapy),pct(total.bossZaPierwszym,total.mapy)],
 ['Udany pojedynek, średnio w s',fmt(old.udanyPojedynekS),fmt(total.udanyPojedynekS)],
 ['Walka z bossem razem z powtórkami, średnio w s',fmt(old.bossLacznieS),fmt(total.bossLacznieS)],
 ['Skrzynie',old.skrzynie,total.skrzynie],
 ['Mapy z wyposażeniem',old.mapyZeSprzetem,total.mapyZeSprzetem],
 ['Liczba przedmiotów',old.przedmioty,total.przedmioty]
]);
add('Po zmianach łączna liczba zgonów przy bossach spadła. Odsetek zwycięstw przy pierwszym podejściu pozostał zbliżony. '+
  'Walka z bossem razem z powtórkami skróciła się średnio o '+pct(old.bossLacznieS-total.bossLacznieS,old.bossLacznieS)+'.');
add('Łączny wynik uwzględnia jednocześnie zmiany obrażeń i HP. Pancerz bossa pozostał taki sam. '+
  'Na mapie 15 suma HP i pancerza spadła ze 131 300 do 104 540 ('+pct(131300-104540,131300)+
  '). Tytan walczy dłużej i ginie częściej po obniżeniu mnożników jego broni i Nocnej zmiany.');
add('## Klasy');
table(['Klasa','Broń','DPS przed','DPS po','Zgony przed','Zgony po','Zgony u bossów po','Mapy bez zgonu po','Boss za 1. po','Udany pojedynek przed / po, s'],
  classData.map(({c,a,b})=>[c.name,c.id,fmt(c.hit*c.rate*(c.role===4?.55:1)),fmt(c.hit*c.rate*scales[c.role]),b.zgony,a.zgony,
    a.zgonyBoss,pct(a.bezZgonu,a.mapy),pct(a.bossZaPierwszym,a.mapy),fmt(b.udanyPojedynekS)+' / '+fmt(a.udanyPojedynekS)]));
add('DPS oznacza ciągły ostrzał startową bronią przy pełnej celności, bez zdolności. Czasy i zgony uwzględniają użycie zdolności. '+
    'Medyka chroni odnawialne leczenie. Wynik tej klasy silnie zależy od czasu spędzonego w jego polu.');
table(['Zgony na całej trasie po zmianach','Tras','Tras bez zgonu','Mediana','90. percentyl','Maksimum'],
  classData.map(({c,rows})=>[c.name,...stats(rows)]).concat([['Razem',...stats(after)]]));
table(['Profil gracza','Mapy','Bez zgonu','Zgony','W tym u bossa','Boss za 1.'],
  ['Początkujący','Średniozaawansowany','Doświadczony'].map((name,i)=>{
    const a=summary(after.filter(r=>Math.min(2,Math.floor(r.profil*3))===i));
    return [name,a.mapy,pct(a.bezZgonu,a.mapy),a.zgony,a.zgonyBoss,pct(a.bossZaPierwszym,a.mapy)];
  }));
add('## Przebieg na każdej mapie');
table(['Mapa','Poz.','Próby','Wygrane','Bez zgonu po','Zgony przed','Zgony po','U bossa po','Podejścia do bossa po','Boss za 1. po','Udany pojedynek przed / po, s'],
  summaries.slice(0,15).map((a,i)=>{
    const b=summaries[i+15];
    return [a.mapa,a.poziomStart+' → '+a.poziomKoniec,a.mapy,a.wygrane,a.bezZgonu,b.zgony,a.zgony,a.zgonyBoss,
      a.podejsciaBoss,pct(a.bossZaPierwszym,a.mapy),fmt(b.udanyPojedynekS)+' / '+fmt(a.udanyPojedynekS)];
  }));
add('## Skrzynie i przedmioty po zmianach');
table(['Mapa','Skrzynie','Bez sprzętu w skrzyni','Mapy ze sprzętem','Sztuki','Pancerze','Broń','Moduły','Pasujące pancerze','Pasująca broń'],
  summaries.slice(0,15).concat(total).map(a=>[a.mapa||'Razem',a.skrzynie,a.skrzynieBezSprzetu,a.mapyZeSprzetem,a.przedmioty,a.pancerze,
    a.bronie,a.moduly,a.pasujacePancerze,a.pasujaceBronie]));
table(['Klasa','Skrzynie','Mapy ze sprzętem','Sztuki','Pasujący pancerz / cały','Pasująca broń / cała','Moduły'],
  classData.map(({c,a})=>[c.name,a.skrzynie,pct(a.mapyZeSprzetem,a.mapy),a.przedmioty,
    a.pasujacePancerze+' / '+a.pancerze,a.pasujaceBronie+' / '+a.bronie,a.moduly]));
add('Przedmioty pasujące do klasy obejmują pancerz o właściwej wadze i broń dozwolonej kategorii. '+
  'Zgodność nie przesądza o przydatności względem już posiadanego egzemplarza. Moduły liczymy osobno.');
table(['Kategoria','Liczba sztuk','Na wygraną','Na skrzynię','Zgodne z klasą'],
  [['Pancerz','pancerz','pasujePancerz'],['Broń','bron','pasujeBron'],['Moduł','modul']].map(([label,key,match])=>{
    const n=cnt(after,key);
    return [label,n,pct(n,total.mapy),pct(n,total.skrzynie),match?pct(sum(after,match),n):'—'];
  }));
table(['Typ przedmiotu','Liczba sztuk','Udział w sprzęcie'],
  [...weights.map(w=>['Pancerz '+w.toLowerCase(),after.filter(r=>r.pancerz===w).length]),
   ...kinds.filter(Boolean).map(k=>[k,after.filter(r=>r.typBroni===k).length]),['Moduł',total.moduly]]
   .map(([k,n])=>[k,n,pct(n,total.przedmioty)]));
// Analityczne wartości oczekiwane nie używają generatora losowego.
function theoretical() {
  const sums=[0,0,0,0,0];
  for (const r of after) {
    const t=r.zagrozenie;
    const bonus=Math.floor((15*t+Math.floor((12+t)/2))/(12+t));
    const pool=allowed[r.poziomKoniec-1];
    const c=chance/100;
    const a=(armorChance+bonus)/100;
    const w=pool.some(g=>kinds[g.category])?(weaponChance+bonus)/100:0;
    const m=r.mapa>=2 && pool.some(g=>g.category===9)?(moduleChance+Math.floor((bonus*7+7)/15))/100:0;
    [c,c*a,c*w,c*m,c*(1-(1-a)*(1-w)*(1-m))].forEach((v,i)=>{sums[i]+=v;});
  }
  return sums;
}
const expected=theoretical();
table(['Kontrola losowań','Szansa na wygraną mapę','Zaobserwowano'],
  ['Skrzynia','Pancerz','Broń','Moduł','Co najmniej jeden przedmiot'].map((k,i)=>
    [k,pct(expected[i],total.mapy),pct([total.skrzynie,total.pancerze,total.bronie,total.moduly,total.mapyZeSprzetem][i],total.mapy)]));
add('Wartości oczekiwane wynikają z szans skrzyni i zawartości dla każdej mapy. Prawdopodobieństwo uzyskania sprzętu to 80% pomnożone przez szansę, że co najmniej jeden z niezależnych rzutów da przedmiot.');

table(['Jakość','Skrzynie','Pancerze','Broń','Moduły','Sztuki przed','Sztuki po','Udział po'],
  grades.map(g=>{
    const rows=after.filter(r=>r.jakosc===g);
    return [g,rows.length,cnt(rows,'pancerz'),cnt(rows,'bron'),cnt(rows,'modul'),old[g],total[g],pct(total[g],total.przedmioty)];
  }));
add('Jeden rzut określa jakość całej skrzyni, także pustej sprzętowo. Trzy osobne rzuty dają od 0 do 3 przedmiotów. '+
  'Na mapach 1–3 sprzęt jest zawsze niepospolity. Rzadki odblokowuje się na mapie 7, epicki na 10, legendarny na 13, mityczny dopiero na 18. '+
  'Drugi warunek to odpowiedni poziom postaci. Materiałów, walut i fragmentów nie dodajemy do liczby przedmiotów.');

add('## Jak odtworzyć test');
add('Z katalogu repozytorium uruchom polecenie '+
  '\x60node Dokumentacja/Symulacja.cjs wyniki '+samples+'\x60. '+
  'Wygeneruje ten raport w pliku \x60Symulacja.md\x60, zestawienie \x60Mapy-1-15.csv\x60 i surowy plik \x60Symulacja-1000.csv\x60. '+
  'W surowych danych jest jeden wiersz na mapę, klasę, profil i wersję. Numery kampanii powtarzają się między wersjami, '+
  'a wartości 0 i 1 oznaczają odpowiednio brak i obecność zdarzenia. Numery slotów pancerza są zgodne z kodem gry (0–5).');
add('### Reguły gry i przyjęte uproszczenia');
add('- **Próba.** Trasa solo obejmuje pełne oczyszczenie kolejnych 15 map i wykonanie zadań głównych oraz pobocznych. '+
  'Każda z pięciu klas korzysta z tych samych '+samples+' profili umiejętności. Dla każdej klasy przed zmianą i po niej zastosowano te same ziarna początkowe. '+
  'Generator Mulberry32 ma ziarno '+SEED+'. Oddzielne strumienie dla każdej walki i nagrody chronią dalsze wyniki przed przesunięciem po dodatkowym zgonie.',
  '- **Progresja.** Postać zaczyna od 1. poziomu i kończy na 41. po zdobyciu 27 925 PD. Pula PD walki jest dzielona wagami 5, 9, 17 oraz 15% dla bossa. '+
  'Nagrodę poboczną wliczamy w połowie marszu, główną przed losowaniem skrzyni. Maksymalne HP rośnie o 2% na poziom, z zachowaniem procentu zdrowia. '+
  'Postać nie zmienia broni, nie wydaje punktów talentów ani nie zakłada znalezionego sprzętu. Pozwala to odseparować siłę klas od losowości nagród.',
  '- **Obsada.** Liczby postaci, maszyn i wartowników na górnym poziomie odpowiadają kontroli Population w Unity. Na mapie 2 jedna trzecia prób ma wariant eskorty (60 zamiast 58 wrogów). '+
  'Składy wynikają z FoeEncounters, wraz ze wzmocnieniami. Na mapie 10 miejsce nieuwzględnionego posterunku jest oszacowane. '+
  'Gracz walczy z jednym patrolem do pięciu wrogów albo pojedynczym wartownikiem. Gracz najpierw namierza wrogów najniższej rangi.',
  '- **Walka.** Model w krokach 0,1 s sumuje strzały według kadencji i rozstrzyga aktywację Fali, Kuli, szarży, mocy klasowych oraz uników. '+
  'Z FoeCatalog odczytuje zasięg, obrażenia, liczbę i tempo uderzeń, opóźnienie i prędkość pocisku. '+
  'Boss przechodzi przez trzy fazy zależne od sumy HP i pozostałego pancerza. Uwzględniono przerwy w strzelaniu podczas uników i szarży. '+
  'Czas walki obejmuje tylko aktywne starcia, bez przejść, rozmów, oczekiwania na odrodzenie ani ponownego dojścia.',
  '- **Zachowanie gracza.** Przyjęty profil s jest losowany jednostajnie w zakresie 0–1, a trzy grupy dzielą ten zakres na równe części. '+
  'Celność serii wynosi 67–93%, reakcja 0,14–0,43 s, skuteczna prędkość opuszczania pola zagrożenia 68–100% prędkości ruchu. '+
  'Spóźniona reakcja dodaje 0,65–1,35 s. Jej prawdopodobieństwo to 1–5% przy bossie lub 6–15% przy zwykłym wrogu plus 2,5 punktu procentowego za kolejnego przeciwnika w grupie. '+
  'Przy zagrożeniu i dostępnym uniku gracz podejmuje próbę z szansą 58–93%. Po przegranej zakładamy naukę wzorca ataku. Parametr s rośnie o 10% różnicy między 1 a bieżącą wartością tylko w powtarzanej walce.',
  '- **Zdolności.** Gracz odnawia zdolności w walce po upływie ich czasu odnowienia. Fala trafia cały aktywny patrol, udana Kula trafia cel i każdego sąsiada z dodatkową szansą 45%. '+
  'Medyk aktywuje pole poniżej 86% HP, pozostaje w nim przez 2–8 s i leczy 6% maksymalnych HP na sekundę. Czasy uruchomienia pomocy z zadań, osłony i drona medycznego są przybliżone.',
  '- **Zgon.** Następuje po wyczerpaniu HP. Odradzanie trwa 5 s i daje 3 s ochrony, z których model zużywa 2 s na powrót. '+
  'Pokonani wrogowie nie wracają, żywi cofają się na posterunki i odzyskują HP oraz pancerz. Powtarzany jest tylko ten pojedynek lub reszta patrolu. '+
  'Limit techniczny 40 podejść do jednej walki nie został osiągnięty. Dlatego liczba map ukończonych z odrodzeniami ma mniejsze znaczenie niż liczba zgonów i powodzenie pierwszego pojedynku.',
  '- **Nagrody.** Wygrana daje jeden rzut skrzyni. Przyznane zadania, materiały i fragmenty pozostają od niego niezależne. '+
  'Losowania zawartości stosują reguły RoundChest i LootRules dla faktycznego poziomu, zagrożenia i dostępnych wpisów GearLibrary. '+
  'W wariancie porównawczym użyto poprzednich mnożników broni, 100% skrzyń i dawnego HP bossów, bez zmian pozostałych reguł.');
add('**Ograniczenia.** To symulacja reguł i profili graczy w Node.js. Nie wykonuje fizyki Unity ani sterowania na prawdziwych mapach. '+
  'Dystans do celu i wyjścia z pola trafienia zastępuje nawigację, przeszkody, złożone wzory stref i zmianę piętra. '+
  'Nie uwzględnia pułapek terenowych, wszystkich efektów zadań, przenikania wiązki przez wiele celów ani opóźnienia lotu amunicji gracza. '+
  'Parametry zachowania są założeniami bez kalibracji telemetrią. Liczbę zgonów należy interpretować jako wynik tego scenariusza.');
fs.writeFileSync(path.join(out,'Symulacja.md'),lines.join('\n'));
