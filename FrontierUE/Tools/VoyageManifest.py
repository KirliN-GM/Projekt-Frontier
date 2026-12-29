"""Shared survey, encounter and localisation data for the five Signal missions."""
from pathlib import Path
import struct
from io import BytesIO

DATA = Path(__file__).resolve().parents[1] / "Content" / "FrontierData"
MAPS = range(17, 22)
BRIDGES = (1, 4, 7, 10)
HEROES = (0, 3, 6, 9)
NAMES = {
    17: """Pomost dostaw|Receiving dock
Wieża kontroli|Control tower
Sortownia paliwa|Fuel separator
Cysterna Alfa|Alpha tanker
Nastawnia|Switch house
Rurociąg|Transfer line
Zbiorniki rezerwowe|Reserve tanks
Przekaźnik K-8|Relay K-8
Myjnia filtrów|Filter wash
Przepompownia|Pump station
Estakada Kobaltu|Cobalt overpass
Płyta załadunkowa|Freight apron""",
    18: """Świetlica|Common room
Most łączności|Comms bridge
Kuchnia|Galley
Sypialnie załogi|Crew cabins
Galeria ambulatorium|Clinic gallery
Magazyn leków|Pharmacy
Mesy ratunkowe|Relief mess
Obserwatorium|Observatory
Zaplecze medyków|Medics’ stores
Kwatery oficerów|Officers’ cabins
Górny azyl|Upper refuge
Hala ewakuacji|Evacuation hall""",
    19: """Rdzeń odbiorczy|Intake core
Most synchronizacji|Sync bridge
Cewki wejściowe|Input coils
Rezonator|Resonator
Styk pierwotny|Primary contact
Uziemienie|Grounding chamber
Pętla fazowa|Phase loop
Most indukcyjny|Induction bridge
Serwis izolatorów|Insulator service
Komora szczytowa|Peak chamber
Rozdzielnia|Switchyard
Studnia energii|Energy well""",
    20: """Śluza kwarantanny|Quarantine lock
Posterunek straży|Watch station
Poddział chirurgii|Surgical unit
Izolatka północna|North isolation
Sterownia sanitarna|Sanitation control
Archiwum pacjentów|Patient archive
Blok operacyjny|Operating theatre
Galeria filtrów|Filter gallery
Sterylizatornia|Sterilisation
Sektor nosicieli|Carrier sector
Most dekontaminacji|Decontamination bridge
Oddział zamknięty|Sealed ward""",
    21: """Próbki kolonii|Colony specimens
Galeria lęgowa|Brood gallery
Hodowla tkanek|Tissue culture
Węzeł wzrostu|Growth node
Ruszt receptorów|Receptor gantry
Przekaźniki roju|Hive relays
Komory nerwowe|Neural wells
Galeria impulsów|Pulse gallery
Włókna przewodzące|Conductive fibres
Kolebka jąder|Core nursery
Most separacji|Separation bridge
Wnętrze roju|Inner hive""",
}
TASKS = {
    17: """Scanner|Zbadaj osad z filtra|Scan the filter residue
Archive|Sprawdź numer dostawy|Check the shipment ID
Console|Otwórz zawór na pomoście|Release the bridge valve
Valve|Odłącz przewód do kwater|Isolate the quarters line
Case|Zabezpiecz próbkę paliwa|Secure a fuel sample
Console|Sprawdź ciśnienie cysterny|Read the tanker pressure
Generator|Włącz pompy z galerii|Start the pumps upstairs
Drone|Wyślij próbkę do Miry|Send the sample to Mira
Cell|Wyjmij ogniwo zapłonowe|Remove the ignition cell
Generator|Osłoń rozruch awaryjny|Protect backup startup
Archive|Odczytaj zapis skażenia|Read the contamination log
Valve|Zamknij ostatnią pompę|Shut down the last pump
CommandKey|Zabierz klucz z estakady|Take the overpass key
Beacon|Broń łącza z kwaterami|Defend the quarters link""",
    18: """Scanner|Wykryj oznaki życia|Scan for vital signs
Archive|Odczytaj listę załogi|Read the crew manifest
Console|Wezwij Mirę z mostu|Call Mira from the bridge
Valve|Odblokuj dopływ tlenu|Restore the oxygen flow
Case|Zabierz maski dla rannych|Collect masks for the injured
Console|Namierz ocalałych|Locate the survivors
Generator|Uruchom klinikę z góry|Power the clinic upstairs
Drone|Wyślij leki rannym|Send medicine to the injured
Cell|Zasil nosze ratunkowe|Power the rescue stretchers
Generator|Chroń respirator|Guard the ventilator
Archive|Sprawdź odczyty cewki|Read the coil measurements
Console|Przekaż trasę ewakuacji|Broadcast the escape route
CommandKey|Weź przepustkę z galerii|Take the gallery pass
Beacon|Osłoń ewakuację załogi|Cover the evacuation""",
    19: """Scanner|Zbadaj nietypowy impuls|Scan the anomalous pulse
Archive|Odczytaj dziennik Rhei|Read Rhea’s log
Console|Zsynchronizuj most|Synchronise the bridge
Valve|Schłodź cewki|Cool the coils
Case|Pobierz izolator|Collect the insulator
Console|Dostrój rezonator|Tune the resonator
Generator|Rozewrzyj górny styk|Open the upper contact
Drone|Sprawdź uziemienie dronem|Survey the ground circuit
Cell|Wyjmij wadliwe ogniwo|Remove the faulty cell
Generator|Osłoń wygaszanie pola|Cover field shutdown
Archive|Odczytaj widmo sygnału|Read the signal spectrum
Console|Odłącz nadajnik|Disconnect the transmitter
CommandKey|Zabierz klucz z rozdzielni|Take the switchyard key
Beacon|Utrzymaj namiar na oddział|Hold the signal lock""",
    20: """Scanner|Zbadaj powietrze w śluzie|Sample the airlock
Archive|Znajdź raport Orina|Find Orin’s report
Console|Otwórz blok z posterunku|Open the ward upstairs
Valve|Wpuść czysty tlen|Admit clean oxygen
Case|Zabierz zestaw operacyjny|Collect a surgical kit
Console|Sprawdź stan nosicieli|Check the carriers
Generator|Odizoluj obwód na górze|Isolate the upper circuit
Drone|Wyślij kartoteki Orinowi|Send records to Orin
Cell|Aktywuj lampę UV|Power the UV lamp
Generator|Osłoń wymianę filtrów|Cover filter replacement
Archive|Sprawdź skład zarodników|Read the spore analysis
Console|Zlokalizuj jądra roju|Locate the hive nuclei
CommandKey|Zabierz kod ze sterowni|Take the control room code
Beacon|Broń śluzy odkażania|Guard the sanitation lock""",
    21: """Scanner|Przeskanuj tkankę roju|Scan the hive tissue
Archive|Odszukaj rytm jąder|Identify the core rhythm
Console|Odłącz galerię lęgową|Isolate the brood gallery
Valve|Odetnij płyn odżywczy|Cut the nutrient flow
Case|Zabierz inhibitor|Collect the inhibitor
Console|Wyłącz pierwszy węzeł|Disable the first node
Generator|Odwróć pole receptorów|Reverse the receptor field
Drone|Rozpyl inhibitor|Disperse the inhibitor
Cell|Wyjmij ogniwo impulsowe|Remove the pulse cell
Generator|Broń tłumika impulsów|Defend the pulse dampener
Archive|Odczytaj drogę do jąder|Trace the path to the nuclei
Console|Rozłącz kolebkę|Disconnect the nursery
CommandKey|Przejmij klucz separacji|Take the separation key
Beacon|Osłoń rozpad jąder roju|Cover the nuclei breakdown""",
}

