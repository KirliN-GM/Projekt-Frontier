"""Rebuild Signal contracts without changing Unity rows or retired IDs."""
import json, sys
from copy import deepcopy
from VoyageManifest import metadata, DATA, MAPS

# Boss phenotype, attack vocabulary, accent, sector, objective and contact.
series = [
(8,12,'FF8846','Przystań Kobalt|Cobalt Dock','Terminal paliwowy przy nadbrzeżu|Waterfront fuel terminal',
 'Odłącz skażoną magistralę|Disconnect the tainted fuel line','Nadzorca Nabrzeża|Harbourmaster','Ivo|Główny mechanik|Chief engineer',
 'Odłamki wtrysku|Injector shards;Zapłon oparów|Vapour ignition;Zrzut ciśnienia|Pressure dump;Hak dźwigu|Crane hook;Rozlewisko|Fuel spill;Drugi zapłon|Reflash',
 'Odblokuj śluzę ratunkową|Free the rescue hatch;Zwolnij rygiel|Release the latch;Oczyść filtr|Purge the filter;Pod śluzą są ludzie. Zwalniam ci blokadę zaworu.|People are trapped below the hatch. I am unlocking the valve.;Śluza otwarta. Widzę ich światła.|The hatch is open. I see their lights.',
 'Sprawdź odpływ|Test the drain;Otwórz syfon|Open the trap;Odczytaj filtr|Read the filter;Paliwo wraca do pomp. Otwórz syfon i sprawdź, co zatrzymał filtr.|Fuel is backing up into the pumps. Open the trap and check the filter.;To osad z cysterny. Odcinam ten przewód.|Tanker residue. I’m isolating that line.',
 'Uratuj rezerwę|Save the reserves;Przekieruj dopływ|Divert the flow;Wymień wkład|Swap the cartridge;Maszyny ratunkowe jadą na rezerwie. Zmień dopływ, zanim wymienisz wkład.|The rescue vehicles are running on reserves. Divert the flow before you swap the cartridge.;Ciśnienie rośnie. Starczy na drogę do kwater.|Pressure is rising. We have enough fuel to reach the quarters.'),
(11,11,'60EED6','Kwatery Miry|Mira’s Quarters','Zalany pokład mieszkalny|Flooded crew quarters',
 'Wyprowadź rannych z kwater|Evacuate the wounded','Dozorca Sekcji B|Ward B Custodian','Mira|Ratowniczka|Rescue medic',
 'Taran noszy|Stretcher rush;Wyrzut tlenu|Oxygen vent;Drzazgi szkła|Glass splinters;Wstrząs grodzi|Bulkhead shock;Obława w kwaterach|Quarters sweep;Ślepa klatka|Blind stairwell',
 'Odszukaj załogę nocną|Find the night shift;Pobierz listę dyżurów|Retrieve the shift log;Przynieś insulinę|Bring insulin;Ktoś otworzył apteczkę po ewakuacji. Sprawdź nazwiska z nocnego dyżuru.|Someone opened the medkit after evacuation. Check the night shift names.;Cała trójka już w kapsule.|All three are in the pod.',
 'Przywróć dyżur|Restore the night watch;Odczytaj grafik|Read the roster;Uzupełnij leki|Refill the kit;Od trzech godzin nikt nie zmienił warty. Znajdź grafik i uzupełnij leki na posterunku.|The watch is three hours overdue for relief. Find the roster and restock the guard post.;Mam nazwiska. Wyślę po nich ludzi.|I have their names. I’ll send a team.',
 'Odzyskaj dokumentację|Recover the records;Zgraj historię leczenia|Copy patient notes;Przejmij szczepionki|Collect vaccines;Odczytaj karty pacjentów. Muszę wiedzieć, komu podać ostatnie dawki szczepionki.|Recover the patient notes. I need to know who gets the last vaccine doses.;Dwie dawki dla dyżurnych, jedna dla pilota. Dziękuję.|Two for the watch, one for the pilot. Thank you.'),
(13,13,'71DDFE','Kondensator|Capacitor','Pierścień indukcyjny|Induction ring',
 'Przerwij rezonans cewek|Break the coil resonance','Zwornik Faz|Phase Keeper','Rhea|Energetyczka|Power specialist',
 'Przebicie|Flashover;Iskrownik|Spark gap;Pierścień indukcji|Induction ring;Cięcie łukiem|Arc cut;Węzły pola|Field nodes;Odwrócenie faz|Phase inversion',
 'Ocal zasilanie kliniki|Save the clinic grid;Włóż ogniwo rezerwowe|Fit a spare cell;Zmierz obciążenie|Read grid load;Odcięcie cewki zatrzyma respiratory. Podepnij rezerwę.|The ventilators will stop when we cut the coil. Switch to backup power.;Napięcie stabilne. Klinika jest bezpieczna.|Voltage stable. The clinic is safe.',
 'Zasil śluzę|Power the airlock;Podepnij akumulator|Fit the battery;Zbadaj obwód|Test the circuit;Śluza nie puści bez podtrzymania. Podłącz akumulator i sprawdź obwód.|The airlock needs backup power. Fit the battery and test the circuit.;Rygiel cofnięty. Drzwi już działają.|Bolt retracted. The doors are back online.',
 'Uruchom chłodzenie|Power the cooler;Zainstaluj ogniwo|Install the cell;Skontroluj temperaturę|Check temperature;Temperatura cewek rośnie. Zasil chłodnicę i sprawdź odczyt przed wyjściem.|Coil temperature is rising. Power the cooler and check the reading before you leave.;Temperatura spada. Możemy odłączyć reaktor.|Temperature is dropping. We can disconnect the reactor.'),
(10,14,'88FC95','Strefa Ciszy|Silent Ward','Odcięty oddział zakaźny|Sealed isolation ward',
 'Odizoluj nosicieli sygnału|Isolate signal carriers','Pacjent Zero|Patient Zero','Orin|Lekarz zakaźnik|Infectious disease specialist',
 'Chmura zarodników|Spore cloud;Strefa kaszlu|Cough cloud;Konwulsja|Convulsion;Pęknięcie cysty|Cyst rupture;Izolatka|Isolation;Nawrót|Relapse',
 'Zachowaj czystą próbkę|Keep a clean sample;Pobierz osocze|Collect plasma;Zamknij filtr|Seal the filter;W chłodni jest krew sprzed awarii. To nasza jedyna próbka porównawcza.|The cold store has blood from before the breach. It is our only control.;Próbka czysta. Zaczynam analizę.|Sample clear. Starting analysis.',
 'Zbadaj osad|Inspect residue;Pobierz wymaz|Take a swab;Zamknij komorę|Seal the chamber;Na ścianie komory pojawił się nalot. Pobierz wymaz i uszczelnij drzwi.|There’s a film on the chamber wall. Take a swab and seal the door.;Widzę włókna pod mikroskopem. Komora zostaje zamknięta.|I can see fibres under the microscope. The chamber stays sealed.',
 'Oczyść zaplecze|Purge the annex;Zabezpiecz odpady|Contain waste;Wymień filtr|Swap filter;Worek z odpadami pękł przy wyciągu. Zabezpiecz odpady i zmień filtr.|A waste bag split by the vent. Secure the waste and replace the filter.;Powietrze w śluzie jest czyste. Można wejść.|The airlock is clear. You can enter.'),
(14,11,'50E9F9','Serce Roju|Hive Heart','Inkubatory organizmu nadrzędnego|Brood incubators',
 'Zniszcz jądra sterujące roju|Destroy the hive control nuclei','Matka Echa|Echo Mother','Jan|Dowódca kolonii|Colony commander',
 'Skok larwy|Larval leap;Fala lęgu|Brood wave;Żądła|Stingers;Kokon|Cocoon;Synapsa|Synapse;Ostatnie echo|Last echo',
 'Przerwij sygnał zwrotny|Sever the feedback;Zabezpiecz hodowlę|Secure the culture;Wygaszaj rdzeń|Quench the core;Nawet martwe komórki nadają. Zamknij hodowlę i wyłącz jej rdzeń.|Even dead cells are transmitting. Seal the culture and power down its core.;Odbiorniki w Ares wreszcie milczą.|At last the Ares receivers are silent.',
 'Odetnij kolonię|Isolate the colony;Odłącz inkubator|Detach incubator;Zgaś rdzeń|Damp the core;Ten inkubator nadaje do kolonii. Odłącz go od gniazda i wygaś rdzeń.|That incubator is transmitting to the colony. Disconnect it from the nest and shut down the core.;Ostatni sygnał urwał się przy śluzie. Mamy drogę odwrotu.|The last signal died at the airlock. We have a way out.',
 'Zbadaj lęg|Inspect the brood;Odseparuj tkankę|Isolate tissue;Odłącz zasilanie|Cut the power;Potrzebujemy próbki z żywego lęgu. Odizoluj tkankę przed odcięciem zasilania.|We need a sample from the live brood. Isolate the tissue before you cut the power.;Próbka jest w kapsule. Zabieramy ją do laboratorium.|The sample is in the pod. We’re taking it to the lab.')]
