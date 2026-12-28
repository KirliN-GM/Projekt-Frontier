// Derive the report and every map/profile/aim/control cell from the raw rows.
// Fail on missing or misordered pairs, missing parties and reversed role goals.
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');

module.exports=function report({out,seed,samples,teams,campaign,fields,rows,builds,exposed=false,legacy=false}){
    const classes=campaign.classes.map(c=>c.namePL);
    const maps=campaign.maps.slice(0,15);
    const names=['solo_control','solo_kits','crew_control','crew_support'];
    function totals(){
        const acc=Object.fromEntries(fields.slice(7).map(k=>[k,0]));
        return {...acc,n:0,deaths:0,deathless:0,withinThree:0,kits:0,withKit:0,ttk:[],better:0,worse:0};
    }
    function add(acc,r,control){
        for(const key of fields.slice(7))acc[key]+=r[key];
        acc.n++;
        const deaths=r.field+r.boss;
        acc.deaths+=deaths;
        acc.deathless+=+(!deaths&&r.won);
        acc.withinThree+=+(deaths<3&&r.won);
        acc.kits+=r.small+r.large;
        acc.withKit+=+(r.small+r.large>0);
        if(r.won&&r.arena>0)acc.ttk.push(r.arena);
        if(control){
            const delta=deaths-control.field-control.boss;
            if(delta<0) acc.better++;
            if(delta>0) acc.worse++;
        }
    }
    const cells=new Map();
    function group(...key){
        const id=key.join(':');
        if(!cells.has(id))cells.set(id,totals());
        return cells.get(id);
    }
    let index=0;
    for(let sample=0;sample<samples;sample++)for(const m of maps)
    for(let leader=0;leader<6;leader++){
        const control=[];
        const trio=leader!==2&&leader!==3&&sample<teams;
        for(let mode=0;mode<(trio?4:2);mode++){
            const party=mode<2?[leader]:[leader,2,3];
            let assigned=0,win;
            for(const role of party){
                const values=rows[index++].split(',').map(Number);
                assert(values.length===fields.length&&values.every(Number.isFinite));
                const r=Object.fromEntries(fields.map((f,i)=>[f,values[i]]));
                assert(r.mode===mode&&r.sample===sample&&r.map===m.id&&r.tier===((sample>>1)%2)&&
                    r.assist===1-sample%2&&r.leader===leader&&r.role===role);
                assert([0,1].includes(r.won)&&values.slice(7).every(x=>x>=0));
                assert(!mode?!r.healed&&!r.small&&!r.large:!r.small&&!r.large||r.healed>0);
                assert(!r.given||mode===3&&role===2);
                assert(!r.prevented||mode===3&&role===3);
                assert(!r.self||role===2);
                assert(win===undefined||win===r.won);
                win=r.won;
                assigned+=r.jobs;
                if(mode%2===0)control[role]=r;
                const base=mode%2?control[role]:null;
                add(group(mode),r,base);
                add(group(mode,'role',role),r,base);
                add(group(mode,'map',m.id),r,base);
                add(group(mode,'class',r.tier,r.assist,role),r,base);
                add(group(mode,'layout',m.id,r.tier,r.assist,leader,role),r,base);
                add(group(mode,'party',leader),r,base);
            }
            if(win)assert.equal(assigned,m.objectives.length);
        }
    }
    assert.equal(index,rows.length);
    assert.equal(group(1).n,90*samples);
    assert.equal(group(3).n,180*teams);
    assert(group(1).small>0&&group(1).bossKits>0&&group(3).given>0&&group(3).prevented>0);

    const fmt=(n,d=1)=>n.toFixed(d).replace('.',',');
    const rate=(v,n)=>fmt(100*v/n,2)+'%';
    const avg=(g,k,d=2)=>fmt(g[k]/g.n,d);
    const dps=g=>g.useful/g.elapsed;
    const quantile=(g,q)=>{
        if(!g.ttk.length)return NaN;
        g.ttk.sort((a,b)=>a-b);
        return g.ttk[Math.ceil(g.ttk.length*q)-1];
    };
    const exportRows=['mode,map,tier,assist,leader,role,n,won,withinThree,deathless,fieldDeaths,bossDeaths,shots,hits,small,large,usesAtBoss,anyKits,kills,objectives,combatSeconds,bossSeconds,usefulDmg,bossDmg,effectiveKitHP,wastedKitHP,selfHP,alliedHP,shieldedHP,incomingHP,beatsControl,losesToControl,bossP50,bossP90'];
    for(const [key,g] of cells){
        if(!key.includes(':layout:'))continue;
        const [mode,,map,tier,assist,leader,role]=key.split(':').map(Number);
        assert.equal(g.n,(mode<2?samples:teams)/4);
        const times=[.5,.9].map(q=>g.ttk.length?quantile(g,q):'');
        const values=[names[mode],map,tier,assist,leader,role,g.n,g.won,g.withinThree,g.deathless,g.field,g.boss,
            g.shots,g.hits,g.small,g.large,g.bossKits,g.withKit,g.kills,g.jobs,g.elapsed,g.arena,g.useful,g.bossDmg,
            g.healed,g.overflow,g.self,g.given,g.prevented,g.hurt,g.better,g.worse,...times];
        exportRows.push(values.map(x=>typeof x==='number'?+x.toFixed(3):x).join(','));
    }
    assert.equal(exportRows.length,1+15*4*(6*2+4*3*2));
    fs.writeFileSync(path.join(out,'breakdown.csv'),exportRows.join('\n')+'\n');
    const solo=group(1),off=group(0),team=group(3),noTeam=group(2);
    const summary=[];
    const values={
        seed,samples,teams,exposed,legacy,
        solo:{wins:solo.won,withinThree:solo.withinThree,controlWithinThree:off.withinThree,
            deaths:solo.deaths,controlDeaths:off.deaths,small:solo.small,large:solo.large,bossKits:solo.bossKits},
        crew:{deaths:team.deaths,controlDeaths:noTeam.deaths,kits:team.kits,controlKits:noTeam.kits,
            healed:team.given*3/team.n,protected:team.prevented*3/team.n},
        roles:classes.map((_,role)=>{
            const g=group(1,'role',role);
            const last=[];
            for(const tier of [0,1]) for(const assist of [0,1])
                last.push(group(1,'layout',15,tier,assist,role,role));
            return {dps:dps(g),deaths:g.deaths,arena:quantile(g,.5),kits:g.kits,withinThree:g.withinThree,
                lastDeaths:last.reduce((sum,c)=>sum+c.deaths,0),
                lastKits:last.reduce((sum,c)=>sum+c.kits,0)};
        }),
        end:group(1,'map',15).deaths,
        byMap:maps.map(m=>{
            const g=group(1,'map',m.id),ctrl=group(0,'map',m.id);
            return {field:g.field,boss:g.boss,kits:g.kits,bossKits:g.bossKits,withinThree:g.withinThree,
                controlWithinThree:ctrl.withinThree,p50:quantile(g,.5),p90:quantile(g,.9)};
        }),
        campaign:maps.map(m=>[m.id,m.hp,m.armor,m.objectives.length]),builds
    };
    function line(s=''){summary.push(s);}
    function table(headers,entries){
        line('| '+headers.join(' | ')+' |');
        line('|'+headers.map((_,i)=>i?'---:':'---').join('|')+'|');
        for(const row of entries)line('| '+row.join(' | ')+' |');
        line();
    }
    line('# B7. Klasy, wyposażenie, apteczki i wsparcie');
    line();
    line('Wyniki symulacji walki na mapach 1–15. Ziarno '+seed+'.');
    line();
    if(exposed){
        line('Wariant zwiększonej ekspozycji. Co 6 s pilot na 1,8 s przerywa strzał i podejście do celu. Wskaźnik błędu zejścia z linii ataku zwiększono o 18 punktów procentowych przed ograniczeniem do 55%. Szansę wykonania uniku zmniejszono o połowę, a rozpiętość ruchu w poprzek pola wsparcia zwiększono do 8 m. Przeciwnicy kontynuują ataki. Parametry gry, ekwipunek, początkowy zapas apteczek i polityka leczenia są takie jak w wariancie podstawowym.');
        line();
    }
    if(legacy){
        line('Historyczna reguła Medyka. Leczenie własne wymaga przebywania w pierwotnym polu o promieniu 3,5 m i wynosi 3% maksymalnego HP na sekundę. Obie umiejętności wsparcia sojuszników mają obecny zasięg 10 m.');
        line();
    }
    line('## Wnioski');
    line();
    line('Przeprowadzono '+solo.n+' par solo i '+team.n/3+' par w składach trzyosobowych. W każdej parze zachowano mapę, broń, pancerz, poziom, tryb celowania, rozkład przeciwników i początkowe ziarna zachowania gracza. Zwycięstwo w modelu oznacza wykonanie głównych celów i pokonanie bossa. Nie obejmuje powrotu do statku.');
    line();
    const rd=classes.map((_,r)=>group(1,'role',r));
    line('Medyk osiągnął '+fmt(dps(rd[2]))+' DPS, Tytan '+fmt(dps(rd[4]))+', a Szturmowiec '+fmt(dps(rd[1]))+'. Średnia liczba zgonów na mapę wyniosła '+avg(rd[2],'deaths',3)+' u Medyka i '+avg(rd[4],'deaths',3)+' u Tytana.');
    line();
    line('W grupie korzystającej z apteczek wystąpiło '+solo.deaths+' zgonów. Przy wyłączonym użyciu tych samych zapasów wystąpiło ich '+off.deaths+'. W '+solo.better+' parach odnotowano mniej zgonów po włączeniu apteczek, w '+solo.worse+' więcej i w '+(solo.n-solo.better-solo.worse)+' tyle samo. Odrodzenie wpływa na dalsze czasy odnowienia i kolejność ataków, więc pojedyncza para może mieć wynik przeciwny do średniej.');
    line();
    line('W trzech życiach ukończono '+solo.withinThree+' z '+solo.n+' prób z apteczkami ('+rate(solo.withinThree,solo.n)+') i '+off.withinThree+' prób kontrolnych ('+rate(off.withinThree,off.n)+').');
    line();
    line('## Skuteczność klas solo');
    line();
    line('Liczba symulacji głównych dla każdej kombinacji klasy i mapy wynosi '+samples+'. Kolumna „≤ 2 zgony” oznacza ukończenie w trzech życiach. W trybie solo UE pozwala ponawiać walkę z zachowaniem postępu, więc po trzecim zgonie kontynuowano do zwycięstwa albo do limitu bezpieczeństwa 40 zgonów. Czas przy bossie obejmuje walkę po odrodzeniu. DPS liczy wyłącznie zdjęty pancerz i HP na sekundę walki łącznie z przeładowaniem i unikami.');
    line();
    table(['Klasa','Zgony','Na próbę','Kontrola / próbę','Bez zgonu','≤ 2 zgony','DPS','DPS na bossie','Boss P50 / P90 [s]'],
        rd.map((g,i)=>[classes[i],g.deaths,avg(g,'deaths',3),avg(group(0,'role',i),'deaths',3),
            rate(g.deathless,g.n),rate(g.withinThree,g.n),fmt(dps(g)),fmt(g.bossDmg/g.arena),fmt(quantile(g,.5))+' / '+fmt(quantile(g,.9))]));
    line('P50 i P90 to mediana i 90. percentyl czasu zabicia bossa w zwycięskich próbach.');
    line();
    line('## Przebieg misji solo');
    line();
    line('Każda mapa ma '+6*samples+' prób głównych. Pokazano zgony na trasie i przy bossie w liczbach bezwzględnych. Próby kontrolne są wyłączone z tej tabeli.');
    line();
    table(['Mapa','Boss','Wygrane','Bez zgonu','≤ 2 zgony','Trasa','Boss – zgony','Czas bossa P50 / P90 [s]','Apteczki / próbę','U bossa / próbę'],
        maps.map(m=>{
            const g=group(1,'map',m.id);
            return [m.id+'. '+m.namePL,m.bossPL,g.won,rate(g.deathless,g.n),rate(g.withinThree,g.n),g.field,g.boss,
                fmt(quantile(g,.5))+' / '+fmt(quantile(g,.9)),avg(g,'kits'),avg(g,'bossKits')];
        }));
    line('## Apteczki');
    line();
    line('Każda próba zaczyna się z dwiema zachowanymi małymi apteczkami oraz łupem z jednej skrzyni wylosowanym przez reguły gry. Szanse wynoszą 80% na 3–5 małych i 40% na 1–2 duże. To założony zapas testowy, niezależny dla każdej mapy. Przy HP ≤ 52% pilot używa apteczki po sprawdzeniu stanu kieszeni. Duża ma pierwszeństwo przy HP ≤ 29% lub braku małej. Symulowany czas ponownej decyzji wynosi 0,55 s. Zapas nie odnawia się po śmierci. Przy pełnym pasku i po śmierci pilot nie leczy się.');
    line();
    line('W '+solo.withKit+' z '+solo.n+' prób użyto co najmniej jednej apteczki. Pozostali piloci nie zeszli poniżej progu z dostępnym zapasem i czasem na reakcję. Użyto '+solo.small+' małych oraz '+solo.large+' dużych, w tym '+solo.bossKits+' podczas walk z bossami. Odzyskano '+fmt(solo.healed,0)+' HP, a '+fmt(solo.overflow,0)+' HP przekroczyło maksimum.');
    line();
    table(['Klasa','Próby z użyciem','Małe','Duże','U bossa','Odzyskane HP / próbę','Nadmiar HP / próbę','Własna moc HP / próbę'],
        rd.map((g,i)=>[classes[i],rate(g.withKit,g.n),g.small,g.large,g.bossKits,avg(g,'healed'),avg(g,'overflow'),avg(g,'self')]));
    line('## Rozwój i metody celowania');
    line();
    line('Poziom 1 to świeży profil z bronią startową, hełmem i napierśnikiem zwykłej jakości. Na poziomie 15 pilot ma broń klasy rzadkiej, sześć elementów pancerza tej samej jakości, moduły Magazine-002 i Grip-009 oraz osiem legalnie przyznanych punktów talentów. Oba profile wyposażono z katalogu gry. Każdy wariant ma '+samples/4+' prób głównych na mapę i klasę oraz tyle samo kontrolnych. To porównanie dwóch stanów kariery. Nie odwzorowuje tempa zdobywania łupów w pojedynczej kampanii.');
    line();
    table(['Klasa i poziom','Broń','HP','Pancerz %','Auto DPS','Pro DPS','Auto zgony / próbę','Pro zgony / próbę','Auto celność','Pro celność'],
        builds.map(k=>{
            const g=group(1,'class',k.tier,1,k.role),p=group(1,'class',k.tier,0,k.role);
            return [classes[k.role]+' '+k.level,k.weapon,fmt(k.hp),fmt(k.armor),fmt(dps(g)),fmt(dps(p)),
                avg(g,'deaths',3),avg(p,'deaths',3),rate(g.hits,g.shots),rate(p.hits,p.shots)];
        }));
    line('Asysta czeka na cel w dozwolonym stożku 12° lub 6° podczas sterowania. Pro strzela w wybranym kierunku. W otwartej linii widzenia korekta w tym modelu niemal gwarantuje trafienie. Nie uwzględnia zasłonięcia lufy, zmiany wysokości ani spóźnienia użytkownika przy rzeczywistym dotyku. Taran podchodzi na ok. 4,5 m, co silnie ogranicza rozrzut i zwiększa skuteczność Pro. Dane o celności nie są pomiarem interfejsu.');
    line();
    table(['Poziom','Celowanie','Próby','≤ 2 zgony','Kontrola ≤ 2 zgony','Zgony / próbę','Zgony kontroli / próbę','Boss P50 [s]','Zużyte apteczki'],
        [0,1].flatMap(tier=>[1,0].map(assist=>{
            const groups=[0,1].map(mode=>{
                const joined=totals();
                classes.forEach((_,role)=>{
                    const r=group(mode,'class',tier,assist,role);
                    for(const k of ['n','withinThree','deaths','kits'])joined[k]+=r[k];
                    joined.ttk.push(...r.ttk);
                });
                return joined;
            });
            const [offRow,g]=groups;
            return [tier?15:1,assist?'Auto':'Pro',g.n,rate(g.withinThree,g.n),rate(offRow.withinThree,offRow.n),avg(g,'deaths',3),
                avg(offRow,'deaths',3),fmt(quantile(g,.5)),g.kits];
        })));
    line('## Wsparcie trójki');
    line();
    line('Każdy skład obejmuje wskazaną klasę, Medyka i Technika. Na każdą mapę i skład przypada '+teams+' par. Oba warianty używają apteczek. W kontroli wyłączono tylko leczenie sojuszników i ochronę innych graczy przez drona. Osobiste moce działają nadal. Zastosowano trzy życia na osobę, powrót po 2 s, trzy grupy etapowe, mnożnik wytrzymałości ×1,70 i dodatkowo ×1,25 dla kapitanów.');
    line();
    const leads=[0,1,4,5];
    table(['Trzecia klasa','Wygrane','Zgony','Zgony kontroli','Apteczki','Apteczki kontroli','Leczenie drużyny HP / misję','Ochrona HP / misję'],
        leads.map(r=>{
            const g=group(3,'party',r),c=group(2,'party',r);
            return [classes[r],g.won/3+' / '+g.n/3,g.deaths,c.deaths,g.kits,c.kits,fmt(g.given*3/g.n),fmt(g.prevented*3/g.n)];
        }));
    line('Sojusznicy odzyskali średnio '+fmt(team.given*3/team.n)+' HP na misję, a dron zapobiegł utracie '+fmt(team.prevented*3/team.n)+' HP. W tych samych składach zużycie apteczek wyniosło '+noTeam.kits+' w kontroli i '+team.kits+' przy włączonym wsparciu.');
    line();
    table(['Klasa','Udziałów','DPS','Obrażenia na bossie / udział','Wykonane cele','Cele / udział','Samoleczenie HP / udział'],
        classes.map((name,r)=>{
            const g=group(3,'role',r);
            return [name,g.n,fmt(dps(g)),avg(g,'bossDmg',0),g.jobs,avg(g,'jobs'),avg(g,'self')];
        }));
    line('Cele przydziela się losowo żyjącym członkom zespołu. Na mapach 2 i 3 wykonawca ostrzeliwuje urządzenie, zużywając amunicję. Pozostałe interakcje uwzględniają czas podtrzymania z kampanii, a rozwiązanie zagadki przyjęto jako skuteczne. Są to założone zachowania drużyny. Nie oceniają zdolności klasy do rozwiązywania zadań.');
    line();
    const ref=!legacy&&!exposed&&process.env.B7_REFERENCE?JSON.parse(fs.readFileSync(process.env.B7_REFERENCE,'utf8')):null;
    if(ref){
        assert.notEqual(seed,ref.seed);assert(!ref.exposed&&!ref.legacy);
        assert.equal(ref.samples,samples);assert.equal(ref.teams,teams);
        assert.deepEqual(ref.builds,builds);assert.deepEqual(ref.campaign,values.campaign);
        line('## Powtórzenie przy innym ziarnie');
        line();
        line('Powtórzono pełny eksperyment dla drugiego ziarna. Wszystkie wcześniejsze tabele dotyczą wyłącznie pierwszej serii. Druga seria pozwala sprawdzić wrażliwość wyników na losowanie przy tych samych założeniach.');
        line();
        table(['Ziarno','Zgony solo','Kontrola','≤ 2 zgony','Apteczki','Przy bossie','Zgony na mapie 15','Zgony trójek','Zgony trójek w kontroli'],
            [values,ref].map(s=>[s.seed,s.solo.deaths,s.solo.controlDeaths,rate(s.solo.withinThree,solo.n),
                s.solo.small+s.solo.large,s.solo.bossKits,s.end,s.crew.deaths,s.crew.controlDeaths]));
        table(['Klasa','DPS 1','DPS 2','Zgony 1','Zgony 2','Boss P50 1 [s]','Boss P50 2 [s]'],
            classes.map((name,i)=>{
                const g=values.roles[i],c=ref.roles[i];
                return [name,fmt(g.dps),fmt(c.dps),g.deaths,c.deaths,fmt(g.arena),fmt(c.arena)];
            }));
        line('W obu seriach różnica w liczbie zgonów między Taranem i Medykiem wyniosła odpowiednio '+Math.abs(rd[5].deaths-rd[2].deaths)+' i '+Math.abs(ref.roles[5].deaths-ref.roles[2].deaths)+' na '+rd[5].n+' prób klasy. Do potwierdzenia w UE pozostają czas dojścia w zasięg strzelby przy przeszkodach, skuteczność Polaris na otwartej przestrzeni i łatwość utrzymania całej drużyny w polach wsparcia. Kontrola drużynowa mierzy korzyść z pomocy sojusznikom w tym samym składzie. Nie dowodzi, że drużyna bez klas wsparcia przegra.');
        line();
    }
    const stress=!legacy&&!exposed&&process.env.B7_EXPOSED?JSON.parse(fs.readFileSync(process.env.B7_EXPOSED,'utf8')):null;
    if(stress){
        assert(stress.exposed&&!stress.legacy);assert.equal(stress.seed,seed);
        assert.equal(stress.samples,samples);assert.equal(stress.teams,teams);
        assert.deepEqual(stress.builds,builds);assert.deepEqual(stress.campaign,values.campaign);
        line('## Wrażliwość na zwiększoną ekspozycję');
        line();
        line('W osobnych próbach w świecie gry UE zaobserwowano większe zużycie apteczek i więcej zgonów niż sugeruje podstawowy model. Z tego powodu wykonano dodatkowy eksperyment z tym samym ziarnem i tymi samymi zapasami. Nie dopasowywano współczynników do pojedynczego wyniku bota. Wariant pokazuje wrażliwość na założenia. Rzeczywiste prawdopodobieństwo ukończenia misji pozostaje do zmierzenia.');
        line();
        line('Wariant zwiększa wskaźnik błędu zejścia z linii ataku o 18 punktów procentowych przed ograniczeniem do 55%, zmniejsza szansę uniku o połowę i zwiększa rozpiętość ruchu w poprzek pola wsparcia do 8 m. Co 6 s pilot na 1,8 s przerywa strzał i podejście do celu. W tym czasie przeciwnicy nadal atakują. W obu wariantach ekspozycji zastosowano te same ustawienia klas i broni.');
        line();
        table(['Klasa','Zgony / próbę bazowo','Zgony / próbę pod presją','Apteczki / próbę pod presją','≤ 2 zgony pod presją','DPS pod presją','Boss P50 [s] pod presją','Mapa 15 zgony / próbę pod presją'],
            classes.map((name,i)=>{
                const g=values.roles[i],c=stress.roles[i];
                return [name,fmt(g.deaths/rd[i].n,3),fmt(c.deaths/rd[i].n,3),fmt(c.kits/rd[i].n,2),
                    rate(c.withinThree,rd[i].n),fmt(c.dps),fmt(c.arena),fmt(c.lastDeaths/samples,3)];
            }));
        table(['Mapa pod presją','Zgony na trasie','Zgony u bossa','≤ 2 zgony','Kontrola ≤ 2 zgony','Boss P50 / P90 [s]','Apteczki / próbę','U bossa / próbę'],
            stress.byMap.map((m,i)=>[maps[i].id+'. '+maps[i].namePL,m.field,m.boss,rate(m.withinThree,6*samples),
                rate(m.controlWithinThree,6*samples),fmt(m.p50)+' / '+fmt(m.p90),fmt(m.kits/(6*samples),2),fmt(m.bossKits/(6*samples),2)]));
        line('Przy większej ekspozycji odnotowano '+stress.solo.deaths+' zgonów w '+solo.n+' próbach solo z apteczkami, a bez ich użycia '+stress.solo.controlDeaths+'. W trzech życiach ukończono '+rate(stress.solo.withinThree,solo.n)+' prób z apteczkami i '+rate(stress.solo.controlWithinThree,solo.n)+' prób kontrolnych. Zużyto '+(stress.solo.small+stress.solo.large)+' apteczek, w tym '+stress.solo.bossKits+' przy bossach. Liczba zgonów w trójkach wyniosła '+stress.crew.deaths+' z aktywnym wsparciem sojuszników i '+stress.crew.controlDeaths+' w kontroli.');
        line();
        if(stress.roles[2].deaths>=stress.roles[4].deaths){
            line('**Przewaga Medyka w przeżywalności nie utrzymała się pod presją.** W tej serii Medyk zginął '+stress.roles[2].deaths+' razy, a Tytan '+stress.roles[4].deaths+'. Zmieniło się kilka warunków naraz, więc nie da się przypisać różnicy jednej przyczynie. W pierwszej kolejności warto zmierzyć w UE czas faktycznie spędzony w polu leczenia oraz liczbę przerw w ostrzale na tej samej trasie dla obu klas. Samo podniesienie obrażeń Medyka byłoby sprzeczne z założoną rolą.');
            line();
        }
    }
    if(!legacy){
        line('## Zasięg leczenia i ochrony');
        line();
        line('Medyk odzyskuje 6% maksymalnego HP na sekundę przez 8 sekund, także po wyjściu z pola. To maksymalnie 48% HP. Pole pozostaje w miejscu aktywacji i leczy sojuszników w promieniu 10 m o 3% ich maksymalnego HP na sekundę. Dron podąża za Technikiem i zmniejsza obrażenia sojuszników w promieniu 10 m o 25%. W grze przeszkody i różnica wysokości powyżej 1,45 m odcinają wsparcie. W modelu uczestnicy są na jednym poziomie bez przeszkód.');
        line();
    }
    const compareOld=!legacy&&!exposed&&process.env.B7_LEGACY_DIR;
    if(compareOld){
        const paired=[values,ref,stress].filter(Boolean).map(s=>{
            const name=s.seed+'-'+samples+'-'+teams+(s.exposed?'-exposed':'');
            const saved=path.join(compareOld,name+'-legacy','metrics.json');
            const old=JSON.parse(fs.readFileSync(fs.existsSync(saved)?saved:path.join(compareOld,name+'.json'),'utf8'));
            assert.equal(old.seed,s.seed);assert.equal(old.exposed,s.exposed);
            assert.equal(old.samples,samples);assert.equal(old.teams,teams);
            assert.deepEqual(old.campaign,s.campaign);assert.deepEqual(old.builds,s.builds);
            for(const role of [0,1,3,4,5])assert.deepEqual(old.roles[role],s.roles[role]);
            return [old,s];
        });
        line('Wcześniej Medyk odzyskiwał 3% HP na sekundę tylko we własnym polu. W próbie z większą ekspozycją tracił przewagę w przeżywalności nad Tytanem. Zestawienie obejmuje po '+rd[2].n+' prób z apteczkami na klasę w każdym wierszu. Sprawdzono zgodność wyników pozostałych pięciu klas solo przed zmianą i po niej.');
        line();
        table(['Ziarno','Ekspozycja','Zgony Medyka przed','Zgony Medyka po','Zgony Tytana','Apteczki przed / po','DPS Medyka przed / po','≤ 2 zgony Medyka przed / po'],
            paired.map(([old,s])=>{
                const b=old.roles[2],g=s.roles[2];
                return [s.seed,s.exposed?'Zwiększona':'Zwykła',b.deaths,g.deaths,s.roles[4].deaths,
                    b.kits+' / '+g.kits,fmt(b.dps)+' / '+fmt(g.dps),rate(b.withinThree,rd[2].n)+' / '+rate(g.withinThree,rd[2].n)];
            }));
        line('Przy dalszych testach w UE warto śledzić częstotliwość uruchamiania umiejętności, rzeczywiste leczenie i zużycie apteczek. Mała liczba zgonów w łatwym wariancie ogranicza możliwość oceny przewagi Medyka na późnym etapie kariery.');
        line();
    }
    line('## Zakres weryfikacji');
    line();
    line('- Test UE Frontier.Data.B7 tworzy 12 karier w pamięci, zakłada sprzęt przez ToggleItem, rozwija talenty przez Train i oblicza zatwierdzone statystyki przez ApplyLoadout. Sprawdza odjęcie apteczki oraz powtórne przesłanie tej samej transakcji dla wszystkich trzech kieszeni w każdej karierze. Eksport nie zawiera danych użytkownika.');
    line('- Model C++17 czyta rozmieszczenie z ColonyRoutes.bin oraz stanowiska na statku. Korzysta z tabel gatunków i poziomów, reguł etapów, limitów jednoczesnych ataków, zużycia amunicji, trafienia w bryłę celu, absorpcji pancerza, faz bossa, obrony, leczenia i losowania apteczek. Dla sześciu dodatkowych wariantów potwierdza zgodność z archetypami.');
    line('- Krok wynosi 50 ms. Na klasę i mapę przypada '+samples/4+' losowań zachowania, każde powtórzone dla dwóch metod celowania i dwóch profili. Model zakłada grupy od jednego do trzech przeciwników widocznych jednocześnie, skupianie ognia i wspólną wysokość. Symuluje reakcję, celowanie, podejście, uniki i przebywanie w zasięgu pól. Wybiera losowo sprawność pilota i zachowuje ją przy zmianie wyłącznie profilu lub metody celowania. Powtarzane warianty są zależne statystycznie.');
    line('- To symulacja starć. Nie testuje pełnego poziomu w UE, nadawania nagród, graczy online, wydajności telefonu, kolizji z otoczeniem, zadań pobocznych ani dynamiki lootu między kolejnymi misjami. Wyniki trójki są szczególnie optymistyczne przy założeniu utrzymania wspólnej linii ostrzału i obecności w polach. Nie zmieniano globalnych obrażeń ani odporności na podstawie tych danych.');
    line();
    line('## Odtworzenie');
    line();
    line('Uruchomić test UE Frontier.Data.B7 i odczytać ścieżkę z wpisu FRONTIER_B7_EXPORT. Zmienna środowiskowa B7_LOADOUTS może wskazać uzyskany Approved.csv. Domyślnie narzędzie korzysta z zapisanego eksportu Tools/B7Loadouts.csv. Po zmianie katalogu lub reguł wyposażenia trzeba ponowić eksport.');
    line();
    line('Uruchomić w katalogu projektu polecenie node Tools/B7.cjs '+seed+' '+samples+' '+teams+(exposed?' --exposed':'')+(legacy?' --legacy-medic':'')+'. Wyniki znajdują się w Saved/B7/'+seed+'-'+samples+'-'+teams+(exposed?'-exposed':'')+(legacy?'-legacy':'')+'/. Plik trials.csv zawiera '+rows.length+' wierszy udziałów graczy. Plik breakdown.csv obejmuje '+(exportRows.length-1)+' przekrojów według mapy, profilu, celowania, składu i wariantu kontrolnego. Pola obrażeń, czasów i zgonów są sumami. Ostatnie dwie kolumny podają percentyle czasu walki z bossem w sekundach.');
    line();
    if(ref){
        line('Aby odtworzyć porównanie, najpierw uruchomić identyczne polecenie z ziarnem '+ref.seed+'. Następnie ustawić B7_REFERENCE na ścieżkę do pliku metrics.json z tej serii i wykonać polecenie dla ziarna '+seed+'.');
        line();
    }
    if(stress){
        line('Dodatkową serię z podwyższoną ekspozycją odtworzy polecenie node Tools/B7.cjs '+seed+' '+samples+' '+teams+' --exposed. Przed generowaniem porównania ustawić B7_EXPOSED na ścieżkę do metrics.json z tej dodatkowej serii.');
        line();
    }
    if(compareOld){
        line('Aby uzyskać zestawienie sprzed zmiany, dla trzech serii wykonać dodatkowe uruchomienia z opcją --legacy-medic. Przy końcowym generowaniu podstawowego raportu B7_LEGACY_DIR powinno wskazywać katalog Saved/B7 z podkatalogami zakończonymi na -legacy.');
        line();
    }
    console.log(summary.slice(0,12).join('\n'));
    if(samples>=1000&&!exposed){
        assert(solo.deaths<off.deaths && team.kits<noTeam.kits);
        assert.equal(solo.won,solo.n,'Solo retry budget exhausted');
        for(const tier of [0,1]) {
            const count=role=>group(1,'class',tier,0,role).deaths+group(1,'class',tier,1,role).deaths;
            assert(count(2)<count(4),'Medic survival inversion at tier '+tier);
        }
        assert(rd[2].deaths<rd[4].deaths);
        for(const tier of [0,1]) for(const assisted of [0,1]){
            const value=role=>dps(group(1,'class',tier,assisted,role));
            for(const damage of [1,4])for(const support of [2,3]){
                assert(value(support)<value(damage),'DPS role inversion: '+[tier,assisted,support,damage]);
            }
        }
        assert(solo.withinThree>off.withinThree);
        assert(solo.large>0 && solo.overflow>0);
        console.log('B7 role, support and kit regression checks passed');
    }
    if(samples>=1000&&exposed){
        assert(solo.deaths<off.deaths && solo.withinThree>off.withinThree);
        assert(solo.large>0 && solo.overflow>0);
        if(legacy && rd[2].deaths>=rd[4].deaths)console.warn('B7 historical exposure: Medic died more often than Titan');
        if(!legacy){
            assert(rd[2].deaths<rd[4].deaths,'Medic survival inversion under pressure');
            for(const tier of [0,1]){
                const count=role=>group(1,'class',tier,0,role).deaths+group(1,'class',tier,1,role).deaths;
                assert(count(2)<count(4),'Medic survival inversion under pressure at tier '+tier);
            }
            assert(dps(rd[2])<dps(rd[4]) && dps(rd[2])<dps(rd[1]));
        }
        console.log('B7 exposure and kit accounting checks passed');
    }
    fs.writeFileSync(path.join(out,'metrics.json'),JSON.stringify(values)+'\n');
    fs.writeFileSync(path.join(out,'B7-Balance.md'),summary.join('\n'));
};
