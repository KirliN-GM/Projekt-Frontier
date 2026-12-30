# Project Frontier · plan kooperacji

Aktualizacja z 30.12.2026. [Wyniki 0.1.16](QA-0116.md) · [Kryteria do 100/100 dla każdego punktu](Kryteria-100.md) · [Poprzednia wersja](QA-0115.md). Przy zamykaniu każdego zadania należy powtórzyć trzy etapy i wszystkie trzynaście punktów w odpowiedzi, zaktualizować oceny w tym pliku i krótko wskazać dowody. Zachować numerację. Procenty są oceną wykonania poszczególnych punktów. Nie należy ich uśredniać jako gotowości gry online. [Pierwotne założenia](Przed-multiplayerem.md) mają charakter historyczny.

## A · Reguły i architektura

| Nr | Zadanie | Ocena | Podstawa i najbliższa praca |
|---|---|---:|---|
| 1 | Zasady kooperacji PvE | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 2 | Przebudowa architektury rozgrywki | 96% | Dane i logika kampanii obejmują 20 tras. Zachowano próby bez prezentacji i lokalnego kontrolera. Pozostaje rozdzielenie efektów od obiektów reguł. |
| 3 | Jeden wspólny świat misji | 96% | Wspólny GameState, jeden MVP i zgodne rozliczenia w C12. Sprawdzić ciągłość świata przy utracie prowadzącego podczas samej walki. |
| 4 | Identyfikacja wszystkich obiektów | 97% | 30 aren z oddzielną numeracją i stałymi identyfikatorami czterech beczek. Na 20 mapach dodano 494 deterministyczne grupy zniszczeń i zweryfikowano 738 brył kolizji. Następna próba obejmie te same pozycje w działającej misji sieciowej. |
| 5 | Walka pod kontrolą serwera | 96% | Serwer sprawdza stan magazynka i sam ustawia czas przeładowania. Potwierdzono działanie w meczach z SI. Weryfikacja pilota, umiejętności, ruchu i apteczek. C12 sprawdza przerwy i powtórzenia poleceń. Pozostają dłuższe pojedynki przy pełnych parametrach. |
| 6 | Zapisy kariery i ekwipunku | 97% | W 0.1.16 sprawdzono jednorazowe wypłaty, migrację starszych skrzyń i zakładanie właściwej kopii łupu. Testy obejmują pełny magazyn, błąd zapisu i ponowne dotknięcie. Pozostaje trwałe konto usługi i rozwiązywanie konfliktu rewizji między klientami. |

## B · Balans i urządzenia

| Nr | Zadanie | Ocena | Podstawa i najbliższa praca |
|---|---|---:|---|
| 7 | Kompleksowy balans sześciu klas | 95% | W 0.1.16 wykonano 19 584 symulacje sześciu klas i 12 pełnych tras na mapach 10 oraz 20. Mocniejszy zestaw i wydane punkty zmniejszają liczbę zgonów. Potrzebne przejścia ludzkie, pomiar całej kariery i testy wszystkich klas na granicach 9–11 i 19–21. |
| 8 | Optymalizacja mobilna | 100/100 w UE dla 0.1.13 | Brak nowej oceny wydajności 0.1.16. [Pomiary 0.1.13](QA-0113.md) obejmowały 60/60 widoków, 3/3 stany bazy i 15/15 scen. Odświeżyć pomiary Ares, kolosów, skrzyni oraz 5v5 na 30 arenach. Bateria, temperatura i FPS telefonu poza oceną UE. |

## C · Multiplayer

| Nr | Zadanie | Ocena | Podstawa i najbliższa praca |
|---|---|---:|---|
| 9 | Prototyp sieci na wszystkich aktywnych mapach | 95% | Procesy UE na jednym komputerze. Sprawdzono 20 map, duety i trójki. Pozostaje długa próba sterowania przez ludzi i obserwacja na nowych trasach. |
| 10 | Wspólna walka i umiejętności drużynowe | 96% | [Zestawy kooperacyjne](C10-Wyposazenie.md). W 0.1.16 pełny duet i trio na 10 i 20 przegrały przy nieruchomej obronie i wygrały z unikami. Sprawdzić pozostałe składy, pociski AI oraz skraj zasięgu 10 m przy opóźnieniu. |
| 11 | Pełna misja kooperacyjna | 96% | [Pełna misja](C11-Misja.md). Na mapach 10 i 20 zgodne wyniki z 7 procesów UE, 5 osobistych wypłat i kontrola powtórki. Pozostaje przejście przez ludzi od lobby przez założenie łupu do pierwszego trafienia w następnej misji. |
| 12 | Testy jakości połączenia | 97% | [Pomiary C12](C12-siec.md) w UE. 50 lokalnych misji, 100 powrotów i 30 201 zgodnych porównań stanu. Do rozszerzenia o pełną kombinację profili na żywo i sprawdzenie przełączeń rzeczywistej sieci. |
| 13 | Infrastruktura online | 64% | [Kolejka PvP](PvP-kolejka.md) i [odzyskiwanie misji](C13-lokalnie.md). Zaliczone 64 testy usługi oraz lokalne dobieranie kolejnej drużyny w UE. Kolejne kroki to trwałe konta i synchronizacja kariery, wdrożenie i próby z zewnątrz. |

## 30.12.2026 · Dalsza gra z drużyną w 0.1.14

[Raport](QA-0114.md) · [Areny](Areny-0114.md) · [Skrzynie](Lup-0114.md) · [PvE](Kontynuacja-PvE.md). W APK można sprawdzić trening i kooperację lokalną. Testy oddzielnych klientów i dobierania przeciwnika w katalogu odbyły się na jednym komputerze. Do gry z ludźmi na telefonach potrzeba klienta usługi w Androidzie, bezpiecznego transportu sieciowego i udostępnienia serwerów.

## 30.12.2026 · B8, C10 i C13 w 0.1.13

W [raporcie](QA-0113.md) osobno podano wyniki automatycznych prób w UE, kontrolę opóźnień poza punktacją i zakres lokalnego prototypu. Rozszerzenia dotyczące serwera wymagają procesów testowych UE i katalogu. Nie uruchamiają publicznej gry sieciowej w instalatorze Androida.

## 30.12.2026 · Ares, geometria uszkodzeń, B8 i lokalne C13 w 0.1.12

[Pomiary i sceny](QA-0112.md) · [Odbudowa](Ares-Odbudowa.md) · [Katalog przed misją](C13-lokalnie.md). Zgodnie z decyzją właściciela próg B8 dotyczy prób w UE. Poprzednie 60% uwzględniało również pomiary na urządzeniach, więc te dwie skale mają różne zakresy. C13 rozpoczęto po pierwszym kompletnym wyniku 97/100. Przewidziano wyłącznie próby na jednej maszynie, bez uruchamiania usług w internecie.

## 29.12.2026 · Celowanie i oprawa walki w 0.1.11

[Raport z testów](QA-0111.md). W A5 wspólne wyznaczanie trafień omija puste rogi kolizji beczek. Serwerowy test UE objął statek i kolonię. W B8 sprawdzono 20 map w podglądzie mobilnym, cztery warianty marginesów i sześć klas. Dwie nowe tekstury po kompresji ETC2 mają razem 1,33 MiB w plikach danych mipmap. Zmiany C10 obejmują prezentację strzałów pozostałych graczy. Oceny pozostają bez zmian do pomiaru na Androidzie i prób z wieloma klientami.

## 29.12.2026 · Wybór trybu i survival w 0.1.10

[Raport z testów](QA-0110.md). A2, A6 i B8 mają nowe próby. Przejście od menu przez wybór trasy i powrót z reaktora sprawdzono w UE. Nagrody są osobne dla każdego trybu. Przejścia sześciu klas sprawdzają logikę fal i zapis, ale nie wystarczają do ponownej oceny balansu. Zachowano oceny etapów. Wybór formatu PvP i lokalna kooperacja z SI nie zapewniają infrastruktury C13.

## 29.12.2026 · C12 i pięć nowych tras w 0.1.9

[Raport wydania](QA-019.md) · [Pomiary jakości połączenia](C12-siec.md). Ocena C12 dotyczy lokalnej kontroli w procesach UE. W podstawowej serii każdej mapie i liczbie osób odpowiada jeden z 12 rotowanych profili. Każdy zapis dodatkowo odtwarzano w 12 warunkach dostarczenia stanu. Nie testowano realnego przełączenia modemu, sprzętu mobilnego ani usług internetowych. Stacja Polarna pozostaje na miejscu 15, pozycja 16 służy wyłącznie do testów archiwalnych. Przebudowę tych dwóch numerów odłożono.

## 29.12.2026 · C11 i skrzynie w 0.1.8

[Raport testów i paczki](QA-018.md). Ocena C11 dotyczy lokalnej sesji w oddzielnych procesach UE. Automaty poruszają się na rzeczywistej geometrii misji. Pełne parametry walki sprawdzono na mapie 1. Przejścia 1–15 służą do kontroli przebiegu misji z przyspieszoną walką. W kolejnym etapie zmierzymy jakość połączenia. C12 oraz C13 pozostają poza tym wynikiem.

## 29.12.2026 · A5, A6 i B8 · sterowanie i widok orbitalny

[Zakres i procedura testów](Orbit-018.md). Lokalny test celowania przeszedł na 15 mapach. Sprawdzono zapis wysokości kamery, nick i 638 dotknięć w dwóch rozdzielczościach. Przeszło osiem symulowanych powrotów do gry oraz kontrola tła i monitorów. A5 pozostaje na 96%, A6 na 96%, B8 na 60%. Kompilację ARM64 trzeba uzupełnić o próbę uśpienia aplikacji, ikony i płynności na urządzeniu. Zakres weryfikacji sieciowej w C pozostaje bez zmian.

## 29.12.2026 · B8 i przebudowa Ares

[Nowy układ, sterowanie i wyniki](Ares-Cytadela.md). Widok 3D odpowiada około 80% szerokości przy 16:9. Przeszły testy 119 ulepszeń i wyboru wszystkich sześciu budynków oraz dwie próby interfejsu z 615 dotknięciami. To próby na Windows z osobnym profilem. Ocena B8 pozostaje na 60% do pomiarów na urządzeniach. Prace nie zmieniają reguł A ani zakresu sprawdzonej komunikacji w C.

## 29.12.2026 · Pojedynki, dialogi i efekty

W [raporcie z prób](C10-Pojedynek.md) są instrukcje uruchomienia 1v1, zakres testów i dane dla nowych głosów, beczek oraz silników. W 15 pojedynkach obie strony oddały celne strzały. Kontrola 30 potyczek PvE potwierdziła rozliczanie wybuchu przez serwer. Próby na tym samym komputerze nie obejmują warunków internetu. Po zwiększeniu promieni wybuchów należy sprawdzić liczbę przypadkowych śmierci na pełnych trasach z ekwipunkiem i apteczkami.

