'use strict';
// node Tools/B7Compare.cjs first/metrics.json second/metrics.json [report.md]
const fs=require('node:fs'),assert=require('node:assert/strict');
const [a,b]=process.argv.slice(2,4).map(p=>JSON.parse(fs.readFileSync(p,'utf8')));
assert.notEqual(a.seed,b.seed);
for(const key of ['samples','teams','campaign','exposed','builds'])assert.deepEqual(a[key],b[key],key);
const names=['Zwiadowca','Szturmowiec','Medyk','Technik','Tytan','Taran'];
for(const run of [a,b]){
    assert(!run.legacy&&run.exposed&&run.samples===1000&&run.teams>=100);
    assert.equal(run.roles.length,6);
    const [,soldier,medic,tech,titan]=run.roles;
    for(const support of [medic,tech]){
        assert(support.dps<soldier.dps && support.dps<titan.dps,'role DPS');
    }
    assert(medic.deaths<titan.deaths,'Medic survival');
    assert(run.solo.withinThree>run.solo.controlWithinThree&&run.solo.bossKits>0);
    assert(run.crew.deaths<run.crew.controlDeaths&&run.crew.kits<run.crew.controlKits);
    assert(run.crew.healed>0&&run.crew.protected>0);
    assert.equal(run.byMap.length,15);
    for(const m of run.byMap)assert(m.bossKits>0&&m.p90>=m.p50&&m.p50>0);
}
const dec=(x,n=1)=>x.toFixed(n).replace('.',',');
const pair=(calc,n)=>[a,b].map(r=>dec(calc(r),n)).join(' / ');
const rows=['# B7 · Powtarzalność pod presją','',
    'W każdej komórce pierwsza wartość dotyczy ziarna '+a.seed+', druga '+b.seed+'. Przy każdym ziarnie 15 000 prób z apteczkami na klasę oraz tyle samo sparowanych kontroli bez leczenia z przedmiotów. Mierzymy wynik modelu spotkań. Nie badamy wydajności urządzenia ani zręczności człowieka.','',
    '| Klasa | DPS | Zgony na mapę | Mediana walki z bossem [s] | Zgony na mapie 15 |',
    '|---|---:|---:|---:|---:|'];
for(const [i,name] of names.entries()){
    const p=(fn,n)=>pair(r=>fn(r.roles[i]),n);
    rows.push('| '+[name,p(x=>x.dps),p(x=>x.deaths/15000,3),p(x=>x.arena),p(x=>x.lastDeaths/1000,3)].join(' | ')+' |');
}
rows.push('','W obu próbach Medyk i Technik ustępują obrażeniami Tytanowi i Szturmowcowi, a Medyk ginie rzadziej niż Tytan. Taran wymaga podejścia w zasięg strzelby. [Osobna próba zasięgu](B7-Zasieg.md) pokazuje koszt tej przewagi w zwarciu.','',
    'Ukończenia solo przy najwyżej dwóch zgonach z apteczkami wyniosły '+pair(r=>r.solo.withinThree/900,2)+'%, bez apteczek '+pair(r=>r.solo.controlWithinThree/900,2)+'%. To próg analityczny. Solo pozwala na kolejne podejścia.','',
    'W '+(a.teams*60)+' trójkach na serię zarejestrowano '+pair(r=>r.crew.deaths,0)+' zgonów przy aktywnym wsparciu i '+pair(r=>r.crew.controlDeaths,0)+' po wyłączeniu pomocy innym. Zużycie apteczek wyniosło odpowiednio '+pair(r=>r.crew.kits,0)+' i '+pair(r=>r.crew.controlKits,0)+'. Porównanie dotyczy tych samych składów, nie drużyn bez Medyka i Technika.','',
    'Do odtworzenia uruchom dla obu ziaren `node Tools/B7.cjs ZIARNO 1000 '+a.teams+' --exposed`, następnie `node Tools/B7Compare.cjs A/metrics.json B/metrics.json wynik.md`. A i B to katalogi wyników pod Saved/B7.','');
if(process.argv[4])fs.writeFileSync(process.argv[4],rows.join('\n'));
console.log('PASS B7 roles, medicine, support and map coverage',a.seed,b.seed);
