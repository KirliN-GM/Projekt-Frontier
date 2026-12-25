// node Tools/Survival.cjs [seed] [campaigns per class]. Replays both versions.
// --boss-pairs isolates the change from 091562b. Defaults to 1000 per class.
// Read-only to the game. Outputs are isolated in Saved/Survival unless --report.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const root=path.resolve(__dirname,'..');
const read=name=>fs.readFileSync(path.join(root,'Content','FrontierData',name));
const campaign=JSON.parse(read('Campaign.json')), routes=read('ColonyRoutes.bin');
assert.equal(routes.toString('ascii',0,4),'FCR5');
let pos=4;
const int=()=>routes.readInt32LE((pos+=4)-4),num=()=>routes.readFloatLE((pos+=4)-4);
function skip(size){assert(size>=0 && pos+size<=routes.length);pos+=size;}
const args=process.argv.slice(2).filter(s=>!s.startsWith('--')).map(Number);
const bossPairs=process.argv.includes('--boss-pairs');
const [seed=bossPairs?20261225:20261223,samples=bossPairs?1000:200]=args;
if(bossPairs) assert(!process.argv.includes('--calibrate'));
assert(Number.isInteger(samples)&&samples>0&&samples<=1000);
assert(Number.isInteger(seed)&&seed>0&&seed<=0xffffffff);
const input=[];
function send(...values){assert(values.every(Number.isFinite));input.push(values.join(' '));}
send(samples,seed);
const defs=[...campaign.weapons.filter(d=>d.playable),...campaign.modules];
const roles=campaign.classes.length;
const shotgun=require('./MigrateData.cjs').nativeBreach();
assert.equal(roles,6);assert.equal(campaign.maps.length,16);
assert.equal(campaign.classes[5].weapon,shotgun.id);
assert.equal(campaign.classes[5].rate,shotgun.rate);
send(defs.length,campaign.loot.victoryChestPercent);
for(const d of defs)send(d.category,d.slot,d.level,d.capacity,d.damage,d.rate,d.accuracy,d.range,d.reload);
for(const tuned of [false,true]) for(const c of campaign.classes){
    // The C++ driver loads native designs directly from FrontierArsenal.h.
    const gun=defs.findIndex(d=>d.id===(tuned&&c.id===3?'Spectra':c.weapon));
    assert(c.id===5?gun===-1:gun>=0);
    send(gun,c.hit,c.rate,c.hp,c.armor,c.speed,c.power.duration,c.power.cooldown);
}
for(const m of campaign.maps){
    const posts=[];
    if(m.id!==1){
        assert.equal(int(),m.id);assert.equal(int(),m.sectors);skip(4*int());
        const objectives=int();assert.equal(objectives,m.objectives.length);
        for(let i=0;i<objectives;i++){skip(12);skip(int());skip(int());skip(4);}
        skip(12*int());const count=int();assert(count>0 && count<=100);
        for(let i=0;i<count;i++){
            const x=num();skip(4);const z=num();
            const sector=m.id===2?(x<4400?0:x<9400?1:x<15500?2:x<20700?3:4):Math.floor(x/5000);
            assert(sector>=0 && sector<m.sectors-1);
            posts.push([sector,Number(z>220)]);
        }
    }
    send(m.id,m.hp,m.armor,m.killXP,m.bossXP,m.mainXP,m.sideXP,m.mainCredits,posts.length);
    posts.forEach(p=>send(...p));
}
assert.equal(pos,routes.length);
const out=path.join(process.env.FRONTIER_TEST_OUTPUT || path.join(root,'Saved'),'Survival',bossPairs?'BossPairs-'+seed:'');
fs.mkdirSync(out,{recursive:true});
const src=path.join(__dirname,'Survival.cpp'),win=process.platform==='win32';
const exe=path.join(out,win?'Survival.exe':'Survival');
if(win){
    const latest=dir=>path.join(dir,fs.readdirSync(dir).filter(n=>/^\d+\.\d+/.test(n)).sort((a,b)=>a.localeCompare(b,'en',{numeric:true})).at(-1));
    const kit=path.join(process.env['ProgramFiles(x86)'],'Windows Kits','10');
    const vc=process.env.VCToolsInstallDir||latest(path.join(process.env.ProgramFiles,'Microsoft Visual Studio','18','Community','VC','Tools','MSVC'));
    const inc=latest(path.join(kit,'Include')),lib=path.join(kit,'Lib',path.basename(inc));
    const tools=path.join(vc,'bin','Hostx64','x64');
    const env={...process.env,INCLUDE:[path.join(vc,'include'),...['ucrt','shared','um'].map(d=>path.join(inc,d))].join(';'),
        LIB:[path.join(vc,'lib','x64'),...['ucrt','um'].map(d=>path.join(lib,d,'x64'))].join(';')};
    execFileSync(path.join(tools,'cl.exe'),['/nologo','/std:c++17','/W4','/WX','/EHsc','/utf-8','/O2',src,'/Fe:'+exe],{cwd:out,env,stdio:'inherit'});
}else execFileSync(process.env.CXX||'c++',['-std=c++17','-Wall','-Wextra','-Werror','-O2',src,'-o',exe],{cwd:out,stdio:'inherit'});
const simulate=(params,runSeed=seed)=>execFileSync(exe,params.map(String),{
    input:[samples+' '+runSeed,...input.slice(1)].join('\n')+'\n',encoding:'utf8',maxBuffer:48*1024*1024});