## 28.12.2026 · C10 i lądownik

[Raport i polecenia testowe](C10-Walka.md) opisują zakres potyczek Windows, 97 rozliczeń osobistych, 515 testów obiektów na mapach i scenę lądowania. Kestrel ma ruchome, osobno animowane strugi i pył reagujący na ciąg. Zmiany dotyczą projektu UE i gry Windows. Istniejąca paczka Android pozostaje z wcześniejszej wersji.

## 28.12.2026 · Ares, dialogi i otoczenie map

[Wdrożenie i próby](Ares-28.md) obejmują 119 rozbudów, 36 kombinacji głosowych, 30 prób trójek i 15 pełnych tras. Pole Medyka oraz dron Technika mają promień 10 m. Wciąż potrzebne są próby z ludźmi i pomiary na Androidzie.

## B7 · balans, dotyk i przeciwnicy

W pełnych trasach Medyk ginął częściej od Tytana, mimo przewagi w symulacji. Podniesienie osobistego leczenia z 4 do 6% maksymalnego HP na sekundę zmieniło wynik Medyka z 7 zgonów do 2 na 15 tras. Tytan również zginął dwa razy. Przy większej presji w modelu przewaga Medyka jest wyraźna, ale w zwykłym modelu zginął zaledwie 2 razy na 15 000 prób. Trzeba sprawdzić, czy sprawny gracz nie będzie zbyt samowystarczalny. W kolejnej aktualizacji promienie obu efektów wsparcia wzrosły do 10 m. Siła leczenia drużyny i redukcja obrażeń pozostały bez zmian.

- [Wyniki klas i drużyn](B7-Balance.md), [zwiększona presja](B7-Presja.md), [powtarzalność](B7-Powtarzalnosc.md) i [zasięg broni](B7-Zasieg.md). Wyniki drużyn pochodzą z modelu.
- [90 pełnych tras](B7-Przejscia.md) i [18 porównań z zaburzonym celowaniem](B7-Pozne-mapy.md) w UE. Wszystkie 16 zgonów w serii głównej nastąpiło na arenie. Zużyto 348 małych i 55 dużych apteczek. Pierwsze próby Tytana na mapach 1 i 2 blokowały osłony. Bot uwzględnia teraz tor strzału i szuka nowego stanowiska po 6 sekundach bez trafienia. W pilotażowej serii zakłóceń 15 z 18 logów zawierało odrzucone polecenia. Po ograniczeniu wychylenia osi bota powtórzono wszystkie 18 prób. Walidacja ruchu graczy pozostała bez zmian.
- [Wcześniejszy test HUD](Proby-B7.md) dokumentuje widok celu i pancerza. Wyniki starszych tras pochodzą sprzed korekty samoleczenia.
- [Testy dotyku](Dotyk-B7.md) obejmują 123 rodzaje akcji mobilnego menu, w tym PIN i potwierdzenie wyjścia, oraz dodatkowe zdarzenia w misji.
- [Modele i bestiariusz](Modele-B7.md) obejmują 48 modeli i 47 aktywnych kart. Sześć nowych wariantów zachowuje ataki i tabelę nagród swoich rodzin. Archiwalna mapa 16 pozostaje wyłączona.

## B8 · mobilna ścieżka renderowania

28 grudnia 2026 r. [Raport porównawczy](B8-Pomiary.md) obejmuje sześć par uruchomień ze stałym krokiem symulacji. [Pomiar telefonu](B8-Android.md) ma osobną procedurę. W tej serii nie podłączano ani nie odpytywano urządzeń.

- Modele w ruchu aktualizują położenie w każdej klatce. Animację szkieletu przeciwnika obliczamy od 8 do 24 razy na sekundę zależnie od odległości, stanu i znaczenia. Początek trafienia oraz zmiana fazy ataku wymuszają przeliczenie. Dwa miejsca na pełną geometrię żywych celów mają pierwszeństwo dla bossa i obiektów zajmujących dużą część obrazu. W zbliżeniu potwierdzono 84 514 trójkątów u przeciwnika i 125 038 oraz 125 242 u bossów map 4 i 15.
- Przy 60 Hz P95 w tłumie spadło z 11,24 do 6,50 ms, a podczas zbliżenia na bossa z 16,91 do 9,08 ms. Dla lądowania P95 wzrosło o około 0,1 ms. Przy jednoczesnym pojawieniu się 24 modeli najdłuższa klatka po zmianach trwała 51,32 ms. Jeden z zapisów apteczki zajął 31,50 ms. Nie należy rozluźniać zabezpieczeń zapisu. Do sprawdzenia na urządzeniu pozostają stopniowe przygotowanie modeli i czas zapisu dziennika.
- W UE przeszły 44 testy automatyczne, opcjonalny import pominięto. Ponowiono 12 testów walki i wsparcia na mapach 1, 4 i 15 oraz sześć uruchomień z zakłóceniem zapisu kariery. Osiem przebiegów interfejsu dotykowego Slate obejmowało 1611 dotknięć, w tym statek, kooperację i lobby z PIN. To testy Windows.
- Po zmianach B8 ponownie rozegrano mapę 15 wszystkimi klasami. W 6 z 6 przypadków zapis przebiegu symulacji, statystyki walki i końcowy raport trasy były identyczne z wynikiem B7. To porównanie reguł gry bez pomiaru czasu renderowania.
- Odtworzenie pomiarów w PowerShell 7 z katalogu projektu wymaga wersji Windows Development. Uruchom `./Tools/MeasureB8.ps1 -Output ./Saved/NowyPomiar`, następnie `./Tools/Report-B8.ps1 -InputPath ./Saved/NowyPomiar -OutputFile ./Saved/Wyniki.md`. Dla następnego przebiegu wybierz wolny katalog.

## Android 0.1.6 · wersja 7

Pakiet testowy Development ARM64 w `Builds/Android/Frontier.apk` ma 499 917 926 bajtów. Suma SHA-256 wynosi `8DC68EC9A356B98FF3A10911DAEBAA3B531BA9230C757260F410AF60D41AEA21`. Pakiet `com.kirlingm.frontier` zachowuje certyfikat wersji 6. Zweryfikowano podpis, wyrównanie 16 KiB, numer wersji, zasoby wbudowane w APK i zgodność zbudowanej biblioteki ARM64.

W indeksie PAK poprzedniego instalatora 0.1.5 nie było plików Fauna. Wersja 7 zawiera 48 modeli, siatki polowe i atlas bestiariusza. Wszystkie 50 plików, 10 utworów i cztery grafiki menu porównano bajtowo ze źródłem. Dwa archiwalne pliki bestiariusza pominięto przy pakowaniu. Rozmiar APK wzrósł o 40 158 224 bajty. Nie instalowano gry na urządzeniu ani w emulatorze.

## Menu i muzyka offline

27 grudnia 2026 r. Wersja Android 0.1.5 (6), Windows Development i moduł UE. Oceny A–C pozostają bez zmian. Test pakietu i podgląd mobilny nie mierzą wydajności telefonu.

**Graj** uruchamia misję solo. Karta **PvE** otwiera lokalne lobby. **PvP** w grze Windows prowadzi wprost do składu 3 na 3 lub 5 na 5. Na Androidzie i w edytorze można obejrzeć sześć skrzyń PvP i opis trybu. Na ekranie startowym gra losuje jedną z trzech ilustracji PvP, a po powrocie wybiera inną. Składy i pancerze pozostają częścią ilustracji. Brak dodatkowego renderowania drużyn w czasie rzeczywistym.

Nagrania instrumentalne w kolejności odtwarzania to Ignition Line, Black Circuit, Vector Rush, Solar Hammer, Pulse Runner, Ghost Squadron, Fracture Zone, Zero Horizon, Overpressure i Orbital Dawn. Zawierają 962,15 s dźwięku stereo 32 kHz. Pliki w `Content/FrontierData/Music` zajmują 31 001 516 bajtów. Gra czyta po jednym bloku IMA ADPCM z lokalnej instalacji, a kolejka próbek jednego utworu mieści do 65 088 bajtów. To limit tej kolejki, bez pozostałych buforów miksera. Do słuchania nie potrzeba połączenia. Uszkodzone pozycje są pomijane. Gdy nie da się otworzyć żadnej, gra wraca do wbudowanego motywu.

Próby wykonano na oddzielnych profilach. `Tools/CheckAuthority.ps1 -Mode Suite` zakończył 42 testy, z pominięciem opcjonalnego importu. `Tools/CheckDeckTracks.ps1` sprawdził trafianie w przyciski, obydwa języki, powrót z trybów, cztery grafiki i dziesięć utworów przy 1600 × 900 oraz 1800 × 810. `Tools/CheckWindows.ps1 -DX11 -MobilePreview -PilotAudio` objął 41 widoków i odpowiedzi postaci, a `Tools/CheckCoop.ps1 -UI -MobilePreview` dziewięć widoków lobby. W APK potwierdzono zgodny podpis i porównano nagrania oraz ilustracje z materiałami wejściowymi. Nie uruchamiano gry na telefonie.

## Punkt 9 · lokalne sesje na mapach 1–15

Stan z 26 grudnia 2026 r. Wersja Windows Development. Wybierz **Kooperacja → PvE / PvP · Prototyp na jednym PC**. Wybierz mapę, skład i kanał, następnie **Utwórz mecz**. Proces serwera działa bez renderowania oraz bez miejsca gracza. Mecz zaczyna się po dołączeniu całego składu. Gospodarz może zakończyć obserwację bez zatrzymywania serwera. Wcześniejsze rozdziały opisują stan z czasu danego etapu.

### Drugi gracz na tym samym komputerze

Zwykłe uruchomienie drugiego okna na tym samym profilu nie tworzy drugiego gracza. Dołączając do gry utworzonej z głównego profilu, użyj odrębnego lokalnego profilu z numerem 2 lub wyższym. Numery profili nie przydzielają drużyn. Przykład dla mapy 4, składu PvE na 3 osoby i kanału 1, uruchamiany z folderu FrontierUE w PowerShell.

```powershell
.\Tools\StartLocalPilot.ps1 -Seat 2 -Map 4 -Party 3 -Channel 1 -Class 2
.\Tools\StartLocalPilot.ps1 -Seat 3 -Map 4 -Party 3 -Channel 1 -Class 5
```

