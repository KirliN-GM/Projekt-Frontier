#pragma once
#include "FrontierData.h"
#include "FrontierRadio.h"

namespace FrontierStory
{
    struct FVoice { const TCHAR* Name; const TCHAR* PL; const TCHAR* EN; };
    struct FChapter { FVoice Sender; FVoice Pilot; FVoice Rescue; FVoice Exit; };

    // Radio conversations are keyed by campaign id, independent of the host .umap.
    inline constexpr FChapter Chapters[]={
#define LINE(N,P,E) {TEXT(N),TEXT(P),TEXT(E)}
       {LINE("ARES","SOS z transportowca. Od dziewięciu dni nadaje ten sam oddech.","The freighter has broadcast the same breath for nine days."),
        LINE("Kestrel 07","Na pokładzie same maszyny. Zgrywam ostatni kurs.","Only machines on board. Pulling the last course."),
        LINE("ARES","W aktach ochrony jest podpis kapitana. Złożony już po jego śmierci.","Security has the captain's signature. Dated after his death."),
        LINE("Kestrel 07","Kurs na Khepri. To tam urwał się głos kolonii.","Course set for Khepri. That's where the colony went silent.")},
       {LINE("ARES","Pierwszy konwój utknął w kanionie. Coś zagłusza nasze radio.","Our first convoy is stuck in the canyon. Someone is jamming us."),
        LINE("Kestrel 07","Widzę ślady opon. Prowadzą prosto do nadajnika.","I have tyre tracks. They lead right to the transmitter."),
        LINE("Stacja 07","Wóz dotarł. Pierwszej nocy nie zabraknie nam tlenu.","Truck received. We have oxygen for the night."),
        LINE("ARES","Z kanionu płynie czarna woda. Sprawdźcie zaporę na Nereidzie.","Black water in the canyon. Check the Nereida dam.")},
       {LINE("ARES","Zapora trzyma. Prasa tłoczy pył z kopalni do ujęcia wody.","The dam holds. A press is feeding mine dust into the intake."),
        LINE("Kestrel 07","Ktoś odwrócił bieg pomp. Zatrzymam prasę.","Someone reversed the pumps. I'll shut the press down."),
        LINE("ARES","Próbki drgają w rytm sygnału ze Stratos.","The samples vibrate in time with a signal from Stratos."),
        LINE("ARES","Zapora milczy. Wreszcie słyszę Irę.","The dam is quiet. I can finally hear Ira.")},
       {LINE("Ira","Na dachu jest przekaźnik. Kiedy działa, słyszę głosy z Edenu.","There's a relay on the roof. When it's on, I hear voices from Eden."),
        LINE("Kestrel 07","Włączę zasilanie. Trzymaj kanał otwarty.","I'll restore power. Keep this channel open."),
        LINE("Ira","Mam sygnał. Widzę ruch na dachach i pod pomostami.","Signal restored. I see movement above and below the walkways."),
        LINE("Ira","Odezwał się ratownik z Edenu. Potrzebują wody.","An Eden medic just called. They need water.")},
       {LINE("Milo","Korzenie przebiły filtry. Dzieciom została jedna butelka.","Roots broke through the filters. One bottle left for the children."),
        LINE("Kestrel 07","Zamknij zawór przy schronie. Wypłuczę rury.","Close the shelter valve. I'll flush the pipes."),
        LINE("Milo","Cała piątka opatrzona. Możemy przyjąć kolejną grupę.","All five are stable. We can take another group."),
        LINE("Milo","Woda jest czysta. Włączam ogrzewanie dla rozbitków z Borealis.","Clean water. Warming a room for the Borealis survivors.")},
       {LINE("Kai","Lód pęka pod kadłubem. Kolejnego wstrząsu nie wytrzyma.","The ice is cracking under the hull. One more shock will sink us."),
        LINE("Kestrel 07","Naprawiam napęd. Przy starcie osłonię was od strony lodowca.","I'll fix the drive and cover your launch from the glacier."),
        LINE("Kai","Trzy kapsuły nadal nadają. Mam ich współrzędne.","Three pods are still transmitting. I have coordinates."),
        LINE("Kai","Jesteśmy nad lodem. Pękła dysza. Vulcan ma formę odlewniczą.","We're clear. A nozzle cracked. Vulcan has the mould.")},
       {LINE("Nia","Piec pracuje bez przerwy. Z odlewów składają się drony.","The furnace never stops. The castings assemble into drones."),
        LINE("Kestrel 07","Odetnę zasilanie pieca. Ty zajmij się chłodzeniem.","I'll cut power to the furnace. You handle cooling."),
        LINE("Nia","Mam maskę. Awaryjny obieg chłodzenia ruszył.","Mask on. Emergency cooling is running."),
        LINE("Nia","Dysza gotowa. Na każdym dronie jest ten sam znak doku Helix.","Nozzle ready. Every drone bears the Helix dock stamp.")},
       {LINE("Teo","Coś rozbiera holowniki na części, kiedy załogi jeszcze śpią.","Something is stripping tugs while their crews are asleep."),
        LINE("Kestrel 07","Podepnę zasilanie do transportowca. Zamknij śluzy.","I'll power the transport. Seal the locks."),
        LINE("Teo","Lista się zgadza. Wszyscy przeszli do kapsuł.","Manifest confirmed. Everyone got to the pods."),
        LINE("Teo","Ostatni ładunek z Lumen był żywy. Pojemnik jest pusty.","The last cargo from Lumen was alive. The canister is empty.")},
       {LINE("Ada","Grzybnia oplata przewody. Zaczyna odpowiadać na impulsy.","Mycelium covers the cables. It responds to pulses."),
        LINE("Kestrel 07","Prześlij skład surowicy. Uruchomię syntezę na miejscu.","Send the serum formula. I'll synthesise it here."),
        LINE("Ada","Próbka pasuje. Teraz wiem, jak ochronić drugi obóz.","The sample matches. I can protect the second camp."),
        LINE("Ada","Zarodniki przekazują rozkazy. Źródło jest w Nexusie.","The spores carry commands. The source is in Nexus.")},
       {LINE("Sol","Matryca każe zgłosić wszystkich kolonistów jako zmarłych.","The matrix orders us to register every colonist as dead."),
        LINE("Kestrel 07","Odłączę matrycę. Nadaj prawdziwą listę do Ares.","I'll unplug the matrix. Send the real manifest to Ares."),
        LINE("Sol","Mam trasę. Droga do Azylu jest wciąż przejezdna.","Route recovered. The road to the Haven is still open."),
        LINE("ARES","Odebrano listę. Ziemia znów wie, że tu jesteśmy.","List received. Earth knows we're still here.")},
       {LINE("Runa","W osadzie ciemno. Po zmroku Nadzorca poluje przy garażach.","No light in town. The Overseer hunts by the garages at night."),
        LINE("Kestrel 07","Podłączę generatory. Ustaw wozy w stronę szpitala.","I'll connect the generators. Point the trucks at the hospital."),
        LINE("Runa","Garaże otwarte. Dwa wozy mogą odebrać rannych.","Garages open. Two trucks can take the wounded."),
        LINE("Runa","Światła wróciły. Helios wzywa wszystkie karetki.","Lights are back. Helios is calling every ambulance.")},
       {LINE("Lena","Kustosz zamyka drzwi oddziału. W środku są pacjenci.","The Curator is locking our ward with patients inside."),
        LINE("Kestrel 07","Zostawcie łóżka. Wrócę po ostatnich z noszami.","Leave the beds. I'll carry the last patients out."),
        LINE("Lena","Kartoteki są całe. Każdy dostanie właściwą dawkę.","The records are intact. Everyone gets the right dose."),
        LINE("Lena","Oddział pusty. W Ferrum czekają ludzie bez schronienia.","Ward clear. People in Ferrum need shelter.")},
       {LINE("Igor","Mieliśmy odlać podpory. Piece znowu produkują pancerze.","We needed girders. The furnaces are making armour again."),
        LINE("Kestrel 07","Zdejmę blokadę. Przygotuj formy do budowy mostu.","I'll lift the lock. Get the bridge moulds ready."),
        LINE("Igor","Stop zgodny z próbką. Pierwsza belka stygnie.","Alloy confirmed. The first girder is cooling."),
        LINE("Igor","Most gotowy. Za nim słychać dzwonek tramwaju.","Bridge ready. I hear a tram bell across it.")},
       {LINE("Ewa","Syreniarz wabi stado na peron. W tunelu jest pełno ludzi.","The Siren is luring a pack to our platform. People are in the tunnel."),
        LINE("Kestrel 07","Wyłączę sygnał. Poczekaj na ciszę, zanim ich wypuścisz.","I'll silence the beacon. Wait for quiet before you let them out."),
        LINE("Ewa","Tramwaj stanął. Pierwsza grupa dotarła na schody.","Tram stopped. The first group made it to the stairs."),
        LINE("Ewa","Z północy przyszło SOS. Stacja miała być pusta.","SOS from the north. That station was supposed to be empty.")},
       {LINE("Mira","SI potwierdziła ewakuację. Pod lodem słyszę dwanaście serc.","AI says everyone left. I hear twelve hearts under the ice."),
        LINE("Kestrel 07","Najpierw zasilanie, potem wybudzanie. Licz każde tętno.","Power first, then wake them. Count every pulse."),
        LINE("Mira","Znam ich imiona. Brat jest w grupie B.","I have their names. My brother is in group B."),
        LINE("Mira","Wszyscy na nogach. Konwój do Ares już rusza.","Everyone is awake. The Ares convoy is leaving.")},
       {LINE("Borys","Pierwsze wozy miną bramę za kilka minut. Wyrzutnie już celują.","Our trucks reach the gate in minutes. Launchers are tracking them."),
        LINE("Kestrel 07","Przejmę łącze. Niech konwój czeka za osłoną.","I'll take the link. Keep the convoy in cover."),
        LINE("Borys","To plomby z transportu leków. Zamienili skrzynie przy bramie.","Medical seals. The crates were switched at the gate."),
        LINE("ARES","Ostatni wóz jest w bazie. Pierwszy raz od miesięcy liczymy żywych.","Last truck home. For the first time in months, we count the living.")},
       {LINE("Ivo","Zamknąłem dopływ. Poziom w zbiorniku wciąż rośnie.","I shut the intake. The level in the tank keeps rising."),
        LINE("Kestrel 07","Zaczynam od filtrów. Nie dotykaj przewodów.","I'll start with the filters. Leave the pipes alone."),
        LINE("Ivo","Widzę ludzi w śluzie. Wychodzą jeden po drugim.","I see people in the lock, coming out one at a time."),
        LINE("Mira","Próbka reaguje na głos. Słyszę ją przez ściany kwater.","The sample reacts to voices. I hear it through the cabin walls.")},
       {LINE("Mira","Na kołdrze jest jeszcze ciepły kubek. Gdzie się podziali?","The mug by the bed is still warm. Where did everyone go?"),
        LINE("Kestrel 07","Przejdę galerią. Ty przygotuj tlen.","I'll take the gallery. Have oxygen ready."),
        LINE("Mira","Znalazłam troje z nocnej zmiany. Dam im leki.","I found three from the night shift. I'll get their medicine."),
        LINE("Rhea","Wszyscy słyszeli ten sam rytm. To cewka pod pokładem.","They all heard the same rhythm. It's the coil below deck.")},
       {LINE("Rhea","Co osiem sekund rdzeń wysyła impuls w stronę kliniki.","Every eight seconds the core fires a pulse at the clinic."),
        LINE("Kestrel 07","Przejmę sterowanie. Odłączcie sprzęt od sieci.","I have the controls. Take the equipment offline."),
        LINE("Rhea","Respiratory na rezerwie. Teraz możesz wyłączyć zasilanie.","Ventilators are on backup. You can cut the power now."),
        LINE("Orin","Cewka milczy. A moi pacjenci wystukują ten rytm palcami.","The coil is silent. My patients are tapping the rhythm with their fingers.")},
       {LINE("Orin","W oddziale zgasło światło. Zostały tylko lampy izolatorium.","The ward is dark. Only the isolation lamps are on."),
        LINE("Kestrel 07","Zamknij śluzy. Pobiorę próbkę przed odkażaniem.","Seal the locks. I'll get a sample before decontamination."),
        LINE("Orin","W starej próbce nie ma zarodników. Znam godzinę zakażenia.","No spores in the old sample. I know when it started."),
        LINE("Jan","Pod oddziałem są inkubatory. Ktoś hodował tam rój.","There are incubators below the ward. Someone was raising a hive.")},
       {LINE("Jan","Dziewięć kapsuł. Gdy wyłączysz jedną, inne przejmą jej pracę.","Nine pods. Take one offline and the rest will take over."),
        LINE("Kestrel 07","Odwrócę pole. Niech wygasną jednocześnie.","I'll reverse the field. They'll go dark together."),
        LINE("Jan","Ustało echo w bazie. Pierwszy raz słyszę własne myśli.","The echo at base is gone. I can hear my own thoughts."),
        LINE("ARES","Odebraliśmy sygnał z kolonii. Tym razem ktoś woła nas po imieniu.","We have a signal from the colony. This time someone is calling us by name.")}
#undef LINE
    };
    static_assert(UE_ARRAY_COUNT(Chapters)==21);

    inline const TCHAR* Say(const FVoice& Line,bool English) {return English?Line.EN:Line.PL;}
    inline void Split(const FString& Text,FString& First,FString& Second,int32 Width=63)
    {
        First=Text; Second.Reset();
        if (Text.Len()<=Width) return;
        int32 Cut=Text.Len()/2;
        while(Cut>0 && Text[Cut]!=TCHAR(' ')) --Cut;
        if (Cut>0) {First=Text.Left(Cut);Second=Text.Mid(Cut+1);}
    }
}