const trials=[[.04,125,20],[.035,130,20],[.03,135,20],[.03,140,20],[.03,145,20],[.025,150,20],[.02,155,20],[.015,160,20]];
function sensitivity(runSeed,settings){
    const data=[];
    for(const trial of settings){
        const rows=simulate(trial,runSeed).trim().split(/\r?\n/).map(s=>s.split(',').map(Number));
        for(const role of [2,3]){
            const a=rows.filter(r=>r[2]===role),deaths=Array(samples).fill(0);
            let won=0,field=0,boss=0;
            for(const r of a){won+=r[5];field+=r[8];boss+=r[9];deaths[r[1]]+=r[8]+r[9];}
            deaths.sort((l,r)=>l-r);
            data.push([...trial,role,won,field,boss,(field+boss)/samples,deaths[Math.floor(samples*.5)],deaths[Math.floor(samples*.9)],deaths.filter(v=>!v).length]);
        }
    }
    return data;
}
if(process.argv.includes('--calibrate')){
    assert(!process.argv.includes('--report'));
    const csv=['heal,techHP,techArmor,role,won,field,boss,totalPerCampaign,median,p90,deathlessCampaigns',
        ...sensitivity(seed,trials).map(r=>r.join(','))];
    console.log(csv.join('\n'));
    fs.writeFileSync(path.join(out,'sensitivity-'+seed+'.csv'),csv.join('\n')+'\n');
    process.exit(0);
}
const result=simulate(bossPairs?['--boss-pairs']:[]);
const fields='tuned sample role skill map won level dps field boss seconds kills fired hits chest armor guns modules fit grade scrap alloys circuits cores crystals antimatter sets'.split(' ');
fs.writeFileSync(path.join(out,'campaign.csv'),fields.join(',')+'\n'+result);
const rows=result.trim().split(/\r?\n/).map(line=>{
    const v=line.split(',').map(Number);assert.equal(v.length,fields.length);assert(v.every(Number.isFinite));
    const r=Object.fromEntries(fields.map((f,i)=>[f,v[i]]));
    r.deaths=r.field+r.boss;
    r.items=r.guns+r.modules+r.armor;
    return r;
});
const sum=(list,f)=>list.reduce((v,r)=>v+r[f],0);
const avg=(list,f)=>sum(list,f)/list.length;
const pct=(list,f,p)=>list.map(r=>r[f]).sort((a,b)=>a-b)[Math.min(list.length-1,Math.floor(list.length*p))];
for(const tuned of [0,1]){
    const all=rows.filter(r=>r.tuned===tuned);
    console.log(tuned?'AFTER':'BEFORE','seed',seed,'rows',all.length,'wins',sum(all,'won'),'deaths',sum(all,'deaths'),'field',sum(all,'field'),'chests',sum(all,'chest'),'items',sum(all,'items'));
    for(const c of campaign.classes){
        const a=all.filter(r=>r.role===c.id);
        console.log(c.namePL,a[0].dps,a.length,'finished',a.filter(r=>r.map===16&&r.won).length,'deaths',sum(a,'deaths'),'(field',sum(a,'field'),'boss',sum(a,'boss')+')','avgTime',avg(a,'seconds').toFixed(1),'med',pct(a,'seconds',.5));
    }
    console.log(campaign.maps.map(m=>{
        const a=all.filter(r=>r.map===m.id);
        return [m.id,a.length,sum(a,'won'),avg(a,'field').toFixed(2),avg(a,'boss').toFixed(2),pct(a,'seconds',.5)].join(' ');
    }).join('\n'));
}
const before=rows.filter(r=>!r.tuned),after=rows.filter(r=>r.tuned);
const pilots=samples*roles;
const campaigns=new Map();
const key=r=>r.sample*roles+r.role;
for(const r of rows){
    assert(r.hits<=r.fired && r.fired>0 && r.seconds>0);
    assert(r.items<=3*r.chest && r.fit<=r.items && r.chest<=r.won);
    if(r.tuned)assert.equal(r.chest,r.won);
    assert(r.sets>=0&&r.sets<=6);
    if(!r.chest) assert.equal(r.grade,-1);
    else {
        const rule=campaign.loot.grades[r.grade];
        assert(rule.firstLevel<=r.level && rule.firstMap<=r.map);
        if(r.map<4) assert.equal(r.grade,1);
    }
    assert(r.modules===0 || r.map>=2);
    if(!campaigns.has(key(r))) campaigns.set(key(r),[[],[]]);
    const run=campaigns.get(key(r))[r.tuned];
    assert.equal(r.map,run.length+1);
    if(run.length) assert(run.at(-1).won && r.level>=run.at(-1).level);
    run.push(r);
}
assert.equal(campaigns.size,pilots);
const finishes=a=>a.filter(r=>r.map===16&&r.won).length;
const noDeaths=a=>a.filter(r=>r.deaths===0&&r.won).length;
const countGrade=(a,g)=>sum(a.filter(r=>r.grade===g),'items');
const chests=sum(after,'chest'),pieces=sum(after,'items');
const grades=campaign.loot.grades.map(g=>g.namePL);
assert.equal(sum(after,'items'),grades.reduce((n,_,i)=>n+countGrade(after,i),0));
for(const [a,b] of campaigns.values()){
    assert(a.length && b.length);
    if(bossPairs){
        // Same pilot, natural upgrades and patrol encounters in both arms.
        // A failed evacuation must never award or artificially reroll loot.
        for(let i=0;i<Math.min(a.length,b.length);i++){
            const x=a[i],y=b[i];
            for(const f of ['skill','dps','kills','field','sets']) assert.equal(x[f],y[f]);
            if(x.map<=5)for(const f of ['hits','fired','boss','seconds']) assert.equal(x[f],y[f]);
            if(x.won&&y.won)for(const f of ['chest','guns','modules','armor','grade','fit'])assert.equal(x[f],y[f]);
        }
    }
    for(const r of a) if(r.won && b[r.map-1]?.won){
        // Same route and enemy rewards. Extra drops and changed weapon pools
        // deliberately decorrelate the gear rolls after a matching grade roll.
        const checks=['kills','level','scrap','alloys','circuits','cores','crystals','antimatter'];
        if(r.chest) checks.push('grade','armor');
        for(const f of checks)
            assert.equal(r[f],b[r.map-1][f]);
    }
}
const ratio=(x,n,dec=2)=>n?(100*x/n).toFixed(dec).replace('.',',')+'%':'—';
const fmt=(x,n=2)=>x.toFixed(n).replace('.',',');
const plural=n=>String(n).replace(/\B(?=(\d{3})+(?!\d))/g,' ');
const gross=a=>a.filter(r=>r.items>0).length;
const empty=chests-gross(after);
const none=[...campaigns.values()].filter(([,b])=>finishes(b)&&!sum(b,'deaths')).length;
const hasSet=(a,n)=>a.filter(r=>r.sets>=n);
const usersWithSet=(a,n)=>new Set(hasSet(a,n).map(key)).size;
const rowsByMap=[['wariant','klasa','mapa','nazwa','podejścia do mapy','ewakuacje','bez śmierci','zgony przed areną','zgony na arenie','mediana walki w s','skrzynie','skrzynie bez sprzętu','pancerze','broń','moduły','zgodne z klasą',...grades,...campaign.loot.materials.map(m=>m.namePL),'zestaw 2+','zestaw 4+','zestaw 6']];
for(const [label,list] of [['Przed',before],['Po',after]]){
    for(const c of campaign.classes)for(const m of campaign.maps){
        const a=list.filter(r=>r.role===c.id&&r.map===m.id);
        const b=a.filter(r=>r.won);
        rowsByMap.push([label,c.namePL,m.id,m.namePL,a.length,b.length,noDeaths(a),sum(a,'field'),sum(a,'boss'),
            b.length?fmt(pct(b,'seconds',.5),1):'',sum(a,'chest'),sum(a,'chest')-gross(a),sum(a,'armor'),sum(a,'guns'),sum(a,'modules'),sum(a,'fit'),
            ...grades.map((_,g)=>countGrade(a,g)),...['scrap','alloys','circuits','cores','crystals','antimatter'].map(f=>sum(a,f)),...[2,4,6].map(n=>hasSet(a,n).length)]);
    }
}
const runs=[['nr','klasa','umiejętności','mapy przed','zgony przed','mapy po','zgony po','w tym na arenie po','skrzynie po','pancerze po','broń po','moduły po','zgodne po',...grades,'największy założony zestaw po']];
for(const [id,[a,b]] of campaigns){
    runs.push([id+1,campaign.classes[b[0].role].namePL,fmt(b[0].skill,3),sum(a,'won'),sum(a,'deaths'),sum(b,'won'),sum(b,'deaths'),sum(b,'boss'),
        sum(b,'chest'),sum(b,'armor'),sum(b,'guns'),sum(b,'modules'),sum(b,'fit'),...grades.map((_,g)=>countGrade(b,g)),Math.max(...b.map(r=>r.sets))]);
}
const report=process.argv.includes('--report');
if(report && !bossPairs){
    assert.equal(seed,20261223);assert.equal(samples,200);
    assert.equal(finishes(after),pilots);
    assert.equal(chests,after.length);
    assert(sum(after,'fit')/pieces>.75);
    const published=before.filter(r=>r.role<5);
    assert.equal(sum(published,'deaths'),6579); // Exact replay of the five-class reference.
    assert.equal(sum(published,'chest'),12923);
    assert.equal(sum(published,'fit'),5182);
    assert(usesFullSet(after));
}
function usesFullSet(a){ return a.some(r=>r.sets===6); }
const write=(name,body)=>fs.writeFileSync(path.join(report&&!bossPairs?path.join(root,'Docs'):out,name),body);
const csv=a=>'\ufeff'+a.map(row=>row.map(v=>String(v).replaceAll('"','""')).map(v=>/[;"\n]/.test(v)?'"'+v+'"':v).join(';')).join('\n')+'\n';
write('Przezywalnosc.csv',csv(rowsByMap));
write('Kampanie.csv',csv(runs));
const winning=list=>list.filter(r=>r.won);
const beforeWon=winning(before),afterWon=winning(after);
const bossP50=list=>list.length?fmt(pct(list,'seconds',.5),1):'—';
const table=(header,lines)=>[header,header.map(()=> '---'),...lines].map(row=>'| '+row.join(' | ')+' |').join('\n');
if(bossPairs){
    if(report){
        assert.equal(seed,20261225);assert.equal(samples,1000);
        assert.equal(finishes(before),pilots);assert.equal(finishes(after),pilots);
        assert.equal(after.length,pilots*16);
        assert.equal(sum(before,'chest'),before.length);assert.equal(chests,after.length);
        assert.equal(sum(before,'field'),sum(after,'field'));
        assert(sum(after,'boss')<sum(before,'boss'));
        assert.equal(countGrade(after,5),0);
    }
    const change=(x,y)=>plural(x)+' → '+plural(y);
    const severity=(a,b)=>change(sum(a,'boss'),sum(b,'boss'));
    const final=a=>a.filter(r=>r.map===16);
    const profiles=[...campaigns.values()];
    const pairScores=profiles.map(([a,b])=>sum(b,'boss')-sum(a,'boss'));
    const overall=table(['Wariant','Pełne kampanie','Ewakuacje','Zgony na trasie','Zgony na arenach','Zgony razem','Mediana czasu na arenie'],
        [before,after].map((a,i)=>[i?'Po':'Przed',plural(finishes(a)),plural(sum(a,'won')),plural(sum(a,'field')),
            plural(sum(a,'boss')),plural(sum(a,'deaths')),bossP50(winning(a))+' s']));
    const ranking=table(['Klasa','Ukończone','Zgony razem','Zgony na arenach','W tym Komendant','Śr. zgonów po','Kampanie bez zgonu po','90. percentyl zgonów po'],
        campaign.classes.map(c=>{
            const a=before.filter(r=>r.role===c.id),b=after.filter(r=>r.role===c.id);
            const runsForRole=profiles.map(([,run])=>run).filter(r=>r[0].role===c.id&&finishes(r)).map(run=>({deaths:sum(run,'deaths')}));
            return [c.namePL,change(finishes(a),finishes(b)),change(sum(a,'deaths'),sum(b,'deaths')),severity(a,b),
                severity(final(a),final(b)),fmt(sum(b,'deaths')/samples),runsForRole.filter(r=>r.deaths===0).length,
                runsForRole.length?pct(runsForRole,'deaths',.9):'—'];
        }));
    const levels=table(['Mapa','Zgony na arenie','W tym Taran','Zgony na trasie po','Mediana areny po','Mapy bez zgonu po'],
        campaign.maps.map(m=>{
            const a=before.filter(r=>r.map===m.id),b=after.filter(r=>r.map===m.id);
            return [m.id+'. '+m.namePL,severity(a,b),severity(a.filter(r=>r.role===5),b.filter(r=>r.role===5)),
                sum(b,'field'),bossP50(winning(b))+' s',ratio(noDeaths(b),b.length)];
        }));
    const byClass=table(['Klasa','Skrzynie','Ze sprzętem','Pancerze','Broń','Moduły','Zgodne z klasą'],
        [...campaign.classes,{namePL:'Łącznie',id:-1}].map(c=>{
            const a=c.id<0?after:after.filter(r=>r.role===c.id);
            return [c.namePL,plural(sum(a,'chest')),ratio(gross(a),sum(a,'chest')),plural(sum(a,'armor')),
                plural(sum(a,'guns')),plural(sum(a,'modules')),ratio(sum(a,'fit'),sum(a,'items'))];
        }));
    const byGrade=table(['Rzadkość','Pancerze','Broń','Moduły','Sztuki','Udział w sprzęcie'],
        grades.map((name,i)=>{
            const a=after.filter(r=>r.grade===i);
            return [name,...['armor','guns','modules','items'].map(f=>plural(sum(a,f))),ratio(sum(a,'items'),pieces)];
        }));
    const summary=`# Frontier UE • Balans bossów z 25 grudnia 2026

Warianty porównano na tych samych ${plural(pilots)} profilach. Każda klasa otrzymała ${plural(samples)} prób przejścia całej kampanii. Wariant „Przed” odtwarza zasady walk z wersji 091562b. „Po” wczytuje nowe parametry z kodu gry. Liczby ze strzałką oznaczają wynik przed korektą i po niej.

${overall}

Na arenach odnotowano o ${ratio(sum(before,'boss')-sum(after,'boss'),sum(before,'boss'))} mniej zgonów. Dla ${plural(pairScores.filter(v=>v<0).length)} profili wynik się poprawił, dla ${plural(pairScores.filter(v=>v>0).length)} pogorszył, a dla ${plural(pairScores.filter(v=>v===0).length)} pozostał taki sam. W końcowym wariancie ${plural(none)} profili ukończyło całą kampanię bez śmierci.

## Zmiany w grze

- Na mapach 6–15 pierwsze ostrzeżenie przed atakiem o zasięgu do 10 m trwa o 0,18 s dłużej. Przy podstawowej prędkości Tarana 4,65 m/s daje to do 84 cm dodatkowego ruchu. Liczy się zasięg techniki bossa. Zasada działa dla każdej klasy, również gdy pilot ma broń dystansową.
- Komendant na mapie 16 zadaje 50% bazowej siły ataku zamiast 60%. To zmniejszenie przyjmowanych obrażeń o jedną szóstą przy niezmienionym pancerzu. Sekwencje, przejścia faz i pociski zachowują dotychczasowe tempo.
- HP, pancerz, obrażenia graczy i progi nagród pozostały bez zmian. Karty bossów w bestiariuszu pokazują wartości wyjściowe po korekcie, przed eskalacją faz i redukcją obrażeń przez sprzęt pilota. Komendant uderza tarczą jeden raz.

## Przeżywalność

${ranking}

Średnia obejmuje rozpoczęte kampanie. Ostatnia kolumna wskazuje liczbę zgonów, której nie przekroczyło co najmniej 90% ukończonych kampanii danej klasy. Zgony gracza nie zerują pozostałego życia bossa.

${levels}

## Wyposażenie po ewakuacji

Wydano ${plural(chests)} skrzyń. Sprzęt trafił do ${plural(gross(after))} skrzyń, a ${plural(empty)} pozostało bez wyposażenia. Skrzynia może zawierać do trzech przedmiotów. Średnio na jedną skrzynię przypada ${fmt(pieces/chests,3)} sztuki. Zgodność obejmuje typ broni, wagę pancerza i wspólne moduły, bez sprawdzania miejsca w magazynie.

${byClass}

${byGrade}

Ścieżki losowania sprzętu są takie same w obu wariantach. Program sprawdza każdą parę zakończonych map pod kątem liczby przedmiotów, dopasowania, rzadkości i materiałów. Sprzęt mityczny wymaga mapy 18, poza badanym zakresem.

## Zakres i odtworzenie testu

Symulacja offline działa z krokiem 50 ms, bez uruchamiania silnika. Na mapach 1–15 model przybliża celność, ekspozycję, czas reakcji i ruch. Dla każdego profilu poziom umiejętności wynosi od 0,12 do 0,94. Taran podchodzi na 4,5 m. Strzelba wykorzystuje siedem promieni. Na mapie 16 działa kod pojedynku Komendanta, z pociskami i ruchem pilota wokół celu. Zmiana czasu ataku zmienia też kolejność losowań w walce. Wzrost liczby zgonów w pojedynczej grupie może wystąpić pomimo spadku w całej próbie.

Piloci walczą ze wszystkimi patrolami, rozwijają talenty i korzystają ze zdobytego sprzętu. Model pomija osłony, braki płynności, błędy nawigacji, zakupy i bonusy drużyny. Limit testu wynosi 12 zgonów na jednym bossie. Dane o śmierciach rzeczywistych graczy i wyniki bota w silniku należy analizować oddzielnie.

Z katalogu projektu uruchom \`node Tools/Survival.cjs ${seed} ${samples} --boss-pairs\`. Pliki \`campaign.csv\`, \`Kampanie.csv\`, \`Przezywalnosc.csv\` i \`Survival-25.md\` trafią do \`Saved/Survival/BossPairs-${seed}\`. Wymagane są Node.js i kompilator C++17.
`;
    write('Survival-25.md',summary);
    if(report)fs.writeFileSync(path.join(root,'Docs','Survival-25.md'),summary);
    console.log('PASS isolated boss pairs',pilots,'deathless campaigns',none,'empty chests',empty,'fit',sum(after,'fit'));
    process.exit(0);
}
const versions=table(['Wariant','Kampanie ukończone','Rozpoczęte mapy','Ewakuacje','Zgony','Zgony na rozpoczętą mapę','Zgony na arenie','Mediana zwycięskiej areny'],
    [before,after].map((a,i)=>[i?'Po':'Przed',finishes(a),plural(a.length),plural(sum(a,'won')),plural(sum(a,'deaths')),fmt(avg(a,'deaths')),plural(sum(a,'boss')),bossP50(winning(a))+' s']));
const classes=table(['Klasa','DPS przed → po¹','Ukończone przed → po','Zgony po','Na arenie po','Zgony na kampanię po','Bez śmierci na mapie po','Mediana walki po','Dopasowane przedmioty po'],
    campaign.classes.map(c=>{
        const old=before.filter(r=>r.role===c.id),a=after.filter(r=>r.role===c.id);
        return [c.namePL,fmt(old[0].dps,1)+' → '+fmt(a[0].dps,1),finishes(old)+' → '+finishes(a),sum(a,'deaths'),sum(a,'boss'),fmt(sum(a,'deaths')/samples),ratio(noDeaths(a),a.length,1),bossP50(winning(a))+' s',ratio(sum(a,'fit'),sum(a,'items'),1)];
    }));
const maps=table(['Mapa','Zgony','Na arenie','Bez śmierci','Mediana areny','Skrzynie','Zbroja','Broń','Moduły','Epickie','Legendarne'],
    campaign.maps.map(m=>{
        const a=after.filter(r=>r.map===m.id);
        return [m.id+'. '+m.namePL,sum(a,'deaths'),sum(a,'boss'),ratio(noDeaths(a),a.length,1),bossP50(winning(a))+' s',sum(a,'chest'),sum(a,'armor'),sum(a,'guns'),sum(a,'modules'),countGrade(a,3),countGrade(a,4)];
    }));
const loot=table(['Rzadkość','Zbroja','Broń','Moduły','Razem','Udział w sprzęcie'],
    [...grades,'Razem'].map((name,g)=>{
        const a=g===6?after:after.filter(r=>r.grade===g);
        return [name,sum(a,'armor'),sum(a,'guns'),sum(a,'modules'),sum(a,'items'),ratio(sum(a,'items'),pieces)];
    }));
const skills=table(['Grupa modelu','Kampanie','Zgony na kampanię','Mapy bez zgonu','Celność łączna'],
    ['Początkujący','Średniozaawansowani','Zaawansowani'].map((name,i)=>{
        const a=after.filter(r=>Math.floor(3*r.sample/samples)===i),n=a.filter(r=>r.map===1).length;
        return [name,n,n?fmt(sum(a,'deaths')/n):'—',ratio(noDeaths(a),a.length),ratio(sum(a,'hits'),sum(a,'fired'))];
    }));
const trialRows=sensitivity(seed,trials);
const control=sensitivity(228919,[[.03,140,20]]);
const calibration=table(['Leczenie na sekundę','HP Technika','Medyk, zgony na kampanię','Technik, zgony na kampanię'],
    trialRows.flatMap(([rate,hp,,role,,,,deaths],i)=>{
        if(role!==2)return [];
        const values=[fmt(rate*100,1).replace(',0','')+'%',hp,fmt(deaths,3),fmt(trialRows[i+1][7],3)];
        if(rate!==.03||hp!==140)return [values];
        for(const id of [2,3]) assert.equal(sum(after.filter(r=>r.role===id),'deaths')/samples,trialRows[i+id-2][7]);
        return [values.map(v=>'**'+v+'**')];
    }));
const comparison=table(['Mapa','Zgony ogółem przed → po','Zgony na arenie przed → po','Przeżycie bez zgonu przed → po','Mediana walki przed → po'],
    campaign.maps.slice(12).map(m=>{
        const a=before.filter(r=>r.map===m.id),b=after.filter(r=>r.map===m.id);
        return [m.id+'. '+m.namePL,sum(a,'deaths')+' → '+sum(b,'deaths'),sum(a,'boss')+' → '+sum(b,'boss'),
            ratio(noDeaths(a),a.length,1)+' → '+ratio(noDeaths(b),b.length,1),bossP50(winning(a))+' → '+bossP50(winning(b))+' s'];
    }));
const setTable=table(['Części jednej rzadkości','Profile przed','Profile po','Mapy z premią po','Efekt po zmianie'],
    [2,4,6].map((n,i)=>[n,usersWithSet(before,n),usersWithSet(after,n),plural(hasSet(after,n).length),
        ['+5% HP','−5% przyjmowanych obrażeń','Klasy ofensywne +12% obrażeń, wsparcie +6% obrażeń i −12% czasu odnowienia'][i]]));
const doc=`# Frontier UE • Przeżywalność, skrzynie i zestawy

Porównanie dawnych i bieżących zasad w modelu offline. Dla każdej wersji odtworzono ${plural(pilots)} kampanii, po ${samples} profili na klasę, z ziarnem ${seed}. Każdy profil rozpoczyna na pierwszej mapie i rozwija się aż do ewakuacji lub wyczerpania limitu prób. To prognoza zachowania reguł gry. Rzeczywiste próby w UE i wyniki graczy wymagają odrębnej interpretacji.

Wariant „Przed” odtwarza etap 7 dla pierwotnych pięciu klas. Taran wtedy nie istniał. Jego kolumna „Przed” pokazuje, jak poradziłby sobie z obecną strzelbą i talentami przy dawnych zasadach walk z bossami oraz starszym rozkładzie nagród. Wariant „Po” uwzględnia wszystkie grywalne modele broni z obu katalogów.

## Wynik

${versions}

Bez śmierci zakończyło się ${plural(noDeaths(after))} z ${plural(after.length)} rozpoczętych map (${ratio(noDeaths(after),after.length)}). Całą kampanię bez zgonu ukończyło ${none} profili. Licznik zwycięstw obejmuje ponowienia. Limit modelu wynosi 12 śmierci na jednym bossie. Po osiągnięciu limitu próba kończy się bez nagrody. Gra nie ma takiego limitu.

W obu wersjach boss zachowuje uszkodzenia przy ponowieniu tej samej misji. Mediany obejmują całą walkę do zwycięstwa, także wcześniejsze próby na danej mapie, bez czasu dojścia i ładowania. Przerwane walki nie wchodzą do median.

## Klasy i długość walk

${classes}

¹ Teoretyczny DPS ciągły na pierwszej mapie bez aktywnej mocy. Cykl obejmuje przeładowanie i odstępy między strzałami w magazynku. Każda klasa korzysta z jednego rodzaju broni. Zwiadowca używa karabinów snajperskich, Szturmowiec karabinów, Medyk pistoletów maszynowych, Technik laserów, Tytan broni ciężkiej, a Taran strzelb. Technik zaczyna ze Spectrą zamiast Atlasa. Tytan używa na początku własnego Cyclone.

Taran skraca dystans do 4,5 m. Po aktywacji Wyłomu od razu ładuje strzelbę, dostaje o 35% mniej obrażeń i zadaje o 40% więcej obrażeń trafieniami do 5 m. Symulacja sprawdza siedem promieni względem uproszczonej bryły celu. Pomija osłony i trafienia wielu przeciwników jednym strzałem.

Aktywny kamuflaż zwiększa siłę strzału o 20%, adrenalina o 15%. Tytan z aktywną mocą strzela o 50% szybciej. Profil Medyka odzyskuje 3% maksymalnych HP na sekundę w polu leczenia. Dron Technika pochłania połowę obrażeń właściciela. Wyniki dotyczą gry solo. Mechanika leczenia pilotów z tej samej wyprawy w promieniu 3,5 m oraz ochrony dronem w promieniu 6 m wymaga innych pilotów w tym samym świecie. Symulacja nie dolicza bonusów od sojuszników.

${skills}

### Kalibracja przeżywalności

W każdej próbie porównano po ${samples} kampanii Medyka i Technika. Pierwsza zmienna dotyczy tylko Medyka, druga tylko Technika. Pancerz Technika wynosi 20%. Wybrany wariant pogrubiono.

${calibration}

Kontrola z innym ziarnem 228919 dała odpowiednio ${fmt(control[0][7],3)} zgonu Medyka i ${fmt(control[1][7],3)} zgonu Technika na kampanię. Medyk jest szczególnie wrażliwy na czas przebywania w strefie leczenia. Przy 3% odzyskuje w niej maksymalnie 24% życia w podstawowych ośmiu sekundach. Technik otrzymuje 140 HP. Takie ustawienie zbliża jego przeżywalność do pozostałych postaci, przy zachowaniu defensywnej roli drona.

## Ostatnie areny

${comparison}

Limit sumy HP i pancerza bossa solo rośnie od 12 700 na pierwszej mapie do 27 700 na ostatniej, o 1000 na kolejny etap. Dotychczas rósł o 1540, do 35 800. Zachowano proporcje pancerza i zdrowia z Unity, z zaokrągleniem do punktu. Na mapach 13–15 czas ostrzeżenia wydłużono o 0,10 s i zmniejszono obrażenia bossów o 5%. Na mapach 6–15 pierwsze ostrzeżenie dla technik o zasięgu do 10 m trwa dodatkowo o 0,18 s dłużej. Komendant zadaje 50% bazowych obrażeń. Zachował sekwencje ataków, powtórki ostrzału i eskalację w kolejnych fazach.

Ostatnia arena korzysta z osobnego modelu ruchu. Gracz krąży wokół środka placu i czasami zatrzymuje się przed strzałem. Na pozostałych mapach pozycjonowanie i reakcje na ostrzeżenia są przybliżone. Przebieg walki z Komendantem zależy od wybranej trasy, dlatego szczególnie ważna jest niezależna weryfikacja w silniku.

## Wszystkie mapy po zmianach

${maps}

## Nagrody po ewakuacji

Każde ukończenie gwarantuje skrzynię. Łącznie przyznano ${plural(chests)} skrzyń na ${plural(afterWon.length)} ewakuacji (${ratio(chests,afterWon.length)}). Przed zmianami było ich ${plural(sum(before,'chest'))} na ${plural(beforeWon.length)} ewakuacji (${ratio(sum(before,'chest'),beforeWon.length)}).

Sprzęt pojawił się po ${plural(gross(after))} ewakuacjach (${ratio(gross(after),afterWon.length)}). W ${plural(empty)} skrzyniach (${ratio(empty,chests)}) były nagrody bez wyposażenia. Skrzynia może zawierać do trzech przedmiotów. Średnio na ewakuację przypada ${fmt(pieces/afterWon.length)} sztuki.

W 70% losowań wagi pancerza i rodzaju broni pula ogranicza się do wyposażenia zgodnego z klasą. W pozostałych 30% wciąż można trafić pasujący przedmiot. Moduły są wspólne dla wszystkich klas. Dopasowanie wzrosło z ${ratio(sum(before,'fit'),sum(before,'items'))} do ${ratio(sum(after,'fit'),pieces)} (${plural(sum(after,'fit'))} z ${plural(pieces)}). Mierzona jest zgodność typu i wagi bez wymogu wolnego miejsca w magazynie.

${loot}

Wspólna rzadkość jest losowana raz na skrzynię. Sprzęt mityczny wymaga mapy 18 i poziomu 35, więc na mapach 1–16 liczba takich dropów musi wynosić zero. Moduły są dostępne od drugiej mapy. Materiały z bossów, przeciwników i fragmentów wyszczególniono w pliku Przezywalnosc.csv. Wyniki nie obejmują premii z sekretów.

## Premie pancerza

${setTable}

Liczymy użycie na początku misji. Próg wyższy uwzględnia wszystkie niższe premie. Każdy profil i każdą mapę liczymy raz w danym progu. Strategia wybiera najrzadszą dostępną część dla danego miejsca. To może rozbić komplet. Zestaw składający się z sześciu części nadal pojawia się rzadko w pojedynczym przejściu bez zakupów i powtarzania map.

## Założenia i odtwarzanie

- Skrypt odczytuje Campaign.json i ColonyRoutes.bin. Rozmieszczenie grup, dobór gatunków, ataki, fazy, część reguł talentów, magazyn, rzadkość i dopasowanie pochodzą ze wspólnych nagłówków C++. Losowania sprzętu odtwarzają logikę nagród UE.
- Dla każdej klasy stosujemy tę samą serię poziomów umiejętności od 0,12 do 0,94. Prawdopodobieństwo trafienia wynosi od około 52% do 74% dla patroli i od 71% do 93% dla bossa. Uwzględniamy zmianę celu, pauzy w ostrzale, przeładowanie, odnowienie uników i aktywację mocy. Ruch medyka ogranicza czas w polu leczenia. Model pomija dodatkowy kontakt szarży Tytana.
- Krok symulacji wynosi 50 ms. Na mapach 1–15 używamy rozkładów błędów zależnych od szybkości gracza, czasu ostrzeżenia i typu ataku. Grupy 1–3 przeciwników są zwalczane kolejno bez automatycznego leczenia między walkami. Na mapie 16 kod Komendanta przelicza rzeczywiste pociski, pola trafień i fazy.
- Gracz eliminuje wszystkie patrole, zbiera XP i rozwija talenty do dwóch rang na każdy talent. Kupuje pierwszy magazyn po zebraniu zasobów, wybiera broń o najwyższym ciągłym DPS oraz zgodne pancerze i moduły. Zadania poboczne wykonuje z prawdopodobieństwem zależnym od profilu. Brak badawczych wzmocnień, kupowanych przedmiotów, zmian broni w trakcie misji i premii pogodowych. Zakładamy pomyślne wykonanie celów i ewakuację po zwycięstwie. Nie modelujemy nawigacji, przeszkód, opóźnień urządzenia ani decyzji o wyjściu z gry.
- Odrębne strumienie walki i łupów oraz uporządkowanie pokonanych przeciwników według gatunku pozwalają porównywać te same profile. Dla zgodności z poprzednim wariantem model pomija jeden wynik generatora liczb losowych przy gwarantowanej skrzyni. Sprawdzamy zgodność zdobytych poziomów, liczby zabitych przeciwników i standardowych materiałów. Wspólne skrzynie mają tę samą rzadkość. Zmiana puli celowanego łupu zmienia losowanie wyposażenia.
- Zestawienie ośmiu wariantów leczenia i HP generuje polecenie \`node Tools/Survival.cjs 20261223 200 --calibrate\`. Wyniki trafiają do Saved/Survival/sensitivity-20261223.csv. Zmiana pierwszej liczby pozwala sprawdzić inne ziarno.
- Uruchom z katalogu projektu polecenie \`node Tools/Survival.cjs ${seed} ${samples}\`. Wymagane są Node.js i kompilator C++17. Plik Saved/Survival/campaign.csv zawiera każdy przebieg mapy. Kampanie.csv podsumowuje pary profili, a Przezywalnosc.csv zawiera rozkład na mapy i klasy dla obu wersji. Przełącznik \`--report\` odświeża dokumentację dla głównego zestawu prób.
`;
write('Przezywalnosc.md',doc);
console.log('PASS paired runs',campaigns.size,'without deaths',none,'deathless maps',noDeaths(after),'chests without equipment',empty,'fit',sum(after,'fit'));