Warianty liczby graczy to 2 i 3 dla PvE oraz 6 i 10 dla PvP. Klasy mają indeksy 0–5. Opcja `-Menu` otwiera dany profil w menu. Sterowanie odbywa się w aktywnym oknie. Ruch obsługują WASD, obrót Q/E lub prawy przycisk myszy, a strzał spacja albo lewy przycisk. Klawisz C lub przycisk zdolności uruchamia umiejętność. Esc otwiera status bez zatrzymywania walki. W prototypie używane są podstawowe statystyki klas. Od C10 PvE obejmuje trzy fale i bossa na obszarze lądowania. W PvP gracze są przypisywani naprzemiennie do drużyn i walczą do utraty żyć przez drużynę lub do końca limitu 15 minut. W tym wariancie nie ma jeszcze terminali, pełnych celów kampanii ani wyposażenia z kariery. Do gry z SI nadal służy **Utwórz lobby**.

### Obserwacja i nagrody

- Po trzeciej śmierci Q/E i strzałki na ekranie wybierają tylko podłączonych, żywych sojuszników. Kamera nie zmienia właściciela poleceń, konta ani klasy. Gdy nie ma odpowiedniego celu, kamera czeka na odrodzenie. Wyjście przez menu przy zerze żyć zapisuje żądanie nagrody i pozwala od razu zagrać w innej instancji, także na innym kanale. Dopóki gracz ma życie, potwierdzone opuszczenie trwającej walki odbiera nagrodę i nakłada blokadę 180 sekund.
- Skrzynia PvE wymaga zwycięstwa. W PvP przyjęto nagrodę za udział do zakończenia meczu dla obu stron, także po wcześniejszym wyczerpaniu żyć. Wynik jest przypisany do pary profil–mecz. Serwer publikuje go po finale. Odbiór następuje w menu, po powrocie do gry lub podczas następnego rozliczenia. Powtórzenie komunikatu tylko potwierdza istniejący wpis. W profilu z SI dokończenie po wyjściu jest uproszczoną symulacją ocalałych, ich broni, życia i pozostałych sił przeciwnika. Po zamknięciu gry symulacja SI zostaje wznowiona przy kolejnym uruchomieniu profilu.
- Wzorzec jest oddzielny dla każdego profilu, mapy i czterech trybów (solo, kooperacja, PvP 3 na 3, PvP 5 na 5). Pierwsza wypłata po aktualizacji ustala zawartość, ponieważ w starszym zapisie nie było historii losowań. Zmiana klasy nie zmienia skrzyni. Powtarzają się również brak przedmiotu lub apteczki oraz ograniczenia klasowe. Nowy egzemplarz ma własny numer. Wymiana każdego piątego fragmentu jest osobną operacją profilu. Ponowny odbiór tego samego wyniku nie daje drugiej nagrody.

### Wyniki kontroli C9

Ostatnia seria na tej samej wersji Windows zakończyła się wynikiem 60/60 scenariuszy na mapach 1–15. Wymuszono łącznie 180 śmierci, sprawdzono 315 korekt pozycji i 60 rozstrzygnięć. W tych próbach wymuszenie wyniku służy do sprawdzania komunikacji, widoku i nagród. Pełne misje kampanii przez sieć pozostają w C11.

| Próba | Co sprawdzono |
|---|---|
| Gospodarz i drugi gracz z obrazem | 15/15 scenariuszy, w tym 30 korekt pozycji. Pierwsza próba podczas kompilacji modułu edytora przekroczyła limit na mapie 14. Po kompilacji powtórzono wszystkie 15 scenariuszy z tym samym limitem. |
| Oddzielny serwer i klienci | Po 15/15 scenariuszy dla składów 3, 6 i 10. W każdej próbie wyeliminowany uczestnik wychodził przed finałem. Zapisano 45 żądań oczekujących. Wszystkie 45 rozliczono po wynikach, bez drugiej wypłaty. |
| Sterowanie i kamera | Na 15 mapach w każdym z tych trzech składów skorygowano błąd przewidywanej pozycji we wszystkich 285 wystąpieniach gracza. W 5 na 5 sprawdzono czterech sojuszników i zawinięcie listy. Osobny test obu drużyn obejmuje wszystkie kombinacje żywych, martwych i odłączonych celów. |
| Ponawianie | Przy pierwszym podejściu po zmianie formatu pakietów brakowało potwierdzenia na mapie 9. Po poprawce klient czeka na odpowiedź serwera i ponawia samo potwierdzenie. Kontrolne pominięcie pierwszej wiadomości po zapisie nie powoduje ponownego przyznania łupu. |
| Rzeczywiste trafienia w prototypie | Dodatkowe automatyczne próby ze strzałami w Windows. Na mapie 4 serwer rozliczył 283 trafienia, jedną śmierć i trzy fale. Na mapie 1 w 3 na 3 rozliczył 49 trafień i dziewięć zgonów. W tej próbie dla powtarzalności strzelała tylko drużyna A. Te liczby nie służą ocenie balansu. |
| Trwałość i zgodność | Test powtórek na 15 mapach i w czterech trybach. Dwa wyniki z SI po zamknięciu i wznowieniu gry dały jedno zwycięstwo, jedną porażkę i jedną skrzynię. Odzyskanie zapisu oraz dziennika po kontrolowanym uszkodzeniu przeszło sześć uruchomień. Sprawdzono cztery warianty i osiem kanałów w menu Windows. |
| Zakres testów | 92/92 testy narzędzi projektu. W UE 41 wykonanych testów automatycznych zakończyło się pomyślnie. Pominięto opcjonalny import zewnętrznego zapisu. Nie testowano połączeń między komputerami, telefonu, internetu ani opóźnień operatora. |

### Ograniczenia i odtwarzanie prób

Procesy wymieniają dane wyłącznie przez UDP na 127.0.0.1. Lokalne pliki wyników wymagają wspólnego dysku. To prototyp z osobnym procesem Win64 bez obrazu, bez zdalnego uwierzytelniania, kont online czy dedykowanego pakietu UE Server. Nie należy wystawiać tego protokołu do sieci zewnętrznej. Gdy proces serwera zostanie przerwany przed publikacją, brakuje wyniku do odebrania. Przerwanie i odtworzenie całego żywego meczu pozostaje w C11. Symulowane rozłączenie z A1 i testy plików z A6 nie zastępują tej próby.

Wszystkie próby używają osobnych profili. Wariant `-Travel` przechodzi przez kolejne mapy w tych samych procesach, `-Replay` wznawia klienta po zakończeniu meczu, a `-Combat` rozstrzyga wynik trafieniami. Test kontrolny bez tej ostatniej opcji wymusza trzy zgony oraz wynik. Włącza celowy błąd przewidywanej pozycji, powtórzenia poleceń, pominięcie pierwszego potwierdzenia wyniku oraz skrócony próg odległości do kontroli rzadszych aktualizacji. Dla realnej gry wynosi on 16 metrów. Co szósta aktualizacja przesyła również odległych aktywnych przeciwników. Zmiany życia i obecności sojuszników przechodzą bez tej redukcji.

```powershell
.\Tools\CheckLink.ps1 -Travel -Listen -Render
.\Tools\CheckLink.ps1 -Travel -Party 3,6,10
.\Tools\CheckLink.ps1 -Replay -Party 3 -Maps 4
.\Tools\CheckLink.ps1 -Combat -Party 3 -Maps 4
.\Tools\CheckLink.ps1 -Combat -Party 6 -Maps 1
.\Tools\CheckCoop.ps1 -Life
.\Tools\CheckCoop.ps1 -UI -MobilePreview
.\Tools\CheckAuthority.ps1 -Mode Suite
.\Tools\CheckCareer.ps1
```

## Punkt 6 · kariera, przedmioty i wyłączne sterowanie własnym pilotem

Stan z 26 grudnia 2026 r. W Windows każda misja ma własny identyfikator. Każdy pilot jest związany ze swoim profilem. Numer miejsca, pseudonim, klasa i cel kamery nie wyznaczają odbiorcy nagrody. W ustawieniach konta po pierwszym zapisie widać skrót identyfikatora oraz numer rewizji. Odczyt starszej kariery nie nadpisuje pliku. Pierwsza udana zmiana utrwala przypisanie razem z postępem i wcześniejszymi wypłatami.

| Sytuacja | Zachowanie w A6 |
|---|---|
| Gra lokalna i trening | Zapis kariery działa w samodzielnej grze. Profile pilotów SI pozostają w pamięci. Trening nie przyznaje nagród ani nie zużywa apteczek. Świat sieciowy nie otwiera kampanii lokalnej jako konta online. |
| Ponowna wypłata | Znormalizowany identyfikator misji i właściciel chronią skrzynię, przedmioty, XP, waluty i materiały. PvE, solo i procedura nagród PvP korzystają z jednego zbioru potwierdzeń właściciela. Nie ma jeszcze meczów PvP. |
| Apteczka | Każdy udany zabieg ma kolejny numer w misji, wspólny dla trzech slotów gracza. Gra przywraca HP po potwierdzonym zapisie. Powtórzenie nie zmienia HP ani zapasu. Po ponownym związaniu z misją licznik zaczyna od ostatniego potwierdzenia. |
| Konflikt rewizji | Zapis ze starego obiektu jest odrzucany. Gra może ponowić wynik na nowszej, poprawnej wersji tego samego profilu. Przy sprzecznych danych tej samej rewizji, utracie dostępu do pliku lub zmianie właściciela blokuje zapis. |
| Przerwanie zapisu | Odczyt sprawdza sumę kontrolną oraz zawartość. Dziennik zawiera pełny zatwierdzony stan. Gra odczytuje go po przerwaniu aktualizacji A lub B. Przed kolejnym zapisem naprawia brakującą kopię. Utrata potwierdzenia powoduje porównanie danych zapisanych na dysku. |
| Sterowanie i lobby | Gracz może wybrać tylko własną klasę. Silnik odrzuca przejęcie sojusznika, również po utracie żyć. Dotyczy to ruchu, strzału, umiejętności, leczenia i interakcji. Po dwóch odrodzeniach i trzeciej śmierci działa wyłącznie obserwacja oraz obsługa statusu. |

### Próby lokalne A6

Wyniki odnoszą się do Windows Development i UE 5.9. Testy rozliczeń używają odrębnych, sztucznych karier. Do testów w interfejsie podstawiono końcowe warunki misji. Pełne trasy sprawdzono w oddzielnej serii bez renderowania.

