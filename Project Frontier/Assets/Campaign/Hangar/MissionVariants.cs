namespace Frontier.Campaign
{
using UnityEngine;
using K=FieldProp.Kind;

// One offer per map. Opening the chart or loading the launch deck never consumes
// a slot. Every three deployments visit all three stories in a shuffled order.
internal static class MissionVariants
{
    internal readonly struct Action
    {
        internal readonly K kind;
        internal readonly string pl,en;
        internal readonly int circuit,seconds;
        internal Action(K kind,string pl,string en,int circuit=0,int seconds=0)
        {
            this.kind=kind;this.pl=pl;this.en=en;this.circuit=circuit;this.seconds=seconds;
        }
    }

    internal readonly struct Story
    {
        internal readonly string pl,en,request,requestEN;
        internal readonly Action first,second;
        internal Story(string pl,string en,Action first=default,Action second=default,string request=null,string requestEN=null)
        {
            this.pl=pl;this.en=en;this.first=first;this.second=second;this.request=request;this.requestEN=requestEN;
        }
        internal string Title=>LocalGameSettings.Text(pl,en);
    }

    // Only the active story spawns colliders, markers and mission logic. Positive
    // panel numbers are wiring puzzles, negative values select receiver tuning.
    static readonly Story[,] catalogue={
        {
            new("Zbierz dokumenty ochrony","Collect security files",
                new(K.Archive,"Zbierz dokumenty","Recover the files")),
            new("Odbierz meldunek z mostka","Receive the bridge report",
                new(K.Scanner,"Dostrój odbiornik","Tune the receiver",-1)),
            new("Napraw śluzę ratunkową","Repair the escape airlock",
                new(K.Console,"Połącz obwód śluzy","Rewire the airlock",1))
        },
        {
            new("Odzyskaj paliwo","Recover the fuel",
                new(K.FuelPack,"Zbierz paliwo","Collect fuel"),new(K.FuelPack,"Zbierz paliwo","Collect fuel")),
            new("Eskortuj konwój przez kanion","Escort the canyon convoy"),
            new("Uruchom stację pogodową","Restart the weather station",
                new(K.Cell,"Zabierz akumulator","Take the battery"),new(K.Scanner,"Napraw stację","Repair the station",1))
        },
        {
            new("Pobierz próbki minerałów","Collect mineral samples",
                new(K.Mineral,"Pobierz minerał","Sample the mineral"),new(K.Mineral,"Pobierz minerał","Sample the mineral")),
            new("Uruchom pompy awaryjne","Start the emergency pumps",
                new(K.Valve,"Otwórz dopływ","Open the intake"),new(K.Generator,"Podłącz pompy","Wire the pumps",1)),
            new("Przywróć sonar zapory","Restore the dam sonar",
                new(K.Scanner,"Dostrój sonar","Tune the sonar",-1),new(K.Beacon,"Osłoń kalibrację","Guard calibration",seconds:5))
        },
        {
            new("Odzyskaj nadajnik Iry","Find Ira’s transmitter",
                new(K.Case,"Odszukaj nadajnik","Find the transmitter"),default,
                "W ogrodach straciłam nadajnik. Odzyskaj go, a ostrzegę cię, gdy coś zajdzie cię od tyłu.",
                "I lost my transmitter in the gardens. Bring it back and I'll warn you when something is behind you."),
            new("Przywróć nasłuch Iry","Restore Ira’s radio link",
                new(K.Scanner,"Dostrój antenę","Tune the aerial",-1),default,
                "Słyszę tylko szum. Dostrój antenę w ogrodach i wróć po potwierdzenie odbioru.",
                "All I hear is static. Tune the garden aerial and report back for a radio check."),
            new("Obroń radar podejścia","Guard the approach radar",
                new(K.Beacon,"Chroń radar","Defend the radar",seconds:6),default,
                "Drony namierzyły radar. Utrzymaj pozycję do końca skanowania i wróć do mnie.",
                "Drones have found the radar. Hold until the scan finishes and come back.")
        },
        {
            new("Dostarcz apteczkę Milo","Bring Milo a medkit",
                new(K.Medkit,"Znajdź apteczkę","Find the medkit"),default,
                "W schronie mam pięcioro rannych i ostatni opatrunek. Przynieś apteczkę z hydroponiki.",
                "Five wounded in the shelter and one dressing left. Bring the medkit from hydroponics."),
            new("Włącz chłodziarkę szczepionek","Power the vaccine cooler",
                new(K.Generator,"Podłącz chłodziarkę","Wire the cooler",1),default,
                "Szczepionki się nagrzewają. Podłącz chłodziarkę do zapasowego zasilania i daj mi znać.",
                "The vaccines are getting warm. Connect the cooler to backup power and report back."),
            new("Osłoń punkt medyczny","Defend the aid station",
                new(K.Beacon,"Chroń punkt medyczny","Guard the aid station",seconds:7),default,
                "Muszę przenieść pacjentów do schronu. Osłoń punkt medyczny, a potem spotkajmy się tutaj.",
                "I need to move the patients into shelter. Cover the aid station, then meet me here.")
        },
        {
            new("Odzyskaj dziennik załogi","Retrieve the crew log",
                new(K.Archive,"Odzyskaj dziennik","Find the log"),default,
                "W hangarze został dziennik załogi. Sprawdzę w nim, które kapsuły przetrwały pęknięcie lodu.",
                "Our crew log is in the hangar. It will tell us which pods survived the ice fracture."),
            new("Namierz kapsuły pod lodem","Locate pods under the ice",
                new(K.Scanner,"Dostrój geofon","Tune the geophone",-2),default,
                "Spod lodu dochodzą słabe impulsy. Dostrój geofon i przekaż mi pozycję kapsuł.",
                "Faint pulses are coming through the ice. Tune the geophone and bring me the pod coordinates."),
            new("Ogrzej kapsuły ratunkowe","Heat the escape pods",
                new(K.Generator,"Podłącz grzejniki","Wire the heaters",2),default,
                "Kapsuły stygną. Napraw obwód grzewczy i wróć sprawdzić, ile z nich wciąż nadaje.",
                "The pods are freezing. Repair the heating circuit and come back to check their signals.")
        },
        {
            new("Przynieś maskę dla Nii","Recover Nia’s mask",
                new(K.Case,"Znajdź maskę","Recover the mask"),default,
                "Opary odcięły sterownię. Przynieś ze stalowni moją maskę oddechową. Pomogę ci schłodzić instalację.",
                "Fumes cut off the control room. Bring my respirator from the steelworks and I'll help cool the plant."),
            new("Broń wentylatora kopalni","Guard the mine fan",
                new(K.Console,"Chroń wentylator","Defend the fan",seconds:7),default,
                "Zanim odzyskam dostęp do sterowni, trzeba wypompować dym. Broń wentylatora i wróć tutaj.",
                "We must clear the smoke before I can reach the controls. Defend the fan, then come back."),
            new("Napraw odciąg oparów","Repair fume extraction",
                new(K.Generator,"Zasil wyciąg","Power the extractor",2),default,
                "Iskry przepaliły obwód wyciągu. Podłącz zapasową linię i zgłoś mi, kiedy ruszy.",
                "Sparks burned out the extractor. Connect the spare line and tell me when it's running.")
        },
        {
            new("Odczytaj czarną skrzynkę","Decode the black box",
                new(K.Archive,"Znajdź czarną skrzynkę","Find the black box"),new(K.Scanner,"Odczytaj dane","Read the data",1),
                "Holownik dryfuje bez zasilania. Odszukaj czarną skrzynkę i odczytaj listę pasażerów.",
                "The tug is adrift without power. Recover the black box and decode the passenger list."),
            new("Włącz światła dokowania","Light up the docking lane",
                new(K.Cell,"Zabierz ogniwo lamp","Take the lamp cell"),new(K.Console,"Uruchom oświetlenie","Wire the lights",2),
                "Nie widzimy podejścia. Znajdź ogniwo i podłącz światła, żeby kapsuły dotarły do doku.",
                "We can't see the approach. Find a cell and wire the lights to guide the pods in."),
            new("Osłoń holownik ratunkowy","Protect the rescue tug",
                new(K.Scanner,"Namierz holownik","Locate the tug",-2),new(K.Beacon,"Broń cumowiska","Guard the mooring",seconds:8),
                "Holownik zabierze rozbitków. Namierz go, osłoń cumowisko i zgłoś zakończenie akcji.",
                "The tug will pick up the survivors. Find its signal, cover the mooring and report back.")
        },
        {
            new("Zbadaj próbkę grzyba","Analyze the fungus",
                new(K.Sample,"Odszukaj grzyb","Find a mushroom"),new(K.Scanner,"Zbadaj grzyb","Test the sample",1),
                "Zarodniki dotarły do obozu. Pobierz próbkę grzyba i zbadaj jej skład. Spróbuję opracować surowicę.",
                "Spores reached the camp. Collect a mushroom and analyse it. I'll try to make a serum."),
            new("Wykryj skażenie w skale","Trace spores in the rock",
                new(K.Mineral,"Pobierz rdzeń skalny","Collect a rock core"),new(K.Scanner,"Zbadaj widmo","Analyse the spectrum",-2),
                "Zarodniki świecą w szczelinach. Pobierz rdzeń skalny i sprawdź widmo pod skanerem.",
                "Glowing spores fill the cracks. Take a rock core and scan its spectrum."),
            new("Zabezpiecz hodowlę zarodników","Secure the spore culture",
                new(K.Sample,"Zbierz kolonię grzyba","Collect the colony"),new(K.Reactor,"Obroń inkubator","Guard the incubator",seconds:9),
                "Potrzebuję żywej kultury. Przenieś grzyb do inkubatora i osłaniaj go do końca namnażania.",
                "I need a live culture. Take a fungus to the incubator and defend it while it grows.")
        },
        {
            new("Odzyskaj pamięć drona","Recover drone memory",
                new(K.Archive,"Odszukaj pamięć","Recover the memory"),new(K.Scanner,"Odczytaj dane","Read the data",2),
                "Nexus wymazał współrzędne kolonii. Odzyskaj pamięć drona i odczytaj kopię trasy powrotnej.",
                "Nexus erased the colony's coordinates. Recover the drone's memory and decode the return route."),
            new("Przechwyć rozkazy roju","Intercept swarm orders",
                new(K.Scanner,"Dostrój podsłuch","Tune the receiver",-3),new(K.Drone,"Wyślij drona zwiadu","Launch the scout",3),
                "W sygnale roju ukryto dane lotu. Przechwyć rozkazy i wyślij drona po współrzędne kolonii.",
                "The swarm is transmitting flight data. Intercept it and send a scout for the colony coordinates."),
            new("Ukryj pozycję kolonii","Conceal the colony",
                new(K.Archive,"Zabierz mapę skoków","Take the jump chart"),new(K.Console,"Chroń szyfrowanie","Guard encryption",seconds:10),
                "Nexus odtwarza ślad statku. Zabierz mapę skoków i osłoń terminal podczas szyfrowania trasy.",
                "Nexus is tracking us. Get the jump chart and cover the terminal while it encrypts our route.")
        },
        {
            new("Odzyskaj klucze do garaży","Recover the garage keys",
                new(K.Case,"Zabierz skrzynkę z kluczami","Take the key box"),new(K.Console,"Zakoduj klucze","Encode the keys",3),
                "Złomiarze zostawili klucze w skrzynce przy wrakach. Zakoduj je w terminalu i przynieś mi. Musimy wyprowadzić wozy z garaży.",
                "The salvagers left the keys in a box by the wrecks. Encode them at the terminal and bring them back. We need to get the trucks out of the garages."),
            new("Znajdź zaginioną zmianę","Find the missing crew",
                new(K.Scanner,"Namierz sygnał załogi","Trace the crew signal",-3),new(K.Drone,"Wyślij drona ratunkowego","Dispatch the rescue drone",2),
                "Nocna zmiana nie wróciła ze złomowiska. Namierz ich nadajnik i wyślij drona, żeby wskazał im drogę do osady.",
                "The night shift is still missing at the scrapyard. Trace their transmitter and send a drone to guide them home."),
            new("Zabezpiecz punkt medyczny","Secure the aid station",
                new(K.Medkit,"Zabierz leki","Collect the medicine"),new(K.Beacon,"Obroń punkt medyczny","Guard the aid station",seconds:10),
                "W mieszkaniach są ranni. Zabierz leki ze składu i osłaniaj punkt medyczny do przybycia transportu.",
                "We have wounded people in the flats. Pick up medicine from the depot and defend the aid station until the transport arrives.")
        },
        {
            new("Ocal archiwum pacjentów","Save the patient archive",
                new(K.Archive,"Odzyskaj kartoteki","Recover the charts"),new(K.Console,"Skopiuj kartoteki","Copy the charts",3),
                "Kustosz usuwa dane pacjentów. Zabierz kartoteki, zrób kopię w terminalu i wróć z oryginałami. Bez nich pomylimy dawki.",
                "The Curator is erasing our records. Find the charts, copy them at the terminal and bring back the originals so we can dose each patient safely."),
            new("Znajdź ekipę ratowników","Find the rescue team",
                new(K.Scanner,"Namierz ratowników","Trace the rescuers",-3),new(K.Beacon,"Osłoń sygnał powrotny","Guard the return signal",seconds:10),
                "Ratownicy utknęli pod pomostem. Dostrój skaner i chroń nadajnik, aż odbiorą drogę wyjścia. Wróć, gdy odpowiedzą.",
                "Our rescuers are trapped below the catwalk. Tune the scanner and guard the beacon until they receive the escape route. Report back when they reply."),
            new("Przywróć tlen w izolatce","Restore oxygen to isolation",
                new(K.Cell,"Zabierz ogniwo pompy","Take the pump cell"),new(K.Generator,"Zasil pompę tlenu","Power the oxygen pump",3),
                "W izolatce kończy się tlen. Znajdź zapasowe ogniwo i podłącz je do pompy. Daj mi znać, kiedy ruszy.",
                "Isolation is running out of oxygen. Get a spare cell and wire it into the pump. Let me know when it starts.")
        },
        {
            new("Ocal partię stopu","Salvage the alloy batch",
                new(K.Ingot,"Zabierz sztabkę wzorcową","Take the reference ingot"),new(K.Scanner,"Porównaj skład stopu","Check the alloy mix",-3),
                "Wytapiacz odlewa drony z naszych zapasów. Weź sztabkę z rozdzielni i porównaj ją ze stopem na taśmie. Przynieś mi wzorzec.",
                "The Smelter is casting drones from our stock. Take the reference ingot from the switchyard, compare it with the alloy on the belt and bring it back."),
            new("Przejmij transport złomu","Divert the scrap shipment",
                new(K.Archive,"Zabierz list przewozowy","Take the waybill"),new(K.Console,"Przestaw zwrotnicę","Reroute the freight",3),
                "SI kieruje złom prosto do hali dronów. Z listu przewozowego odczytasz numer wagonu. Przestaw zwrotnicę i daj mi znać.",
                "The AI is routing scrap straight to the drone hall. Get the wagon number from the waybill, switch the track and report back."),
            new("Uratuj zapas form","Save the casting moulds",
                new(K.Cell,"Zabierz ogniwo suwnicy","Take the crane cell"),new(K.Generator,"Osłaniaj napęd suwnicy","Guard the crane motor",seconds:10),
                "Formy do rur chłodzących jadą do przetopu. Przynieś ogniwo do napędu i osłaniaj suwnicę, aż zdejmę je z taśmy. Wróć po odbiór.",
                "Our moulds for cooling pipes are about to be melted down. Bring a cell to the motor and cover the crane while I lift them off the belt. Meet me back here.")
        },
        {
            new("Zatrzymaj pusty tramwaj","Stop the runaway tram",
                new(K.Archive,"Znajdź kod zajezdni","Find the depot code"),new(K.Console,"Odetnij zasilanie szyn","Cut power to the rails",3),
                "Pusty tramwaj krąży po pętli. Jego dzwonek przyciąga stado pod nasz schron. Zdobądź kod i odłącz szyny. Wróć po klucz do osłony.",
                "An empty tram keeps circling the loop. Its bell draws the pack to our shelter. Find the code and cut rail power. Come back for the shield key."),
            new("Zaświeć drogę do schronu","Light a route to the shelter",
                new(K.Cell,"Zabierz baterię tablicy","Take a sign battery"),new(K.Beacon,"Osłoń drogowskaz","Protect the shelter sign",seconds:9),
                "Ludzie z peronu nie widzą wejścia do schronu. Zdobądź baterię i pilnuj tablicy, aż zapali się zielona strzałka. Daj mi znać.",
                "The people on the platform cannot see the shelter door. Find a battery and protect the sign until the green arrow comes on. Report back."),
            new("Odszukaj ostatni skład","Find the last train",
                new(K.Scanner,"Namierz sygnał kabiny","Trace the cab signal",-3),new(K.Drone,"Wyślij drona do tunelu","Send a drone into the tunnel",2),
                "Mam kontakt z ostatnim pociągiem, ale na obu torach słyszę ten sam głos. Skaner znajdzie źródło. Wyślij tam drona i wróć z raportem.",
                "I can hear the last train on both tracks. Use the scanner to locate the real signal. Send in a drone and bring me the report.")
        },
        {
            new("Przywróć imiona śpiącym","Give the sleepers their names back",
                new(K.Archive,"Odzyskaj rejestr opasek","Recover the wristband log"),new(K.Scanner,"Dopasuj rytmy serc","Match the heartbeats",-3),
                "SI wymazała nazwiska z komór. Szukam brata. Znajdź rejestr opasek, dopasuj tętna na skanerze i przynieś mi listę.",
                "The AI erased every name on the pods. I need to find my brother. Find the wristband log, match the pulses on the scanner and bring me the list."),
            new("Ogrzej namiot ratunkowy","Heat the rescue tent",
                new(K.FuelPack,"Zabierz paliwo do agregatu","Take generator fuel"),new(K.Generator,"Podłącz ogrzewanie","Wire up the heaters",3),
                "Na płótnie od środka osiada szron. Gdzie mam przyjąć ludzi po wybudzeniu? Przynieś paliwo, podłącz grzałki i wróć po mnie.",
                "There's frost inside the tent. Anyone fresh out of a pod will freeze in a minute. Get fuel, wire up the heaters and come back for me."),
            new("Sprowadź patrol ze śnieżycy","Guide the patrol home",
                new(K.Drone,"Wyślij drona z flarą","Send up a flare drone",2),new(K.Beacon,"Osłoń światło naprowadzające","Guard the guiding light",seconds:9),
                "Ratownicy minęli nas dwa razy. W tej bieli nie widzą nawet własnych śladów. Wyślij drona z flarą i broń latarni, aż dotrą do mostu. Wróć do mnie.",
                "The medics passed us twice. They can't even see their own tracks in this blizzard. Send up a flare drone and guard the beacon until they reach the bridge. Report back.")
        },
        {
            new("Znajdź zaginioną dostawę","Trace the missing shipment",
                new(K.Archive,"Zabierz wykaz dostaw","Take the delivery log"),new(K.Scanner,"Sprawdź plomby skrzyń","Check the crate seals",-3),
                "Podpisałem odbiór leków, a w skrzyniach jest amunicja. Znajdź wykaz dostaw, zeskanuj plomby i przynieś mi dokumenty.",
                "I signed for medicine. The crates are full of ammo. Find the delivery log, scan the seals and bring me the papers."),
            new("Uwolnij załogę z rampy","Free the loading crew",
                new(K.Cell,"Zabierz ogniwo windy","Take the lift battery"),new(K.Console,"Opuść windę towarową","Lower the cargo lift",3),
                "Magazynierzy utknęli na rampie. Zabierz ogniwo z warsztatu i opuść windę z pulpitu w hali. Wróć, gdy zjadą na dół.",
                "The crew is stranded on the loading platform. Get a battery from the workshop and lower the lift from the hall console. Tell me when they're down."),
            new("Oznacz bezpieczny wyjazd","Mark a safe exit",
                new(K.Drone,"Wyślij drona na zwiad","Scout the yard by drone",2),new(K.Beacon,"Osłoń światło przy bramie","Guard the gate light",seconds:9),
                "Dym zasłania plac. Kierowcy nie widzą, która brama jest otwarta. Wyślij drona, osłoń światło przy wyjeździe i wróć do mnie.",
                "Smoke covers the yard. Our drivers can't see which gate is open. Send a drone to find it, guard the exit light and come back.")
        }
    };

    internal static Story Get(int map,int variant)=>catalogue[map-1,variant];
    static string Key(int map)=>"Frontier_SideOrders_v1_"+map;

    // Low two bits are the offer on screen. Bits 2..4 contain the other
    // unplayed variants in this set. Start Khepri with its new convoy.
    static int Initial(int map)
    {
        int first=map==2?1:0;
        return ((7^(1<<first))<<2)|first;
    }
    static int Read(int map)
    {
        int state=PlayerPrefs.GetInt(Key(map),-1);
        int next=state&3;
        return state<0 || state>=32 || next>=3 || ((state>>2)&(1<<next))!=0 ? Initial(map):state;
    }
    static int Advance(int state,System.Random dice)
    {
        int next=state&3;
        int available=state>>2;
        int pool=available!=0?available:7;
        int options=pool&~(1<<next);
        int pick=dice.Next(2)==0?0:2, direction=pick==0?1:-1;
        while((options&(1<<pick))==0)pick+=direction;
        return ((pool^(1<<pick))<<2)|pick;
    }
    static readonly System.Random shuffle=new();
    internal static int Index(int map)
    {
#if UNITY_EDITOR
        if(Survey>=0)return Survey;
#endif
        return Read(map)&3;
    }

    internal static void Deploy(int map,int variant)
    {
#if UNITY_EDITOR
        if(Survey>=0)return;
#endif
        int state=Read(map);
        if((state&3)!=variant)return;
        PlayerPrefs.SetInt(Key(map),Advance(state,shuffle));
        PlayerPrefs.Save();
    }
#if UNITY_EDITOR
    internal static int Survey=-1;
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ClearSurvey()=>Survey=-1;

    internal static void Verify()
    {
        if(catalogue.GetLength(0)!=MissionTravel.MapCount || catalogue.GetLength(1)!=3)
            throw new System.InvalidOperationException("Side story catalogue size");
        var dice=new System.Random(127);
        var pl=new System.Collections.Generic.HashSet<string>();
        var en=new System.Collections.Generic.HashSet<string>();
        for(int map=1;map<=MissionTravel.MapCount;map++)
        {
            for(int index=0;index<3;index++)
            {
                var job=Get(map,index);
                if(!pl.Add(job.pl) || !en.Add(job.en) || string.IsNullOrWhiteSpace(job.Title) ||
                    map>=4 && (string.IsNullOrEmpty(job.request) || string.IsNullOrEmpty(job.requestEN)))
                    throw new System.InvalidOperationException("Side story data / "+map+" / "+index);
            }
            int state=Initial(map),last=-1,seen=0;
            for(int trial=0;trial<300;trial++)
            {
                int id=state&3;
                if(id>2 || id==last || (seen&(1<<id))!=0)
                    throw new System.InvalidOperationException("Repeated side mission on map "+map);
                seen|=1<<id;
                if(trial%3==2)seen=0;
                last=id;
                state=Advance(state,dice);
            }
        }
        Debug.Log($"Frontier / Side stories / OK / {catalogue.Length} localized variants, {300*MissionTravel.MapCount} draws, no duplicate in set or across boundary");
    }
#endif
}
}