# Depth, lateral offset, upper deck, power circuit, defence time.
OBJECTIVES = (
    (14, 5.9, False, -2, 0), (44, -6.8, False, 0, 0), (74, 1.3, True, 2, 0),
    (93, 7.45, False, 0, 0), (141, 6.7, False, 0, 0), (193, -6.8, False, -3, 0),
    (225, -1.3, True, 0, 0), (292, 6.7, False, 2, 0), (343, -6.8, False, 0, 0),
    (376, 1.3, True, 0, 10), (442, 6.7, False, 0, 0), (493, -6.8, False, 3, 0),
    (525, -1.3, True, 0, 0), (543, -7.45, False, 0, 13),
)


def metadata(mid):
    sectors = []
    for i, line in enumerate(NAMES[mid].splitlines(), 1):
        pl, en = line.split('|')
        sectors.append(dict(id=i, namePL=pl, nameEN=en))
    jobs = []
    for i, (line, point) in enumerate(zip(TASKS[mid].splitlines(), OBJECTIVES, strict=True)):
        kind, pl, en = line.split('|')
        x, y, deck, circuit, seconds = point
        jobs.append(dict(id=i, kind=kind, namePL=pl, nameEN=en, depth=x, lateral=y,
                         onDeck=deck, circuit=circuit, seconds=seconds))
    return dict(sectorNames=sectors, bridgeSectors=[n + 1 for n in BRIDGES], objectives=jobs)


def side(mid):
    return [(66, -7.55, 0), (161, 7, 0), (106, -7.8, 0), (66, -7.55, 0)]


def posts(mid):
    out = []
    for i in range(11):
        flip = 1 if (mid + i) % 2 else -1
        if i in BRIDGES:
            bank = ((11, 4.7, 0), (20.5, 1.42, 4.5), (29.5, -1.42, 4.5),
                    (33 if flip<0 else 31, 5, 0), (38, -4.7, 0), (46, 1.7, 0))
        elif i in HEROES:
            bank = ((12, -4, 0), (18, 3.8, 0), (27, -4, 0),
                    (34, 3.9, 0), (40, -3.4, 0), (46, 2.4, 0))
        else:
            bank = ((8, 4, 0), (17, -4.2, 0), (29, 3.3, 0),
                    (37, -4.5, 0), (45, 2.6, 0))
        out.extend((50 * i + x, y * flip, z) for x, y, z in bank)
    return out


def route_bytes():
    buf = BytesIO()
    buf.write(b'FCR5')

    def emit(fmt, *data):
        buf.write(struct.pack('<' + fmt, *data))

    def put_points(points):
        emit('i', len(points))
        for x, y, z in points:
            emit('fff', x * 100, y * 100, z * 100)

    for mid in MAPS:
        md = metadata(mid)
        emit('iii', mid, len(md['sectorNames']), 1241)
        buf.write(bytes(1241 * 4))  # Central datum. Catwalks use independent collision.
        emit('i', len(md['objectives']))
        for job in md['objectives']:
            emit('fff', job['depth'] * 100, job['lateral'] * 100, 450 if job['onDeck'] else 0)
            for key in ('namePL', 'nameEN'):
                label = job[key].encode('utf-8')
                emit('i', len(label))
                buf.write(label)
            emit('f', job['seconds'] or (1.5 if job['circuit'] else .8))
        put_points(side(mid))
        put_points(posts(mid))
    return buf.getvalue()


if __name__ == '__main__':
    (DATA / 'VoyageRoutes.bin').write_bytes(route_bytes())