| Próba | Wynik |
|---|---|
| Automaty UE | 37 zaliczonych, w tym migracje, konflikt rewizji i odzyskiwanie. Pominięto opcjonalny import z prywatnego pliku Unity. W ramach jednego z 37 testów wykonano 270 kombinacji, po jednej dla każdej mapy 1–15, klasy 1–6 i liczebności 1–3. |
| Odzyskiwanie | Dwie serie po trzy oddzielne uruchomienia gry. Raz uszkodzono bieżący slot, raz dziennik. Porównano sumy stanu między procesami, nagrody PvE i PvP, numery przedmiotów, waluty oraz apteczki. |
| Własny kontroler | Próby wywołania funkcji przejęcia postaci UE przed i po utracie żyć, obce polecenie, podmienione miejsce i właściciel, rozłączenie i powrót, obserwacja do porażki lub wcześniejsze wyjście. W obu zakończeniach zero nagród. |
| Lobby i wypłata | Wymuszono nowszą rewizję drugą instancją profilu. Dwa wywołania zakończenia dały jeden wynik i po jednej skrzyni dla trzech różnych profili, w tym dwóch Taranów. Zachowano nowsze dane. Sprawdzono karę po wyjściu i po 30 sekundach bez powrotu. |
| Przejścia kontrolne | Z treningowymi odrodzeniami ukończono 15/15 tras. Z trzema życiami właściciela na mapach 1, 4, 10 i 15 automat ukończył mapę 1. Na pozostałych przeszedł do obserwacji i zakończył próbę bez nagrody. To mała próba funkcjonalna. Na tej podstawie nie można oszacować szans gracza. |
| Regresja skryptów | 92/92 testy Node. |

**Ocena lokalnego A6 wynosi 96/100.** Powiązanie profili i oddzielenie trybów 24/25, pojedyncza wypłata 25/25, apteczki 24/25, migracja i odzyskiwanie 23/25. Ograniczenia obejmują awarię przed pierwszym trwałym zapisem wyniku, uszkodzenie wszystkich kopii i brak próby wieloprocesowego zapisu na telefonie. Blokada plików między procesami działa na Windows. Na innych platformach zastosowano blokadę wewnątrz procesu. Nie ma uwierzytelniania serwera ani przywracania świata po zamknięciu procesu. Do B7 zachowujemy różnice klas i mierzymy wpływ utraty ostatniego życia na ukończenie misji.

Próby uruchamiane z głównego folderu projektu przy zainstalowanej wersji Windows Development

```powershell
& .\Tools\CheckCareer.ps1
& .\Tools\CheckAuthority.ps1 -Mode Suite
& .\Tools\CheckCoop.ps1 -Commands
& .\Tools\CheckCoop.ps1 -Life
& .\Tools\CheckCoop.ps1 -UI -Travel -Outcome Pay -MobilePreview
& .\Tools\CheckCoop.ps1 -UI -Travel -Outcome Timeout -MobilePreview
& .\Tools\CheckCoop.ps1 -UI -Travel -Outcome Forfeit -MobilePreview
& .\Tools\CheckCoop.ps1 -Route -Size 3 -Headless -MobilePreview -Replay -Maps (1..15)
& .\Tools\CheckCoop.ps1 -Route -Limited -Size 3 -Headless -MobilePreview -Replay -Maps 1,4,10,15
```

Wyniki etapów 1–5 poniżej są historyczne. Od A6 nie obowiązuje żaden opis przejmowania ocalałego pilota.

## Punkt 5 · rozstrzyganie walki w Unreal Engine

W lokalnej misji tryb gry sprawdza właściciela miejsca, rolę, stan misji oraz strumień i numer polecenia. Ponownie sprawdza uprawnienia przed jego wykonaniem. Polecenie oznacza zamiar gracza. Gra wyznacza pozycję, tor, zasięg, przeszkodę, cel i obrażenia. Źródłem czasu pozostaje krok świata. Seria poleceń nie przyspiesza przeładowania. Przy chwilowym zastoju symulacja ogranicza krok do 100 ms dla obu stron.

Obie bronie są sprawdzane względem zaakceptowanego zestawu pilota. Każdy wystrzał ze strzelby wyznacza siedem osobnych torów. Przeszkoda na linii od postaci do wylotu lufy może zablokować strzał. Przy pokrywających się celach rozstrzyga stały identyfikator obiektu. Upadek modelu pozostaje efektem wizualnym. Wybuch sprawdza osłony przed zniszczeniem kolejnych obiektów. Otwarty status drużyny blokuje nowe działania pilota i pozwala dokończyć rozpoczęty unik lub szarżę. Utrata połączenia blokuje też ewakuację sterowanej postaci.

Weryfikacja obejmuje samodzielny proces UE na Windows, w tym misje bez renderowania i lokalnego kontrolera. Pozostaje zależność od pilota prowadzącego symulację. Pozostali piloci w tym teście są sterowani lokalnie. Punkty 9–12 obejmą powiązanie połączenia z kontem, równoległe wejścia klientów, synchronizację i pracę przy opóźnieniach. Nie zakładamy odporności na oszustwa na podstawie prób lokalnych.

### Dźwięki broni

Bank `Content/FrontierData/Gunshots.bin` zawiera 267 wariantów dla 89 modeli. Wtyczka Sound wygenerowała dziewięć zestawów po trzy wystrzały. Z tych 27 nagrań przygotowano odmiany dla poszczególnych modeli, zmieniając m.in. rezonans, mechanikę, barwę i wygaszenie. Wersje energetyczne mają celowo syntetyczny charakter. Skrypt `Tools/MasterReports.cjs` służy wyłącznie do ponownego przygotowania banku z prywatnych nagrań źródłowych. Do gry i testów wystarczy gotowy bank.

| Rodzaj | Modele | Warianty | Dostępność |
|---|---:|---:|---|
| Pistolet maszynowy | 12 | 36 | Medyk |
| Karabin szturmowy | 14 | 42 | Szturmowiec |
| Karabin wyborowy | 10 | 30 | Zwiadowca |
| Strzelba | 7 | 21 | Taran |
| Broń ciężka | 8 | 24 | Tytan |
| Laser | 9 | 27 | Technik |
| Pistolet | 13 | 39 | Rezerwa katalogu |
| Wyrzutnia | 7 | 21 | Rezerwa katalogu |
| Broń plazmowa | 9 | 27 | Rezerwa katalogu |

Wariant zmienia się po każdym przyjętym strzale. Mikser rezerwuje 10 głosów dla gracza oraz po 5 dla pozostałych miejsc. Dodatkowe wygaszenie trwa do 4 ms. Strzały sojuszników są cichsze i rozdzielone w stereo. Działa suwak efektów i wyciszenie. Próbki mają 24 kHz, 16 bitów i jeden kanał. Testy miksera uwzględniają wyjście 24, 44,1 i 48 kHz. W tej aktualizacji Windows gotowy bank jest również dostępny jako plik w `Builds/Windows/Frontier/Content/FrontierData`. Kolejne pełne paczki pobierają katalog FrontierData zgodnie z konfiguracją UFS.

### Próby lokalne A5 · 26.12.2026

| Co sprawdzono | Wynik | Warunek zaliczenia |
|---|---:|---|
| Polecenia i walka | 114/114 | 90 kombinacji 15 map i 6 klas z dwoma towarzyszami, 12 solo, 12 w duecie. Razem 5232 sprawdzenia na poziomie scenariusza, w tym 114 prób po 128 dodatkowych poleceń. |
| Pełne misje szkoleniowe | 15/15 | Szturmowiec i dwaj lokalni sojusznicy. Łącznie 176 625 klatek symulacji, 20 280 strzałów, 177 110 kontroli powtórzonych poleceń, 45 zapisanych etapów i 15 pojedynczych rozstrzygnięć MVP. |
| Normalny limit żyć | 4/4 | Wynik i liczba nagród zgodne z regułami. Jedna wygrana i trzy porażki. |
| Niszczenie obiektów | 3/3 | Mapy 1, 4 i 6. Łącznie 66 widocznych obiektów usuniętych przez mechanikę zniszczenia. |
| Sterowanie, życia i wypłata | 3/3 | Próby z etapu A5 obejmowały poprzednie zasady po śmierci, lobby, wypłatę i MVP. Od A6 obowiązuje wyłącznie obserwacja. |
| Mikser Windows | 6/6 | Wszystkie klasy, 6 odtworzeń na proces, załadowany pełny bank, niezerowe bufory, wyjście stereo 48 kHz. |
| Automatyczne testy UE | 35/35 | W tym zegary broni, zdolności, tor pocisku i bank audio. Pominięto opcjonalny import prywatnej kariery. |

Łącznie **180/180** przypadków w końcowej serii lokalnej UE oraz **92/92** odrębnych testów Node. Liczymy raz każdy scenariusz, bez dodawania jego sprawdzeń wewnętrznych ani prób diagnostycznych. Ocena zakresu A5 wynosi **96/100**. Brakuje niezależnego sterowania pozostałymi pilotami z oddzielnych połączeń i weryfikacji spóźnionych poleceń. To szacunek zakresu prac, a nie odsetek zwycięstw.

W iteracjach przy 15, 30, 60 i 120 Hz porównano liczbę wystrzałów, stan magazynka i oba zegary po 10 sekundach ciągłego ognia rozpoczynającego się od ostatniego naboju. Osobno sprawdzono 534 pary klasy i broni oraz 240 przebiegów zegara dla dopuszczonych kombinacji. Te próby porównują działanie logiki. Nie są pomiarem wydajności renderowania na telefonie.

**Wniosek do B7.** W próbie z trzema życiami na osobę automatyczna drużyna wygrała na mapie 1. Na mapach 4, 10 i 15 przegrała po odpowiednio 3, 1 i 2 punktach kontrolnych, bez wypłaty. W wariancie z dodatkowymi odrodzeniami najwięcej śmierci odnotowano na mapie 10 (18). To pojedyncza trasa i skład. Przed zmianami trudności powtórzyć próby B7 z różnymi zestawami, leczeniem i poziomami rozwoju.

W trakcie prób wykryto błąd zaokrągleń przy dwóch pokrywających się celach. Skorygowano wstępną selekcję. Ostateczny zasięg nadal wyznacza dokładny test trafienia. Scenariusz utraty żyć otwierał punkt kontrolny przy żywych strażnikach. Teraz najpierw pokonuje strażników i wymaga poprawnego zapisu obiektów. Współczynniki obrażeń i przeżywalności klas pozostały zróżnicowane.

Polecenia odtwarzające próby z folderu FrontierUE w PowerShell na wersji Windows Development. Każde uruchomienie ma odizolowany profil.

```powershell
.\Tools\CheckAuthority.ps1
.\Tools\CheckAuthority.ps1 -Maps 1,4 -Pilots (0..5) -Seats 0 -Hz 60
.\Tools\CheckAuthority.ps1 -Maps 2,12 -Pilots (0..5) -Seats 2 -Hz 15
.\Tools\CheckAuthority.ps1 -Mode Suite
.\Tools\CheckAuthority.ps1 -Mode Audio
.\Tools\CheckCoop.ps1 -Commands
.\Tools\CheckCoop.ps1 -Life
.\Tools\CheckCoop.ps1 -UI -Travel -Outcome Pay -MobilePreview
.\Tools\CheckCoop.ps1 -Route -Size 3 -Headless -MobilePreview -Replay -Maps (1..15)
.\Tools\CheckCoop.ps1 -Route -Limited -Size 3 -Headless -MobilePreview -Replay -Maps 1,4,10,15
.\Tools\CheckCoop.ps1 -Props -Headless -Maps 1,4,6
```

