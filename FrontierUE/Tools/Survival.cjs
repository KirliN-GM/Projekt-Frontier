// node Tools/Survival.cjs [seed] [campaigns per class]. Replays both versions.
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
const [seed=20261223,samples=200]=args;
assert(Number.isInteger(samples)&&samples>0&&samples<=1000);
assert(Number.isInteger(seed)&&seed>0&&seed<=0xffffffff);
const input=[];
function send(...values){assert(values.every(Number.isFinite));input.push(values.join(' '));}
send(samples,seed);
const defs=[...campaign.weapons.filter(d=>d.playable),...campaign.modules];
assert.equal(campaign.classes.length,5);assert.equal(campaign.maps.length,16);
send(defs.length,campaign.loot.victoryChestPercent);
for(const d of defs)send(d.category,d.slot,d.level,d.capacity,d.damage,d.rate,d.accuracy,d.range,d.reload);
for(const c of campaign.classes){
    const gun=defs.findIndex(d=>d.id===c.weapon);assert(gun>=0);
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
const out=path.join(process.env.FRONTIER_TEST_OUTPUT || path.join(root,'Saved'),'Survival');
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
    input:[samples+' '+runSeed,...input.slice(1)].join('\n')+'\n',encoding:'utf8',maxBuffer:24*1024*1024});