patterns=[('134578','135679'),('234567','125689'),('13579','134569'),('134568','235678'),('1235678','145679')]
def pair(txt):
    pl,en=txt.split('|')
    return dict(namePL=pl,nameEN=en)
def expand(j):
    del j['maps'][16:]
    for e in j['enemies']:
        stats=e['stats']
        del stats[16:]
        for mid in MAPS:
            row=dict(stats[15], map=mid)
            for k in ('hp','armor','speed'):
                row[k]=round(stats[15][k]+(mid-16)*(stats[15][k]-stats[12][k])/3,5)
            if e['rank']==3:
                row.update(hp=65800+3360*(mid-16),armor=46060+3960*(mid-16)+86*(mid-16)*(mid-15))
            stats.append(row)
    for mid,entry in zip(MAPS,series):
        model,pattern,tint,label,desc,job,boss,radio,moves,*offers=entry
        i=mid-1
        e=mid-17
        species=j['maps'][model-1]['bossId']
        stat=j['enemies'][species]['stats'][i]
        m=deepcopy(j['maps'][pattern-1])
        xp=300+100*i+10*i*i
        accent=list(bytes.fromhex(tint))+[255]
        m.update(id=mid,**pair(label),descriptionPL=desc.split('|')[0],descriptionEN=desc.split('|')[1],
                 missionPL=job.split('|')[0],missionEN=job.split('|')[1],bossId=species,
                 bossPL=boss.split('|')[0],bossEN=boss.split('|')[1],accentRGBA=accent,
                 hp=stat['hp'],armor=stat['armor'],indoor=mid!=17,sectors=12,**metadata(mid),
                 killXP=xp,bossXP=xp*15//100,mainXP=50+10*i,mainCredits=100+25*i,
                 sideXP=30+5*i,sideCredits=60+15*i,initialSideMission=0,sideMissions=[],
                 contact=dict(name=radio.split('|')[0],**pair(radio.split('|',1)[1])))
        assert len(m['objectives'])==14
        for n,offer in enumerate(offers):
            title,a,b,request,reply=offer.split(';')
            act=[dict(kind=k,circuit=c,seconds=0,**pair(x)) for x,k,c in [(a,'Archive',0),(b,'Scanner',-2)]]
            info=dict(id=n,actions=act,**pair(title))
            info.update(requestPL=request.split('|')[0],requestEN=request.split('|')[1],reply=pair(reply))
            m['sideMissions'].append(info)
        for k,(action,txt) in enumerate(zip(m['attacks']+m['specials'],moves.split(';'))):
            action.update(**pair(txt))
            if k<4:
                action['delay']=round(action['delay']+.025*((k+e)%3),3)
        primary,second=patterns[e]
        m['specials'][0].update(cells=primary,count=1)
        m['specials'][0].pop('echoCells',None)
        m['specials'][1].update(cells=second,echoCells=primary,count=2)
        j['maps'].append(m)
    return j
if __name__=='__main__':
    if sys.argv[1:]==['--stdin']:
        # Let the Unity migration command validate the combined data before writing anything.
        data=expand(json.loads(sys.stdin.buffer.read()))
        sys.stdout.buffer.write((json.dumps(data,ensure_ascii=False,indent=2)+'\n').encode('utf-8'))
        sys.exit(0)
    if sys.argv[1:] not in ([],['--check']):
        raise SystemExit('Usage: ExpeditionData.py [--check | --stdin]')
    p=DATA/'Campaign.json'
    src=p.read_text('utf-8')
    payload=json.dumps(expand(json.loads(src)),ensure_ascii=False,indent=2)+'\n'
    if '--check' in sys.argv:
        assert payload==src
    else:
        p.write_text(payload,encoding='utf-8',newline='\n')
    print('Signal campaign: 5 routes, 70 objectives, 15 contracts, 30 moves')