## Punkt 4 · obiekty i przeszkody

**Zakres lokalny** obejmuje mapy 1–15. Klucz przeciwnika powstaje z miejsca pojawienia się, typu i numeru mapy. Ruch, zmiana języka i zmiana prowadzącego nie modyfikują klucza. Zasadzka konwoju ma zarezerwowane dwa miejsca jeszcze przed pojawieniem się przeciwników. Asysty są powiązane z kluczem celu. Współrzędna wysokości rozdziela obiekty nad sobą.

Przy przejściu kolejnych trzech punktów kontrolnych gra zachowuje ostatni kompletny stan obiektów w pamięci misji. Obejmuje on m.in. przeciwników, pancerz, cele, rozwiązane terminale, bramy, śluzy, konwój, skarbiec, płyty elektryczne i zniszczalne obiekty. Na powierzchni zwykli wrogowie nadal mają wspólną pulę wytrzymałości zgodnie z mechaniką walki. Na statku życie i pancerz są osobne.

Odczyt w świeżym świecie wymaga zgodności wersji formatu, mapy, wielkości drużyny i katalogu. Gra sprawdza długość, sumę kontrolną, klucze i wartości przed zmianą stanu. Nie wypłaca nagród ani nie odgrywa eksplozji przy odtwarzaniu. Próby na dysku używają wyłącznie izolowanych profili testowych. Format służy do przenoszenia stanu obiektów między instancjami zgodnej wersji gry. Nie zapewnia uwierzytelnienia danych od klienta. Pełne wznowienie po awarii wymaga jeszcze kont, zapisu pilotów, zegarów walki i wkładu do MVP. Pozostaje w punktach 6 i 11.

**Ruch** korzysta z typów eksportowanych razem z geometrią. Dozwolone są wyznaczone pomosty i rampy oraz skoki na niskie przeszkody. Maksymalne wzniesienie wynosi 300 cm względem miejsca odbicia. Zabezpieczenia uwzględniają podejścia ze wzniesień. Nad zamkniętymi bramami i śluzami dodatkowa kolizja blokuje postać i znika po otwarciu drogi. Kamera oraz strzały korzystają z właściwego kształtu bramy.

**Decyzja o klasach** obowiązuje również w punkcie 7. Zachowujemy większe obrażenia Tytana i Szturmowca od Medyka oraz przewagę Medyka nad Tytanem w przeżywalności. Mierzymy przydatność każdej klasy w swojej roli. Nie dążymy do wyrównania wyników indywidualnych.

### Kontrola odtwarzania i skoków · 26.12.2026

**Wynik testów lokalnych 60/60 (100/100).** Każdy z 30 przypadków zapisu i odczytu wymagał dwóch uruchomień UE. Sprawdzono skład trzyosobowy na mapach 1–15, a na mapach 1, 2, 7, 12 i 15 również drużynę jednoosobową, dwuosobową oraz grę solo z renderowaniem. Do tego doszło 15 audytów fizyki map oraz 15 pełnych przejść z kontrolą punktów odrodzenia. Ocena zaawansowania A4 wynosi 97%. Odtwarzanie dotyczy tej samej wersji danych. Nie ma konwersji między różnymi wydaniami gry.

W każdym teście pary jeden proces zapisał stan początkowy i zmodyfikowany do własnego katalogu prób. Drugi proces wczytał te pliki z odwróconą kolejnością zwykłych przeciwników. Zmiana kolejności elementów zniszczalnych była dodatkowo sprawdzana w obrębie każdego procesu. Kontrola wymaga zgodności całego zapisu bajt po bajcie, braku ponownej wypłaty i poprawnego stanu kolizji. Obejmuje też odrzucenie duplikatu ID i 11 uszkodzonych wariantów pliku, w tym niespójny stan z poprawnie przeliczoną sumą.

| Sprawdzenie | Wynik |
|---|---|
| Spis dla trzech graczy | 1546 unikatowych kluczy na mapach 1–15. W tym 753 zwykłe stanowiska przeciwników i strażników, 15 bossów, 2 miejsca w zasadzce, 515 elementów zniszczalnych, 15 skarbców i 10 płyt. |
| Zniszczenia | Po przeładowaniu 106 obiektów nadal było zniszczonych, 15 zachowało częściowe uszkodzenia. Próbki obejmowały wszystkie typy i wysokości posadowienia na danej mapie. Niezależnie sprawdzono wyłączenie i przywrócenie kolizji wszystkich 515 elementów. |
| Geometria | 11 481 brył eksportu. Wśród 7985 wysokich przeszkód 6449 zatrzymuje postać samodzielnie, a 1536 ma dodatkową ochronę. Dłuższy zasięg sprawdzania zbocza dał 181 dodatkowych zabezpieczeń. |
| Fizyka UE | 16 642 próby prostopadłe, 17 421 ukośnych, 33 221 łuków do ścian, w tym 1749 z wyżej położonego terenu, oraz 357 łuków nad osłonami. Łącznie 67 641 prób na 15 mapach, liczonych raz. Powtórzenie dało zgodne wyniki. |

Pierwszy audyt wykrył na mapach 12–15 miejsce oparcia kapsuły na skraju bramy. Nie ustalono, czy postać mogła tam dotrzeć z miejsca startu przy normalnym sterowaniu. Po zmianie wszystkie cztery testy przeszły. Próbkowanie geometrii w Chaos nie wyklucza błędu przy innym torze ruchu lub na innym urządzeniu.

W trójosobowym treningu ponownie ukończono 15 misji. Odczyt i walidacja zapisu podczas gry objęły wszystkie 45 punktów kontrolnych. Próby objęły 160 598 klatek, 18 760 strzałów i 93 zgony prowadzącego. Trening dopuszczał kolejne odrodzenia. Zapisane dla graczy obrażenia, cele, wkład zespołowy, MVP oraz liczba zgonów prowadzącego były takie same jak w A3 na każdej trasie. To porównanie jednego składu, bez oceny skuteczności wszystkich kombinacji klas.

Suma kontrolna przebiegu klatka po klatce zmieniła się względem A3 na dziewięciu trasach. Uwzględnia m.in. pozycje w świecie. W raporcie jednej z tras dystans zmienił się z 1700,26 do 1700,25 m.

### Powtórzenie odbioru z katalogu FrontierUE

Wymagany jest aktualny build Win64 Development z zawartością gry i natywny test `Saved\WindowsQA\Traversal\FrontierTraversal.exe` skompilowany z `Tools\FrontierTraversal.test.cpp`. Każdy zestaw używa własnego profilu w Saved. Przy wariancie dwuosobowym test wczytuje stan areny bossa. W pozostałych wariantach sprawdza pierwszą otwartą bramę i dalszą blokadę.

```powershell
$qa = 'Saved\WindowsQA\Coop\Identity'
.\Tools\CheckCoop.ps1 -Identity -Headless -MobilePreview -Size 3 -Maps (1..15) -Output "$qa\Release"
node Tools\FrontierIdentity.audit.cjs "$qa\Release" 3
node Tools\FrontierTraversal.audit.cjs --identity=Saved/WindowsQA/Coop/Identity/Release
.\Tools\CheckCoop.ps1 -Identity -Headless -Size 2 -Maps 1,2,7,12,15 -Output "$qa\Duo"
.\Tools\CheckCoop.ps1 -Identity -Headless -Size 1 -Maps 1,2,7,12,15 -Output "$qa\One"
.\Tools\CheckCoop.ps1 -Identity -Solo -MobilePreview -Maps 1,2,7,12,15 -Output "$qa\Solo"
.\Tools\CheckCoop.ps1 -Route -Size 3 -Replay -Headless -MobilePreview -Maps (1..15) -Output "$qa\Replay"
```

## Punkt 3 · jedna misja i jeden MVP

**Stan z 26.12.2026** obejmuje grę lokalną na Windows w UE 5.9. Oba warianty kampanii korzystają z jednego `AFrontierMissionState` na świat. W nim działają logika sektorów, cele, brama, terminale, zegar, pogoda, pociski, przeciwnicy, boss, punkty odrodzenia i transport. Tylko prowadzący może rozpocząć krok symulacji i tylko raz na klatkę. Dodatkowi piloci wchodzą do istniejącego składu. Ich pojawienie się i odrodzenie nie tworzy mapy. Przy śmierci prowadzącego walka trwa i nie cofa położenia wrogów ani ataków bossa.

`AFrontierMode` sprawdza warunki finału przed rozliczeniem. Na statku wymaga zakończenia walki na mostku i ewakuacji, na powierzchni ukończenia zadań, wejścia na arenę, pokonania bossa i dotarcia do wyjścia. Skład PvE musi przejść trzy etapy. Porażka zamyka rywalizację bez wypłaty. `AFrontierMemberState` wiąże wkład, klasę i pozostałe życia z tożsamością w instancji. Po utracie żyć obserwacja nie przenosi punktów między graczami. `UFrontierPilotKit` oddziela HP, ruch, amunicję, zdolności i polecenia postaci.

### MVP

Jedna nagroda honorowa przy rozstrzygnięciu misji, bez dodatkowego łupu. Wynik to suma udziałów w trzech kategoriach. Gdy kategoria jest pusta, pozostałe wagi są przeliczane do 100%. Pełny remis rozstrzygają kolejno współpraca, cele, obrażenia i mniejszy identyfikator. Zawodnik po utracie trzech żyć zachowuje wkład. Rezygnacja i wygaśnięcie czasu powrotu wykluczają z rankingu.

- **45% obrażeń** za faktycznie odebrane HP i pancerz. Nadmiar ostatniego trafienia nie daje punktów.
- **30% celów** za ukończone kroki główne i poboczne, raz na cel.
- **25% współpracy** za wspólny ostrzał jednego przeciwnika w ciągu 3 sekund oraz skuteczne leczenie i osłonę sojusznika. Liczy się część puli przeciwnika lub maksymalnego HP sojusznika. Samoleczenie nie daje punktów.

### Odbiór lokalny

W trójosobowym treningu na 15 mapach odnotowano jeden świat, trzy punkty kontrolne, jedną ewakuację i jeden tytuł MVP na mapę. Sprawdzono 160 598 klatek, 18 760 strzałów i 161 071 powtórzeń poleceń, w tym 380 przy terminalach. Prowadzący Szturmowiec wygrał 15 razy. Zginął 93 razy przy treningowych odrodzeniach, poprzednio 89. Trasy zmieniły się po usunięciu resetu przeciwników. To jedna próba na mapę.