const trials=[[.06,110,20],[.045,118,20],[.04,120,20],[.035,122,20],[.03,125,20],[.025,128,20],[.02,110,28],[.015,110,30]];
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
const result=simulate([]);
const fields='tuned sample role skill map won level dps field boss seconds kills fired hits chest armor guns modules fit grade scrap alloys circuits cores crystals antimatter'.split(' ');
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
const pilots=samples*5;
const campaigns=new Map();
const key=r=>r.sample*5+r.role;
for(const r of rows){
    assert(r.hits<=r.fired && r.fired>0 && r.seconds>0);
    assert(r.items<=3*r.chest && r.fit<=r.items && r.chest<=r.won);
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
    for(const r of a) if(r.won && b[r.map-1]?.won){
        // Paired routes and loot must agree, even though shot counts change.
        for(const f of ['kills','grade','chest','level','armor','guns','modules','fit'])
            assert.equal(r[f],b[r.map-1][f]);
    }
}
const ratio=(x,n,dec=2)=>n?(100*x/n).toFixed(dec).replace('.',',')+'%':'—';
const fmt=(x,n=2)=>x.toFixed(n).replace('.',',');
const plural=n=>String(n).replace(/\B(?=(\d{3})+(?!\d))/g,' ');
const gross=a=>a.filter(r=>r.items>0).length;
const empty=chests-gross(after);
const none=[...campaigns.values()].filter(([,b])=>finishes(b)&&!sum(b,'deaths')).length;
const rowsByMap=[['wariant','klasa','mapa','nazwa','podejścia do mapy','ewakuacje','bez śmierci','zgony przed areną','zgony na arenie','mediana walki w s','skrzynie','skrzynie bez sprzętu','pancerze','broń','moduły','zgodne z klasą',...grades,...campaign.loot.materials.map(m=>m.namePL)]];
for(const [label,list] of [['Przed',before],['Po',after]]){
    for(const c of campaign.classes)for(const m of campaign.maps){
        const a=list.filter(r=>r.role===c.id&&r.map===m.id);
        const b=a.filter(r=>r.won);
        rowsByMap.push([label,c.namePL,m.id,m.namePL,a.length,b.length,noDeaths(a),sum(a,'field'),sum(a,'boss'),
            b.length?fmt(pct(b,'seconds',.5),1):'',sum(a,'chest'),sum(a,'chest')-gross(a),sum(a,'armor'),sum(a,'guns'),sum(a,'modules'),sum(a,'fit'),
            ...grades.map((_,g)=>countGrade(a,g)),...fields.slice(-6).map(f=>sum(a,f))]);
    }
}
const runs=[['nr','klasa','umiejętności','mapy przed','zgony przed','mapy po','zgony po','w tym na arenie po','skrzynie po','pancerze po','broń po','moduły po','zgodne po',...grades]];
for(const [id,[a,b]] of campaigns){
    runs.push([id+1,campaign.classes[b[0].role].namePL,fmt(b[0].skill,3),sum(a,'won'),sum(a,'deaths'),sum(b,'won'),sum(b,'deaths'),sum(b,'boss'),
        sum(b,'chest'),sum(b,'armor'),sum(b,'guns'),sum(b,'modules'),sum(b,'fit'),...grades.map((_,g)=>countGrade(b,g))]);
}
const report=process.argv.includes('--report');
if(report){
    assert.equal(seed,20261223);assert.equal(samples,200);
    assert.equal(finishes(after),pilots);
    assert(Math.abs(chests/after.length-.8)<.015);
}
const write=(name,body)=>fs.writeFileSync(path.join(report?path.join(root,'Docs'):out,name),body);
const csv=a=>'\ufeff'+a.map(row=>row.map(v=>String(v).replaceAll('"','""')).map(v=>/[;"\n]/.test(v)?'"'+v+'"':v).join(';')).join('\n')+'\n';
write('Przezywalnosc.csv',csv(rowsByMap));
write('Kampanie.csv',csv(runs));
const winning=list=>list.filter(r=>r.won);
const beforeWon=winning(before),afterWon=winning(after);
const bossP50=list=>list.length?fmt(pct(list,'seconds',.5),1):'—';
const table=(header,lines)=>[header,header.map(()=> '---'),...lines].map(row=>'| '+row.join(' | ')+' |').join('\n');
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
const trialRows=sensitivity(seed,trials.filter(([rate])=>[.06,.04,.035,.03,.025].includes(rate)));
const control=sensitivity(228919,[[.03,125,20]]);
const calibration=table(['Leczenie na sekundę','HP Technika','Medyk, zgony na kampanię','Technik, zgony na kampanię'],
    trialRows.flatMap(([rate,hp,,role,,,,deaths],i)=>{
        if(role!==2)return [];
        const values=[fmt(rate*100,1).replace(',0','')+'%',hp,fmt(deaths,3),fmt(trialRows[i+1][7],3)];
        if(rate!==.03)return [values];
        for(const id of [2,3]) assert.equal(sum(after.filter(r=>r.role===id),'deaths')/samples,trialRows[i+id-2][7]);
        return [values.map(v=>'**'+v+'**')];
    }));
const doc=`# Frontier UE • Przeżywalność i łupy

Porównanie offline dwóch wariantów walki dla ${plural(pilots)} kampanii każdy. Każda klasa ma ${samples} profili. Seed ${seed}. Model wykorzystuje dane projektu i wybrane reguły C++ gry. Nie mierzy skuteczności graczy w uruchomionym Unreal Engine.

## Wynik

${versions}

W nowym wariancie bez śmierci zakończyło się ${plural(noDeaths(after))} z ${plural(after.length)} rozpoczętych map (${ratio(noDeaths(after),after.length)}). Całą kampanię bez zgonu ukończyło ${none} profili. Licznik zwycięstw obejmuje ponowienia. Limit modelu to 12 śmierci na jednym bossie. Po osiągnięciu limitu próba kończy się bez nagrody, a kolejne mapy pozostają nieodwiedzone. Gra nie ma takiego limitu.

Przed korektą do Komendanta dotarło ${before.filter(r=>r.map===16).length} profili. Rekonstrukcja poprzedniego wariantu zeruje obrażenia po śmierci na arenach 2–16. Po zmianie boss zachowuje uszkodzenia przy ponowieniu tej samej misji. Różnica w ukończeniach silnie zależy od tego założenia, liczby ponowień i ruchu na ostatniej arenie. Mediany obejmują całą walkę do zwycięstwa, także wcześniejsze próby na danej mapie, bez czasu dojścia i ładowania. Przerwane walki nie wchodzą do median.

## Klasy i długość walk

${classes}

### Kalibracja przeżywalności

Medyk odzyskuje 3% maksymalnych HP na sekundę, kiedy pozostaje w polu leczenia. W ciągu podstawowych ośmiu sekund może odzyskać 24% HP. Technik otrzymuje 125 HP na starcie i zachowuje 20% pancerza. Względem pierwszego wariantu z wyrównanym DPS rozrzut średniej liczby zgonów wyraźnie zmalał. Poniższe porównanie izoluje te dwie korekty przy tych samych broniach, przeciwnikach i zasadach ponawiania walki.

${calibration}

Próby kalibracyjne obejmowały po ${samples} kampanii każdej z dwóch klas, seed ${seed}. W dodatkowej próbie z seedem 228919 wybrany wariant dał odpowiednio ${fmt(control[0][7],3)} i ${fmt(control[1][7],3)} zgonu na kampanię. Medyk zachowuje najlepszą średnią przeżywalność oraz istotną przewagę w liczbie kampanii bez zgonów. Jego wynik jest szczególnie wrażliwy na czas przebywania w polu leczenia.

¹ Teoretyczny DPS ciągły na pierwszej mapie, bez mocy. Czas cyklu to przeładowanie plus liczba odstępów między strzałami w magazynku podzielona przez szybkostrzelność. Profil porównuje dostępne bronie. Tytan może już na starcie używać Atlasa z tej samej zbrojowni. Własny Cyclone daje po korekcie 161,1 DPS. Zwiadowca zachowuje krótki, silny ostrzał i długą przerwę. Medyk ma przewagę w przeżywalności dzięki leczeniu. Technik wymaga najwięcej uwagi podczas prób z graczami.

Krzywa wytrzymałości przeciwnika na arenie ogranicza sumę HP i pancerza od 12 700 na pierwszej mapie do 35 800 na ostatniej. Proporcje pozostają takie jak w Unity, z zaokrągleniem do punktu. Komendant korzysta z siły ataków z karty i wzrostu o 4% na każdą kolejną fazę. W poprzednim wariancie dodatkowy mnożnik wynosił 1,825.

${skills}

## Mapy po zmianach

${maps}

Na ostatniej arenie wykorzystano osobny silnik pojedynku i ruch po okręgu. Na pozostałych mapach pozycjonowanie i uniki przed ostrzeżeniami są przybliżone. Skok liczby zgonów przy Komendancie należy sprawdzić w grze, zanim ponownie zmniejszy się jego siłę.

## Nagrody po ewakuacji

Po zmianach wypadło ${plural(chests)} skrzyń na ${plural(afterWon.length)} ewakuacji (${ratio(chests,afterWon.length)}, reguła 80%). Przed korektą było ich ${plural(sum(before,'chest'))} na ${plural(beforeWon.length)} ewakuacji (${ratio(sum(before,'chest'),beforeWon.length)}). Porównywanie samych sum byłoby mylące, bo różni się liczba ukończonych map.

Sprzęt pojawił się po ${plural(gross(after))} ewakuacjach (${ratio(gross(after),afterWon.length)}). W ${plural(empty)} skrzyniach (${ratio(empty,chests)}) były nagrody bez wyposażenia. Skrzynia może zawierać do trzech przedmiotów. Średnio na ewakuację przypada ${fmt(pieces/afterWon.length)} sztuki. Z klasą odbierającą łup zgodnych było ${plural(sum(after,'fit'))} sztuk (${ratio(sum(after,'fit'),pieces)}). To zgodność typu i wagi, bez wymogu wolnego miejsca w magazynie.

${loot}

Wspólna rzadkość jest losowana raz na skrzynię. Sprzęt mityczny wymaga mapy 18 i poziomu 35, więc na mapach 1–16 liczba takich dropów musi wynosić zero. Moduły są dostępne od drugiej mapy. Materiały z bossów, przeciwników i fragmentów wyszczególniono w pliku Przezywalnosc.csv. Wyniki nie obejmują premii z sekretów.

## Założenia i odtwarzanie

- Skrypt odczytuje Campaign.json i ColonyRoutes.bin. Rozmieszczenie grup, dobór gatunków, ataki, fazy, część reguł talentów, magazyn, rzadkość i dopasowanie pochodzą ze wspólnych nagłówków C++. Pola i warunki losowań sprzętu odtwarzają logikę nagród UE.
- Dla każdej klasy stosujemy tę samą serię poziomów umiejętności od 0,12 do 0,94. Prawdopodobieństwo trafienia wynosi od około 52% do 74% dla patroli i od 71% do 93% dla bossa. Uwzględniamy zmianę celu, pauzy w ostrzale, przeładowanie, odnowienie uników i aktywację mocy. Ruch medyka ogranicza czas w polu leczenia. Model pomija dodatkowy kontakt szarży Tytana.
- Krok symulacji wynosi 50 ms. Na mapach 1–15 używamy rozkładów błędów zależnych od szybkości gracza, czasu ostrzeżenia i typu ataku. Grupy 1–3 przeciwników są zwalczane kolejno bez automatycznego leczenia między walkami. Na mapie 16 kod komendanta przelicza rzeczywiste pociski, pola trafień i fazy. Każdy profil ma tendencję do ruchu wokół środka areny i okresowo zatrzymuje się, by ponownie wycelować.
- Gracz eliminuje wszystkie patrole, zbiera XP i rozwija talenty do dwóch rang na każdy talent. Kupuje pierwszy magazyn po zebraniu zasobów, wybiera broń o najwyższym ciągłym DPS oraz zgodne pancerze i moduły. Zadania poboczne wykonuje z prawdopodobieństwem zależnym od profilu. Brak badawczych wzmocnień, kupowanych przedmiotów, zmian broni w trakcie misji i premii pogodowych. Zakładamy pomyślne wykonanie celów i ewakuację po zwycięstwie. Nie modelujemy nawigacji, przeszkód, opóźnień urządzenia ani decyzji o wyjściu z gry.
- Odrębne strumienie walki i łupów oraz uporządkowanie pokonanych przeciwników według gatunku gwarantują identyczny wynik losowania nagrody przy porównaniu tej samej ukończonej misji danego profilu. Po zmianie dłuższa kampania daje więcej szans na wyposażenie.
- Zestawienie ośmiu wariantów leczenia, HP i pancerza obu klas generuje polecenie \`node Tools/Survival.cjs 20261223 200 --calibrate\`. Wyniki trafiają do Saved/Survival/sensitivity-20261223.csv. Zmiana pierwszej liczby pozwala sprawdzić inny seed.
- Uruchom z katalogu projektu polecenie \`node Tools/Survival.cjs ${seed} ${samples}\`. Wymagane są Node.js i kompilator C++17. Plik Saved/Survival/campaign.csv zawiera każdy przebieg mapy. Kampanie.csv podsumowuje pary profili, a Przezywalnosc.csv zawiera rozkład na mapy i klasy dla obu wersji. Przełącznik \`--report\` odświeża dokumentację dla głównego zestawu prób.
`;
write('Przezywalnosc.md',doc);
console.log('PASS paired runs',campaigns.size,'without deaths',none,'deathless maps',noDeaths(after),'chests without equipment',empty,'fit',sum(after,'fit'));