| Mapa | Klatki | Zgony prowadzącego | Cele MVP | Wynik MVP | Suma stanu |
|---:|---:|---:|---:|---:|---|
| 1 | 7446 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 2 | 4873 | 2 | 5 | 56,3 | 6bfcff50 |
| 3 | 8751 | 4 | 2 | 59,7 | 198b4b6f |
| 4 | 6430 | 4 | 2 | 59,6 | 539e8058 |
| 5 | 6304 | 4 | 3 | 58,0 | db66d79b |
| 6 | 8345 | 97% | W 0.1.16 sprawdzono jednorazowe wypłaty, migrację starszych skrzyń i zakładanie właściwej kopii łupu. Testy obejmują pełny magazyn, błąd zapisu i ponowne dotknięcie. Pozostaje trwałe konto usługi i rozwiązywanie konfliktu rewizji między klientami. |
| 7 | 10649 | 95% | W 0.1.16 wykonano 19 584 symulacje sześciu klas i 12 pełnych tras na mapach 10 oraz 20. Mocniejszy zestaw i wydane punkty zmniejszają liczbę zgonów. Potrzebne przejścia ludzkie, pomiar całej kariery i testy wszystkich klas na granicach 9–11 i 19–21. |
| 8 | 12461 | 100/100 w UE dla 0.1.13 | Brak nowej oceny wydajności 0.1.16. [Pomiary 0.1.13](QA-0113.md) obejmowały 60/60 widoków, 3/3 stany bazy i 15/15 scen. Odświeżyć pomiary Ares, kolosów, skrzyni oraz 5v5 na 30 arenach. Bateria, temperatura i FPS telefonu poza oceną UE. |
| 9 | 10592 | 5 | 9 | 59,0 | 8afbc791 |
| 10 | 17559 | 96% | [Zestawy kooperacyjne](C10-Wyposazenie.md). W 0.1.16 pełny duet i trio na 10 i 20 przegrały przy nieruchomej obronie i wygrały z unikami. Sprawdzić pozostałe składy, pociski AI oraz skraj zasięgu 10 m przy opóźnieniu. |
| 11 | 12751 | 96% | [Pełna misja](C11-Misja.md). Na mapach 10 i 20 zgodne wyniki z 7 procesów UE, 5 osobistych wypłat i kontrola powtórki. Pozostaje przejście przez ludzi od lobby przez założenie łupu do pierwszego trafienia w następnej misji. |
| 12 | 14499 | 11 | 10 | 57,9 | d445ceb8 |
| 13 | 12043 | 7 | 11 | 58,6 | f7be6637 |
| 14 | 13384 | 7 | 12 | 56,9 | c4bb75e0 |
| 15 | 14511 | 9 | 13 | 55,9 | 26393404 |

Przejścia z obrazem i bez renderowania na mapach 1, 4, 6 i 15 były zgodne co do przebiegu, stanu końcowego, danych uczestników i MVP. Osobno sprawdzono 75 testów danych i narzędzi oraz 29 testów automatycznych UE. W próbie z lobby w Stratos jeden gracz wykonał cel i otrzymał MVP za 490 DMG przy 510 DMG drugiego gracza. Gra odrzuciła próbę przedwczesnego zwycięstwa, powtórzenie celu i ponowną wypłatę. Zapisano jedną skrzynię gospodarza i dwie osobne nagrody gości w pamięci.

W historycznej próbie A3 dwuosobowy skład ukończył statek po czterech zgonach przy poprzednich regułach. Trzy osoby przegrały po trzech punktach kontrolnych na Stratos i po dwóch na mapie 15. Obie porażki dały jeden tytuł MVP i zero skrzyń. Na Stratos zwycięzca miał 17 903,52 DMG, dwa cele i 7,68 pkt współpracy. Najwyższe obrażenia wyniosły 23 555,76. Od A6 nie można zmienić prowadzonego pilota.

Sprawdzono także samotną grę poza lobby na statku i Stratos, jednoosobowe lobby oraz każdą z sześciu klas prowadzącą trzyosobowy skład na Stratos. Ponowne obliczenie wyników z 31 zestawów wpisów w logach potwierdziło zwycięzców z dokładnością wyniku do 0,01 pkt. W tej liczbie jest jedna kontrolowana próba wypłaty i dwie porażki. Osobno sprawdzono celowe wyjście i upływ 30 sekund po lokalnej symulacji rozłączenia. W tych dwóch próbach nie przyznano MVP ani nagród.

Odtworzenie na Windows z katalogu projektu

```powershell
.\Tools\CheckArchitecture.ps1 -Maps 1,4,6,15 -Size 3 -MobilePreview
.\Tools\CheckCoop.ps1 -Route -Size 3 -Headless -Replay -MobilePreview -Maps (1..15)
.\Tools\CheckCoop.ps1 -Life -MobilePreview
.\Tools\CheckCoop.ps1 -UI -Travel -Outcome Pay -MobilePreview
```

**Ocena** wynosi 96/100. Wspólny stan i pojedynczy krok 25/25, rozstrzygnięcie i odlot 25/25, odrębne dane uczestników 23/25, zachowanie świata przy odrodzeniu i na obu rodzajach map 23/25. Pozostałe ograniczenia dotyczą zależności wywołania symulacji od prowadzącego oraz uproszczonego sterowania lokalnymi towarzyszami. Ich stan bojowy synchronizuje się z miejscami w składzie. Automat sam nie obsługuje terminali. Punkty MVP w przejściach kontrolnych nie mierzą balansu między ludźmi.

## Punkt 2 · oddzielenie sterowania od symulacji

W trybie misji człowiek i automat wysyłają te same typy poleceń. Sterowanie z klawiatury, myszy i dotyku jest odczytywane w `FrontierInput.cpp`. Za ruch i ataki odpowiada `FrontierSimulation.cpp`. Zegar pochodzi z kroku silnika. Polecenia nie narzucają czasu, pozycji, obrażeń ani stanu zapasów. Celowanie wspomagane nadal koryguje promień pocisku, a przytrzymanie spustu pozwala strzelić ręcznie.

### Reguły dla kolejnego etapu

1. Na wątku gry producent pobiera `NextMissionCommand()`, uzupełnia rodzaj i zamiar, po czym przekazuje kopię do `SubmitMissionCommand()`. Ponowna transmisja musi zachować identyfikator strumienia i numer polecenia. Nadanie nowego numeru oznacza nowy zamiar.
2. Jeden pilot ma jeden strumień i jedno miejsce na próbkę ruchu w klatce. Powtórzone, stare, obce i niepoprawne polecenia są odrzucane. Pusta klatka nie powtarza ostrzału i zachowuje wysokość celowania. Zmiana prowadzonej postaci nadaje nowy strumień. Zwykłe odrodzenie zachowuje poprzedni numer.
3. Terminale sprawdzają odległość i stan zadania w `FrontierConsole.cpp`. Okno statusu w kooperacji blokuje polecenia gracza. Zegar uniku, przeładowanie, zdolności i ataki przeciwników działają dalej. Pauza solo zachowuje swoje działanie.
4. Sama symulacja nie odczytuje klawiszy, rozmiaru ekranu, ustawień kamery ani danych audio. Efekty opcjonalne są pomijane bez widoku. Wykrycie trafienia i uszkodzenie przeszkody nie zależą od utworzenia efektu wizualnego.
5. Testy A2 obejmowały jeden proces. C9 dodaje oddzielne klienty i serwer lokalny. Identyfikator strumienia nie potwierdza tożsamości.

### Odtwarzanie testu

Wymagana jest kompilacja Windows Development wraz z zawartością gry. Skrypt tworzy oddzielne katalogi wyników pod `Saved`. Pierwszy test wykorzystuje tymczasowy ekwipunek. W próbie bez prezentacji klient Windows tworzy gracza podczas rozruchu, po czym test usuwa go przed pierwszym krokiem misji. Każda kolejna klatka sprawdza brak kontrolera, lokalnego gracza, aktywnej kamery, modelu postaci i kanałów dźwiękowych. Tryb treningowy pozwala powtarzać odrodzenia aż do sprawdzenia ekstrakcji. Do badania przeżywalności służy osobne polecenie z opcją `-Limited`.

```powershell
.\Tools\CheckArchitecture.ps1 -Maps 1,4,6,15 -Size 3 -MobilePreview
.\Tools\CheckArchitecture.ps1 -Maps 4 -Size 3 -ForcePilot 5 -MobilePreview
.\Tools\CheckArchitecture.ps1 -Maps (1..15) -OnlyHeadless
.\Tools\CheckCoop.ps1 -Route -Size 2 -Maps 1 -Limited -Headless -Replay
```

Porównanie korzysta ze stałego kroku 30 Hz i powtarzalnej pogody w testach trasy. W zwykłej grze pogoda nadal jest losowa. Każda aktywna klatka trasy wnosi do sumy kontrolnej m.in. pozycję, kierunek, HP, amunicję, liczbę strzałów, czasy oczekiwania, położenie przeciwników i stan sojuszników. Skrypt porównuje także podsumowania tras. Weryfikuje po kolei trzy checkpointy, wejście do areny, lądowanie i odlot. To kontrola wybranych danych rozgrywki w tej samej kompilacji, bez gwarancji identycznej fizyki na różnych urządzeniach.

### Ocena punktu 2 z 26.12.2026

**96/100** to ocena techniczna lokalnego zakresu. Testy online są poza tą oceną.

| Kryterium | Punkty | Dowód |
|---|---:|---|
| Misja bez lokalnego kontrolera, obrazu i audio | 25/25 | Kampania 1–15 od lądowania do startu, po trzy etapy, walka z bossem i ewakuacja. |
| Sterowanie przez polecenia | 25/25 | Wspólna ścieżka przyjmowania zamiaru, ruchu, strzału, umiejętności, apteczek i interakcji. Motor sam wyznacza kontakt z podłożem. |
| Odporność na ponowienie | 25/25 | Odmowa podwójnego użycia, zmiany treści pod tym samym numerem, pakietu z innej sesji i spóźnionych próbek. Sprawdzono rzeczywiste HP, zapasy, licznik strzałów i rewizję profilu w pamięci. |
| Oddzielenie prezentacji i powtarzalność | 21/25 | Cztery porównania z lokalną prezentacją. Część aktorów nadal łączy stan rozgrywki z warunkowymi wywołaniami efektów i poleceniami interfejsu. |

### Przejścia kontrolne w Unreal Engine 5.9 na Windows

Wariant z trzema miejscami w drużynie, Szturmowiec i dwaj lokalni sojusznicy. Każde polecenie wysłano ponownie z tym samym numerem. Zliczone duplikaty obejmują kroki walki, polecenia terminali i ponowienia po śmierci. W kolumnie „Widok” OK oznacza identyczną sumę kontrolną oraz wszystkie pola podsumowania po niezależnym uruchomieniu z kontrolerem i prezentacją, bez powtórzeń. Kreska oznacza wyłącznie próbę bez prezentacji.

| Mapa | Klatki walki | Strzały | Odrzucone duplikaty | W tym terminale | Śmierci | Suma stanu | Widok |
|---:|---:|---:|---:|---:|---:|---|---|
| 1 | 5507 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 2 | 4868 | 666 | 4874 | 4 | 2 | 387f7c4a | - |
| 3 | 8900 | 955 | 8904 | 0 | 4 | 347e3db6 | - |
| 4 | 6268 | 782 | 6277 | 4 | 5 | 5a52bbb6 | OK |
| 5 | 6148 | 766 | 6152 | 0 | 4 | 2665b3a0 | - |
| 6 | 8415 | 97% | W 0.1.16 sprawdzono jednorazowe wypłaty, migrację starszych skrzyń i zakładanie właściwej kopii łupu. Testy obejmują pełny magazyn, błąd zapisu i ponowne dotknięcie. Pozostaje trwałe konto usługi i rozwiązywanie konfliktu rewizji między klientami. |
| 7 | 10210 | 95% | W 0.1.16 wykonano 19 584 symulacje sześciu klas i 12 pełnych tras na mapach 10 oraz 20. Mocniejszy zestaw i wydane punkty zmniejszają liczbę zgonów. Potrzebne przejścia ludzkie, pomiar całej kariery i testy wszystkich klas na granicach 9–11 i 19–21. |
| 8 | 11752 | 100/100 w UE dla 0.1.13 | Brak nowej oceny wydajności 0.1.16. [Pomiary 0.1.13](QA-0113.md) obejmowały 60/60 widoków, 3/3 stany bazy i 15/15 scen. Odświeżyć pomiary Ares, kolosów, skrzyni oraz 5v5 na 30 arenach. Bateria, temperatura i FPS telefonu poza oceną UE. |
| 9 | 10491 | 1374 | 10513 | 18 | 4 | c6f0edf2 | - |
| 10 | 17546 | 96% | [Zestawy kooperacyjne](C10-Wyposazenie.md). W 0.1.16 pełny duet i trio na 10 i 20 przegrały przy nieruchomej obronie i wygrały z unikami. Sprawdzić pozostałe składy, pociski AI oraz skraj zasięgu 10 m przy opóźnieniu. |
| 11 | 11787 | 96% | [Pełna misja](C11-Misja.md). Na mapach 10 i 20 zgodne wyniki z 7 procesów UE, 5 osobistych wypłat i kontrola powtórki. Pozostaje przejście przez ludzi od lobby przez założenie łupu do pierwszego trafienia w następnej misji. |
| 12 | 13480 | 1548 | 13536 | 48 | 8 | 738a2bcd | - |
| 13 | 11641 | 1517 | 11704 | 57 | 6 | 02b94606 | - |
| 14 | 13995 | 1733 | 14054 | 51 | 8 | 0f48e12a | - |
| 15 | 16176 | 1927 | 16259 | 74 | 9 | 9f7098a9 | OK |
| **Razem** | **157184** | **18693** | **157653** | **380** | **89** | | **4/4** |

Test trasy używa dodatkowych odrodzeń. W kolumnie śmierci jest wynik prowadzonej postaci treningowej, więc na tej podstawie nie można uznać, że zespół wygra z normalnym limitem. Wyniki map 1, 4 i 15 przed zmianami wynosiły odpowiednio 2, 4 i 9 śmierci. Na mapie 4 w nowej próbie odnotowano jedną śmierć więcej. Zmienione warunki pogodowe w teście oraz pojedynczy przebieg nie pozwalają przypisać różnicy samemu sterowaniu. To wymaga osobnego sprawdzenia w punkcie 7.

W trakcie prób wykryto zastój przy bocznym terminalu statku. Zmiana odległości dojścia nie pomogła. Wersja końcowa sprawdza widoczność przez konkretny blokujący wynik śledzenia promienia. Przywrócono pierwotny dystans i sprawdzono przejście obu terminali oraz fizycznych śluz.

### Dodatkowe kontrole

- Dodatkowe porównanie poza tabelą obejmowało Tarana na Stratos. W obu trybach uzyskano 6716 klatek, 193 strzały, 4 śmierci, sumę `860d9294` i ekstrakcję. Bez widoku odrzucono 6724 duplikaty. Sprawdza to również ścieżkę strzelby.
- Przy trzech życiach, bez treningowych odrodzeń, dwuosobowy skład na statku ukończył trzy etapy po dwóch śmierciach prowadzonej postaci. Próba objęła 5866 klatek i 5871 powtórzeń. Zastosowano 140% HP i pancerza. Dla trzech osób kontrola na każdej trasie potwierdziła 170%.
- W dawnej wersji sprawdzono dwa odrodzenia i wyczerpanie żyć. Od A6 nie można przejąć żywego sojusznika. Oddzielny test przejścia z lobby potwierdził przydział osobistych nagród i odrzucenie ponownego rozliczenia. Obrazy w testach interfejsu pochodzą z Windows w trybie podglądu mobilnego.
- Na wszystkich 15 mapach sprawdzono wykrycie i zniszczenie 515 obiektów bez warstwy wizualnej.
- Kompilacje Development gry Windows i modułu edytora. 75 testów skryptowych i 28 testów automatycznych UE. Profil testowy i katalog użytkownika są odseparowane od zapisów gracza.
- Test lokalny symuluje załogę w jednym procesie. Kontrola identyczności nie obejmuje wizualnego porównania każdej klatki ani odsłuchu nagrań. Nie uruchamiano sesji online i nie tworzono APK.

## Punkt 1 · obsługa w Windows

W głównym menu wybierz **Kooperacja** albo klawisz **L**. Nagłówek pokazuje Twojego pilota. W wariancie z SI możesz zaprosić do dwóch pilotów komputerowych. Po wejściu do pokoju nie można przełączać profili. Osobny przycisk otwiera prototyp opisany w C9.

1. Utwórz pokój, wybierz mapę i ustaw dostęp. Dla prywatnego pokoju podaj trzy cyfry PIN.
2. Wybierz własną klasę. Zaproś Mirę ze znajomych, Atlasa z gildii lub wpisz nick. Lokalny pilot SI przyjmie zaproszenie automatycznie.
3. Wybierz **Start misji**. Powtórzenie klas nie łączy wyposażenia ani postępu.
4. Klawisz **P** wyświetla status bez zatrzymywania walki. Na tym ekranie można zasymulować odłączenie i powrót. Wyjście wymaga potwierdzenia.
5. Po ostatniej śmierci użyj **Status / Wyjście**, aby wrócić do obserwacji albo zakończyć lokalną próbę z SI bez nagrody i kary.

## Reguły przyjęte do prototypu

- Wszystkie oczekujące lobby są widoczne. PIN dopuszcza zera wiodące. Indywidualne zaproszenie uprawnia do wejścia bez podawania kodu. Wyszukiwanie ignoruje wielkość liter, także polskich. Tylko gospodarz zaprasza, usuwa członków i rozpoczyna misję. Usunięty gracz może wrócić po kolejnym zaproszeniu. Po starcie skład jest zamknięty dla nowych osób.
- Trzy życia oznaczają pierwsze wejście i dwa odrodzenia. Po trzeciej śmierci wolno zmieniać cel kamery wśród żywych i połączonych sojuszników lub od razu wyjść bez kary. Wskrzeszanie i przejmowanie innego pilota pozostają wyłączone. W PvE po wyczerpaniu żyć całej drużyny następuje porażka.
- Kampania kooperacyjna obejmuje mapy 1–15. W każdym etapie na istniejących pozycjach przeciwników walczy jeden wzmocniony epicki dowódca i dwóch elitarnych strażników. Trzy kolejne komplety zabezpieczają przejścia i punkty odrodzenia. Po trzecim pozostaje dotychczasowy finał mapy. Wariant solo poza lobby zachowuje swoją trasę.
- Liczba graczy przy starcie ustala wytrzymałość przeciwników na całą misję. Dla jednego gracza HP i pancerz wynoszą 100% wartości bazowej, dla dwóch 140%, dla trzech 170%. Dotyczy to również bossów i połączonej puli wytrzymałości zwykłych wrogów na powierzchni. Dowódca etapu zachowuje dodatkowe 25% wytrzymałości. Obrażenia ataków pozostają takie same.
- Każdy uprawniony gracz otrzymuje własne pierwsze losowanie dla danej mapy i trybu. Ponowne ukończenie powtarza ten wynik. Skład drużyny nie mnoży nagród. Szanse na wyposażenie i jego rzadkość, zasady apteczek i waluty dotyczą pierwszego losowania.
- Wyjście z trwającej misji z pozostałymi życiami oznacza utratę nagrody i blokadę na 180 sekund. Wyjście z poczekalni, wyczerpanie żyć i porażka nie karzą. W trybie z SI kontrolowane rozłączenie przed ostatnią śmiercią daje 30 sekund na powrót. Zamknięcie serwera C9 nie zachowuje aktywnego świata.
- Sześć skrzyń PVP to sześć wariantów osobistej nagrody. Argus daje hełm, Citadel napierśnik, Drift buty, Torque rękawice, Stride spodnie i Relay plecak. Kolekcja jest oznaczona PVP, wyłączona z PvE i nie podnosi parametrów względem odpowiedników tej samej rzadkości. Mecze 3 na 3 i 5 na 5 działają w lokalnym prototypie C9.
- Katalog pokoi, znajomi i gildie działają w obrębie jednego uruchomienia gry. Utrata połączenia w teście jest zdarzeniem kontrolowanym. Połączenia między urządzeniami, awarie procesu, migracja gospodarza między komputerami oraz weryfikacja uprawnień online wymagają serwera.

## Wyniki lokalne z 25.12.2026

Obie kompilacje UE 5.9 dla Win64 Development zakończyły się powodzeniem. Próby uruchomiono w gotowej grze Windows z DX11 w trybie podglądu mobilnego i z osobnymi katalogami użytkownika. Nie uruchamiano serwera ani drugiego klienta. Nie powstało APK.

### Zmiana skali PvE (100%, 140%, 170%)

Test w grze sprawdza osobno początkowe HP i pancerz bossa. Na powierzchni sprawdza też pulę każdego zwykłego przeciwnika, elity i dowódcy. Regent na statku oblicza próg fazy względem nowej wytrzymałości. Liczba pilotów branych pod uwagę przy wybieraniu celu pozostaje bez zmian.

| Gracze | HP i pancerz | Boss statku, HP + pancerz | Boss Stratos, HP + pancerz | Materiały na osobę w teście skrzyni |
|---:|---:|---:|---:|---:|
| 1 | 100% | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 2 | 140% | 17 780 | 21 980 | 8 |
| 3 | 170% | 21 590 | 26 690 | 8 |

Próba nagród na mapie 1 obejmuje cztery zapasy, trzech pokonanych przeciwników i bossa. Wcześniej dawała odpowiednio 8, 12 i 16 materiałów na osobę. W osobnej próbie sam boss daje jedną sztukę. To dane dla ustalonego scenariusza, a nie stała zawartość każdej skrzyni. Sprawdzono także ponowienie odbioru oraz rozliczenie trzech osobnych profili po przejściu z lobby na Stratos.

W grze Windows powtórzono dziewięć scenariuszy z limitem trzech żyć na osobę. Automat nie używał apteczek ani uników. Każdy wariant rozegrano po jednym razie przed zmianą i po niej. Po utracie ostatniego życia pilota sterowanie przechodziło na ocalałego. Zgony w zwycięskich próbach dotyczą kolejno sterowanych pilotów. Przy porażce podano liczbę odblokowanych punktów.

| Mapa | Gracze | Klasa początkowa | Poprzednio | Po zmianie |
|---|---:|---|---|---|
| 1 | 1 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 1 | 2 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 1 | 3 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 1 | 3 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 4 | 1 | Szturmowiec | Porażka, 2/3 | Porażka, 2/3 |
| 4 | 2 | Szturmowiec | Porażka, 2/3 | Porażka, 3/3 |
| 4 | 3 | Szturmowiec | Porażka, 3/3 | Porażka, 3/3 |
| 4 | 3 | Taran | Porażka, 3/3 | Porażka, 3/3 |
| 15 | 3 | Szturmowiec | Porażka, 1/3 | Porażka, 2/3 |

Ewakuacje wzrosły z 2 do 3 na 9 prób. Na Stratos wszystkie składy wieloosobowe otworzyły komplet punktów i przegrały. Trzeba osobno sprawdzić walkę finałową z leczeniem i unikiem. Wyniki nie pozwalają oszacować szans wygranej człowieka. Test C++ przeliczył wytrzymałość dla 45 grup na wszystkich 15 mapach. Próby walki po zmianie obejmują mapy 1, 4 i 15.

### Wyniki odniesienia sprzed zmiany wytrzymałości (100%, 200%, 300%)

Każdy wiersz to pojedynczy przebieg bez apteczek i bez uniku. Jest to test reguł i diagnoza trudności. Tak mała próba nie wyznacza prawdopodobieństwa zwycięstwa człowieka. Kontroler testowy po utracie ostatniego życia prowadzi kolejnego ocalałego. Wynik zespołu nie jest wynikiem jednej klasy.

| Mapa | Liczba pilotów | Pierwsza klasa | Odblokowane punkty | Wynik |
|---|---:|---|---:|---|
| 1 | 1 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 4 | 1 | Szturmowiec | 2/3 | Porażka, bez nagród |
| 1 | 2 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 4 | 2 | Szturmowiec | 2/3 | Porażka, bez nagród |
| 1 | 3 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 4 | 3 | Szturmowiec | 3/3 | Porażka, bez nagród |
| 15 | 3 | Szturmowiec | 1/3 | Porażka, bez nagród |
| 1 | 3 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 4 | 3 | Taran | 3/3 | Porażka, bez nagród |

Dwie trzyosobowe drużyny opuściły statek. Na Stratos obie wyczerpały życia po pokonaniu trzech grup. Przy nowych mnożnikach w punkcie 7 należy porównać czas ukończenia misji i materiały na minutę dla podobnego wyposażenia, z apteczkami i bez nich.

### Przechodniość całej kampanii przed zmianą wytrzymałości

Tu włączono ponowienia po wyczerpaniu żyć, bez nagród. Zespół składał się ze Szturmowca, Medyka i Tytana. Licznik zgonów dotyczy sterowanego automatycznie pierwszego pilota. W każdym przebiegu wymagano trzech kolejnych odblokowań, wejścia na arenę, realizacji zadań, lądowania i startu statku. Zaliczenie trasy potwierdza przechodniość przy dodatkowych odrodzeniach.

| Mapa | Punkty w kolejności | Zgony pilota |
|---|---|---:|
| 1 | 1 → 2 → 3 | 92% | W 0.1.16 w osobnych procesach UE sprawdzono 2 i 3 osoby, 3 życia, brak wypłaty po klęsce, osobiste wypłaty za wygraną i mnożniki 140/170%. Lokalnie 4 → 4 → 17 → menu zachowało skład i 9 skrzyń. Do zamknięcia próby z ludźmi, granice powrotu, PIN, zaproszenia i zmiana prowadzącego w trakcie misji. |
| 2 | 1 → 2 → 3 | 4 |
| 3 | 1 → 2 → 3 | 8 |
| 4 | 1 → 2 → 3 | 7 |
| 5 | 1 → 2 → 3 | 8 |
| 6 | 1 → 2 → 3 | 97% | W 0.1.16 sprawdzono jednorazowe wypłaty, migrację starszych skrzyń i zakładanie właściwej kopii łupu. Testy obejmują pełny magazyn, błąd zapisu i ponowne dotknięcie. Pozostaje trwałe konto usługi i rozwiązywanie konfliktu rewizji między klientami. |
| 7 | 1 → 2 → 3 | 95% | W 0.1.16 wykonano 19 584 symulacje sześciu klas i 12 pełnych tras na mapach 10 oraz 20. Mocniejszy zestaw i wydane punkty zmniejszają liczbę zgonów. Potrzebne przejścia ludzkie, pomiar całej kariery i testy wszystkich klas na granicach 9–11 i 19–21. |
| 8 | 1 → 2 → 3 | 100/100 w UE dla 0.1.13 | Brak nowej oceny wydajności 0.1.16. [Pomiary 0.1.13](QA-0113.md) obejmowały 60/60 widoków, 3/3 stany bazy i 15/15 scen. Odświeżyć pomiary Ares, kolosów, skrzyni oraz 5v5 na 30 arenach. Bateria, temperatura i FPS telefonu poza oceną UE. |
| 9 | 1 → 2 → 3 | 11 |
| 10 | 1 → 2 → 3 | 96% | [Zestawy kooperacyjne](C10-Wyposazenie.md). W 0.1.16 pełny duet i trio na 10 i 20 przegrały przy nieruchomej obronie i wygrały z unikami. Sprawdzić pozostałe składy, pociski AI oraz skraj zasięgu 10 m przy opóźnieniu. |
| 11 | 1 → 2 → 3 | 96% | [Pełna misja](C11-Misja.md). Na mapach 10 i 20 zgodne wyniki z 7 procesów UE, 5 osobistych wypłat i kontrola powtórki. Pozostaje przejście przez ludzi od lobby przez założenie łupu do pierwszego trafienia w następnej misji. |
| 12 | 1 → 2 → 3 | 15 |
| 13 | 1 → 2 → 3 | 14 |
| 14 | 1 → 2 → 3 | 13 |
| 15 | 1 → 2 → 3 | 16 |

Na mapie 14 poprawiono wejście pod opadającą rampę, gdzie wysokość była mniejsza niż sylwetka przeciwnika. Na Stratos sprawdzana jest pełna kapsuła gracza przy przejęciu postaci w wąskim przejściu. Przy braku miejsca pojawia się ona w ostatnim bezpiecznym punkcie.

Łącznie pilot zginął 169 razy, w tym 68 razy na arenach bossów. Najwięcej zgonów było na mapie 10 (21). W pierwszej kolejności warto powtórzyć walki końcowe na Stratos i mapie 10 z użyciem apteczek i uników oraz sprawdzić pierwszy i drugi etap mapy 15 z wyposażeniem odpowiednim dla końca kampanii.

### Pozostałe kontrole

- Poza lobby potwierdzono przechodniość dotychczasowych tras solo na mapach 1, 4 i 14. Automat zginął kolejno 2, 2 i 5 razy.
- 75 testów projektu w Node, 27 testów automatycznych w grze UE, 41 ekranów interfejsu oraz odrębne testy podglądu lobby i HUD.
- Kontrola danych grup obejmuje 45 dowódców epickich i 90 elitarnych strażników. Sprawdzono rozmieszczenie obok stałych obiektów na 14 mapach powierzchni i na statku.
- Próba interfejsu wykorzystuje rzeczywiste pola przycisków. Obejmuje błędny kod, kod z zerami na początku, przyjęcie zaproszenia, usunięcie gościa, identyczne klasy, widok trzech modeli i przejście na Stratos.
- Oddzielna próba wymusza śmiertelne trafienia, także podczas rozłączenia. Obejmuje początek mapy, podstawiony testowy punkt odrodzenia oraz dawną regułę po trzech śmierciach, zastąpioną obserwacją w A6. W teście wypłat podstawiono trzy zaliczone etapy. Dwukrotne rozliczenie dało jedną zapisaną skrzynię i dwie osobne wypłaty w pamięci. Przy dobrowolnym wyjściu i przy końcu okna powrotu test potwierdził brak skrzyni i zapisaną blokadę 180 sekund. Upływ 30 sekund zasymulowano zegarem reguł.
- Testy wieloosobowe na prawdziwych urządzeniach, rozłączenie procesu, utrata sieci oraz przyznawanie łupu za rzeczywisty mecz PVP pozostają otwarte.

### Powtarzanie kontroli

W folderze FrontierUE te polecenia sprawdzają osobno zasady, interfejs i dostępność tras. Opcja `-Limited` oznacza normalny limit żyć. Wynik `DEFEAT` oznacza porażkę drużyny. Nie wolno go zaliczać jako ukończonej misji.

```powershell
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -PilotControls -Maps 1,4,15
.\Tools\CheckCoop.ps1 -UI -Travel -Outcome Pay -MobilePreview
.\Tools\CheckCoop.ps1 -UI -Travel -Outcome Forfeit -MobilePreview
.\Tools\CheckCoop.ps1 -UI -Travel -Outcome Timeout -MobilePreview
.\Tools\CheckCoop.ps1 -Life -MobilePreview
.\Tools\CheckCoop.ps1 -Route -Size 3 -MobilePreview
.\Tools\CheckCoop.ps1 -Route -Limited -Size 1,2,3 -Maps 1,4 -ForcePilot 1 -MobilePreview
.\Tools\CheckCoop.ps1 -Route -Limited -Size 3 -Maps 15 -ForcePilot 1 -MobilePreview
.\Tools\CheckCoop.ps1 -Route -Limited -Size 3 -Maps 1,4 -ForcePilot 5 -MobilePreview
```
