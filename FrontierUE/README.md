# Project Frontier w Unreal Engine 5.9

**Android · 0.1.17 · 30 grudnia 2026** · [Nick, odnowa przeciwników i próby A1–A6](Docs/QA-0117.md) · [Kolosy, zakładanie łupu i trening z SI](Docs/QA-0116.md) · [Kryteria dla 13 etapów](Docs/Kryteria-100.md) · [Przeładowanie, przydział klasowy, boty i automatyczny rozkład](Docs/QA-0115.md) · [Trudność kampanii](Docs/B7-0115.md) · [Kontynuacja, 30 aren i skrzynie](Docs/QA-0114.md) · [Kolejka PvP](Docs/PvP-kolejka.md) · [Płynność, wyposażenie i odtwarzanie misji](Docs/QA-0113.md) · [Zestawy kooperacyjne](Docs/C10-Wyposazenie.md) · [Odbudowa, uszkodzenia i B8](Docs/QA-0112.md) · [Zasady Ares](Docs/Ares-Odbudowa.md) · [Lokalne próby C13](Docs/C13-lokalnie.md) · [Celowanie, chwyt i oprawa walki](Docs/QA-0111.md) · [Tryby gry](Docs/QA-0110.md) · [Pięć misji](Docs/QA-019.md) · [Jakość połączenia C12](Docs/C12-siec.md). Instalator testowy `Builds/Android/ProjectFrontier-0.1.17.apk`. Po każdej zmianie gry wykonujemy próby w UE i przygotowujemy wersjonowaną paczkę na Androida. Gracz wykonuje próby na urządzeniu. Windows pozostaje środowiskiem edycji i testów w UE 5.9.

**PvP na Androidzie**. Wybierz regułę, dotknij formatu 1v1, 3v3 lub 5v5 i naciśnij „Graj z botami SI”. Za ukończony mecz z SI dostaniesz tylko 100 kredytów, 25 PD klasy i 2 sztuki złomu na budowę. Trening nie wydaje skrzyni i nie zmienia rankingu. „Kontynuuj” zachowuje sojuszników i losuje inną arenę. Gra z innymi ludźmi wymaga obsługi sieciowej. Obecnie osobne procesy UE i katalog C13 działają tylko na komputerze do testów. W [kooperacji lokalnej](Docs/Kontynuacja-PvE.md) możesz zmienić mapę lub powtórzyć wyprawę z zachowaniem składu.

**Co dziesiąta mapa PvE** ma na końcu kolosa. Na mapach 10 i 20 trzecia rzadkość (niebieska) to dolna granica skrzyni. Rozwiń dowolne gałęzie drzewka, aby osiągnąć pełne przebicie przy 6 i 9 wydanych punktach. Po otwarciu skrzyni dotknij „Załóż” przy wybranym przedmiocie. Zakładanie jest dobrowolne, a przedmioty automatycznie rozłożone zgodnie z ustawieniami nie są już dostępne.

**Zmiana zapisu**. Przy migracji starszego profilu do wersji 8 wszystkie sześć obiektów wraca jednorazowo do poziomu 0. Gra zachowuje klasę, XP, wyposażenie, waluty, zapasy, badania i historię nagród. Pierwsza naprawa centrali jest bezpłatna. Przed aktualizacją zachowaj poprzedni zapis, jeśli chcesz mieć możliwość powrotu do 0.1.11.

[Wydanie 0.1.8 i wyniki prób](Docs/QA-018.md) · [Otwarcie skrzyni](Docs/C11-Skrzynia.md) · [Rzadkości i 22 efekty](Docs/Loot-018.md) · [Misja kooperacyjna w UE](Docs/C11-Misja.md) · [Plan prac](Docs/Plan-kooperacji.md)

**25 grudnia 2026** · [Sześć postaci, asysta kierunkowa, przebudowa map 1–15 i wyniki testów](Docs/Roster-25.md)

**Model Tarana i walka** · [Pancerz 3D, sześć klas i testy w UE](Docs/Taran.md#model-3d) · [Bilans 6000 kampanii i nagrody](Docs/Survival-25.md)

**Klasy w Windows i UE** · [Taran, zbliżenie 3D, ruch, Wyłom i rozwój postaci](Docs/Taran.md)

**Windows i edytor UE** · [Profile HUD, reakcje na trafienia, raport z misji i wydajność](Docs/UE-Win64-Gameplay.md)

**Poprzednie wydanie Android 0.1.4** · [Ustawienia, reakcje fabularne i testy](Docs/UE-0.1.4.md)

**Otwórz `C:\UNITY GRY\Project Frontier\FrontierUE` i kliknij dwukrotnie `Frontier.cmd`.** Gra uruchamia się w oknie 1280 × 720. Najpierw zobaczysz menu główne. Nowa kariera zaczyna się Tytanem na mapie 1. Kliknij **Graj** lub naciśnij **Enter**, aby od razu zagrać. Możesz też najpierw wybrać klasę i cel wyprawy.

**Do pracy w edytorze** użyj `Edytor.cmd` lub `Frontier.uproject` w tym samym katalogu. Widok edytora pokazuje poziom `RedArsenal`. Dopiero **Play** wyświetla menu. Poziom `Lvl_TopDown` należy do osobnego projektu szablonowego.

**Etap 8** • [Klasy, doki i radio](Docs/Etap-08.md) · [Pancerze i zestawy](Docs/Buildy.md) · [1000 kampanii](Docs/Przezywalnosc.md) · [Trasy w UE](Docs/Trasy-UE.md)

**Etap 7** • [Kestrel 07, odprawy i testy w Unreal Engine](Docs/Etap-07.md)

**Etap 6** • [Baza, warsztat, bestiariusz i wydarzenia](Docs/Etap-06.md) · [Karty 16 bossów](Docs/Bossowie.png)

**Etap 5** • [Profil, ekwipunek, talenty i historia kampanii](Docs/Etap-05.md) · [28 ujęć geometrii map 2–15 na CPU](Docs/ColonySurvey.png)

**Etap 4** • [Ustawienia, konto, animacje, wyposażenie, strzelnica i patrole](Docs/Etap-04.md)

## Menu główne

Nazwa nad bohaterem otwiera ekran zmiany klasy. **Graj** pod postacią zaczyna misję solo. Nad podglądem mapy wybierz **PvE**, żeby otworzyć lobby, lub **PvP**, żeby sprawdzić tryb drużynowy. Na Androidzie dostępny jest na razie podgląd nagród PvP. Prototyp meczów działa lokalnie w procesach UE. Każdy pilot wymaga oddzielnego profilu. Do uruchomienia służy Tools/StartLocalPilot.ps1.

Obsługuj menu myszą, dotykiem albo klawiaturą. **Tab** i strzałki przenoszą zaznaczenie, **Enter** zatwierdza. W zakładkach **Backspace** lub **Esc** wraca do ekranu głównego. Na ekranie głównym te klawisze otwierają pytanie o wyjście z gry, a w pauzie wznawiają misję. W edytorze do pauzy używaj **P**, ponieważ **Esc** może zakończyć sesję Play.

| Ekran | Co możesz zrobić |
|---|---|
| Klasy (**C** na ekranie głównym) | Wskaż jedną z sześciu klas myszą, dotykiem lub klawiszami **1–6**. Kliknij **Wybierz klasę**. |
| Mapy (**M** na ekranie głównym) | Wybierz misję 1–15 i zajrzyj do **Odprawy**. Kliknij **Wybierz mapę**, a potem **Graj**. Podczas desantu i ewakuacji wybierz **Pomiń** lub wciśnij **Enter**, aby pominąć animację. |
| Profil lub Ekwipunek → Buildy | Porównuj, zapisuj i wczytuj zestawy A, B i C dla każdej klasy. Jeżeli dopiero przenosisz karierę z Unity, wykonaj import przed zapisaniem pierwszego zestawu. |
| Profil lub portret w prawym górnym rogu | Wybierz klasę i portret, obróć postać, obejrzyj sprzęt i parametry, wydaj punkty talentów. |
| Uzbrojenie lub Ekwipunek | Porównuj modele, filtruj po klasie i rzadkości, zakładaj zdobyty sprzęt. Czerwone pozycje są niedostępne dla tej klasy. |
| Ekwipunek (**I**) → Warsztat | Ulepsz broń lub pancerz, zmień osprzęt i kolor, połącz duplikaty lub odzyskaj materiały. |
| Magazyn | Sprawdź wolne miejsca, odbierz sprzęt z dostaw lub zamień go na nieużywaną rzecz albo stos materiałów. |
| Baza | Rozwijaj sześć budynków, prowadź badania sześciu klas i odpieraj ataki na Ares. |
| Bestiariusz | Porównaj statystyki gatunków na mapach, ataki bossów i liczniki spotkań. |
| Strzelnica (T) | Sprawdź obrażenia, DPS i celność na trzech tarczach. |
| Ustawienia → Konto i pomoc | Wybierz portret, ustaw nick, sprawdź wiadomości, alerty, historię zmian i lokalny formularz pomocy. |
| Ustawienia (**O** w menu lub w misji) | Wybierz język PL lub EN, tryb celowania, kamerę i jakość grafiki. Możesz włączyć licznik FPS i ustawić limit 30 lub 60 FPS. Limit działa poza edytorem i trybem pomiarowym. |
| Ustawienia → Układ i czułość HUD | Wybierz profil A, B lub C. Przesuwaj drążki i przyciski, zmieniaj ich rozmiary, czułość ruchu i celowania oraz widoczność sterowania. Kliknij **Zastosuj**. |
| Ustawienia → Bateria | Naciskaj, aby przełączyć tryb. Nad przyciskami jakości zobaczysz obowiązujące limity gry i bezczynnego menu oraz skalę grafiki 3D. |
| Ustawienia → Dźwięk | Ustaw głośność efektów, muzyki i dialogów. Wybierz głos postaci i zdecyduj, czy drużyna ma odpowiadać przez radio. |
| Ustawienia → Sterowanie | Sprawdź skróty klawiaturowe i sposób wywołania pauzy na ekranie dotykowym. |

Kłódki oznaczają niedostępne jeszcze zakładki **Gildia** i **Sklep**. **Bazę** otworzysz z menu głównego poza misją. Wartości XP i kredytów w opisach map pochodzą z kampanii Unity. Podgląd zadań pobocznych pokazuje planowane nagrody z Unity.

**Zapis lokalny** obejmuje portret, zatwierdzoną klasę, wybraną mapę i ustawienia. Gra używa pliku `Saved/SaveGames/FrontierMenu.sav`. Sprzęt należy do zapisu kariery. Nie zapisujemy położenia w trwającej misji. Zmiana klasy lub przejście skrótem **M** w trakcie misji nie zmienia domyślnego wyboru w menu.

**Pauza w misji.** Naciśnij **P** lub **Esc** albo wybierz **PAUZA**. Koło zębate **OPCJE** lub klawisz **O** otwiera ustawienia i wstrzymuje rozgrywkę. Domyślnie oba przyciski znajdują się w prawym górnym rogu. Wybierz **WZNÓW**, aby wrócić bezpośrednio do gry. Aby zmienić klasę lub cel w menu, najpierw opuść bieżącą misję. Jej niezapisany postęp przepadnie.

## Celowanie i ogień

W **Ustawieniach → Celowanie i ogień** wybierz jeden z dwóch trybów.

- **Asysta + auto** działa domyślnie. Sam obracasz postać i kamerę. Gdy skierujesz broń na widocznego przeciwnika w zasięgu, asysta koryguje kierunek strzału i otwiera ogień. W poziomie działa do 12° od osi broni. Gdy sterujesz obrotem lub pochyleniem, zakres maleje do 6°. W widoku z góry asysta dobiera wysokość strzału. Przycisk **OGIEŃ** znika.
- **Ręczne Pro** pozwala samodzielnie wybrać cel i moment strzału. Celuj drążkiem, a w widoku zza ramienia lub z oczu postaci także myszą z wciśniętym PPM. Przytrzymaj **OGIEŃ**, spację albo LPM poza przyciskami i drążkami.

W trybie Auto naciskaj **Priorytet**, aby zmienić sposób wyboru celu.

| Priorytet | Kogo wybiera postać |
|---|---|
| Zrównoważony | Preferuje bliskie cele przed sobą. Utrzymuje obecny cel, dopóki nie pojawi się wyraźnie lepszy. |
| Najbliższy | Wybiera przeciwnika w najmniejszej odległości. |
| Najmniej HP % | Wybiera przeciwnika, któremu pozostał najmniejszy procent zdrowia. |
| Najgroźniejszy | Daje pierwszeństwo przeciwnikom przygotowującym atak, uwzględnia też poziom zagrożenia. |

## Kamera i wskaźniki

**WIDOK** lub **V** przełącza kolejno widok z góry, zza ramienia i z oczu postaci. Kierunek widoku podąża za obrotem gracza. Gra zapamiętuje kamerę w ustawieniach. W bliskich ujęciach celuj w pionie drążkiem, strzałkami góra i dół lub przytrzymując PPM i poruszając myszą. Home zeruje pochylenie. Przy ścianach kamera zza ramienia zbliża się automatycznie. Czerwony krzyżyk oznacza przeszkodę tuż przed postacią lub punkt celowania poza kadrem.

Po lewej widać poziom, HP i EXP aktywnej klasy, amunicję, moc i liczbę zgonów. EXP pokazuje postęp w bieżącym poziomie. Gra rozlicza doświadczenie i nagrody po ewakuacji na mapach 1–15.

## Drążki i przyciski w misji

Domyślnie lewy drążek steruje kierunkiem i prędkością ruchu, a prawy obraca postać z kamerą. Przeciągaj je palcem albo myszą z wciśniętym LPM. **ZAMIEŃ** lub **Tab** zamienia funkcje drążków i zapisuje wybór. Po zamianie puść drążki i dotknij ich ponownie. **SKOK**, **UNIK** i **MOC** działają niezależnie od drążków. Podczas odnowienia przycisk wyświetla pozostały czas.

Otwórz **Ustawienia → Układ i czułość HUD**. Zmiany zobaczysz od razu w podglądzie.

| Zakładka | Co możesz zmienić |
|---|---|
| Położenie | Przeciągnij drążki na ich połowach ekranu i rozmieść przyciski, w tym zmianę broni, widoku, pauzę i opcje. Aby przesunąć **OGIEŃ**, najpierw wybierz **Ręczne Pro**. Czerwony krzyżyk oznacza zajęte miejsce. Po puszczeniu przycisk pozostanie w ostatnim dozwolonym miejscu. |
| Rozmiar | Dotknij wybranego elementu albo użyj strzałek. Suwak i przyciski −/+ zmieniają rozmiar co 5 punktów procentowych. Każdy z dziewięciu przycisków ma własne ustawienie 75–150%. Dla drążków zakres wynosi 75–200%. W trybie Auto gra pomija ukryty przycisk Ogień. |
| Czułość | Ustaw ruch i celowanie osobno w zakresie 50–200%. Po zamianie stron czułość podąża za funkcją drążka. |
| Widoczność | Ustaw osobno widoczność drążków i przycisków w zakresie 25–100%. |

Wybierz **ZASTOSUJ**, żeby zapisać ustawienia, albo **ANULUJ**, żeby odrzucić zmiany. Aby przywrócić cały domyślny układ, wybierz **DOMYŚLNE**, a potem **ZASTOSUJ**.

Przy dużych rozmiarach gra może odsunąć elementy, żeby ich pola dotyku się nie nakładały. Preferowane położenia pozostają w zapisie.

## Oszczędzanie energii

| Tryb | Limit gry | Menu po 4 s bezczynności | Skala sceny 3D na telefonie |
|---|---|---|---|
| Wył. | Wybrany limit | Wybrany limit | 58 / 66 / 74 / 85% |
| Auto (domyślny) | Wybrany limit | Do 30 FPS na telefonie | 58 / 66 / 74 / 85% |
| Oszczędny | Do 30 FPS | Do 20 FPS | 52 / 58 / 64 / 70% |

Wartości w ostatniej kolumnie odpowiadają kolejnym poziomom jakości od Niskiej do Ultra. Interfejs zachowuje pełną rozdzielczość. Tryb oszczędny pamięta wybrany limit i jakość. Po wyłączeniu przywraca je bez ponownej konfiguracji.

## Dźwięk i odpowiedzi drużyny

Strzałki obok tytułu na górnym pasku menu i w ustawieniach dźwięku zmieniają utwór. Lista przechodzi automatycznie do kolejnych pozycji i zapamiętuje numer ostatniej. Wszystkie dziesięć nagrań znajduje się w instalacji.

Naciśnij **O** lub wybierz **OPCJE** w misji. W sekcji **Dźwięk** przeciągnij suwaki **Efekty w grze**, **Muzyka** i **Dialogi**. Przyciski **−** i **+** zmieniają poziom o 5 punktów procentowych. Na klawiaturze wybierz suwak klawiszem **Tab** i użyj strzałek w lewo i w prawo. **Wycisz efekty** pozostawia dialogi i muzykę włączone.

Wybierz głos **Nova**, **Atlas** lub **Echo**. Przycisk **Odsłuch** odtwarza przykładową kwestię wybranej klasy, gdy głośność dialogów jest większa od zera. W misji postać od czasu do czasu komentuje m.in. przeładowanie, unik i użycie mocy. Przełącznik **Odpowiedzi drużyny** pozwala wyłączyć reakcje innych postaci, zachowując wypowiedzi własnego pilota.

Na każdej mapie wykonanie wybranego zadania uruchamia krótki meldunek od osoby związanej z misją. Po przejściu bossa do drugiej fazy gracz wzywa wsparcie zależnie od klasy. Nowe meldunki są tekstowe. Odpowiedzi mają nagrania i odpowiadające im napisy PL lub EN. Wyłącz **Odpowiedzi drużyny**, jeśli wolisz słyszeć tylko główną fabułę i własne komentarze.

## Postępy w Unreal Engine

Profil przechowuje poziom, PD, wykonane cele, zgony, pokonanych bossów, ewakuacje i zdobyte skrzynie osobno dla każdej z sześciu klas. Wspólne są kredyty. Pliki `Saved/SaveGames/FrontierCareer_A.sav` i `FrontierCareer_B.sav` zapisują naprzemiennie dwie ostatnie wersje kariery. UE wybiera najnowszy poprawny zapis. Od wersji 2 zapis zawiera też wspólny magazyn, wyposażenie klas i materiały. Format v6 utrwala mapę pochodzenia i bonusy przedmiotów. Odczyt zapisu w wersji 1 dodaje zestaw startowy bez utraty dotychczasowych wyników.

**Opcjonalny import z Unity** jest dostępny na ekranie **Profil** przed pierwszym zapisem kariery. Jeśli chcesz zachować starą postać z Unity, wykonaj import przed rozpoczęciem misji i zmianą ekwipunku. Szczegóły opisuje [instrukcja eksportera](Tools/UnityExport/README.md). Samo uruchomienie gry nie odczytuje PlayerPrefs.

Po ewakuacji gra sumuje XP za zadania, pokonanych przeciwników i bossa. Każda udana ewakuacja zapisana w karierze daje skrzynkę. Skrót B w kompilacji deweloperskiej prowadzi na trening bez nagród. Ukończone cele oraz zgony są zliczane także przy ponownych przejściach.

## Sterowanie podczas misji na komputerze

| Działanie | Klawisze |
|---|---|
| Ruch i obrót postaci z kamerą | WASD i Q/E |
| Wybór przy starcie w promieniu 6 m | 1 Zwiadowca, 2 Szturmowiec, 3 Medyk, 4 Technik, 5 Tytan |
| Strzał | W Auto postać strzela sama. W Pro użyj spacji lub LPM poza drążkami i przyciskami. |
| Przeładowanie | R przeładowuje częściowo zużyty magazynek, pusty przeładowuje się automatycznie. |
| Druga broń | W plecaku wybierz Broń II. W misji użyj X lub dotknij nazwy zapasowej broni, domyślnie poniżej amunicji. |
| Skok i unik | F i lewy Shift |
| Umiejętność klasy | C |
| Zmiana widoku | V |
| Pauza lub wznowienie | P albo Esc na głównym ekranie pauzy |
| Ustawienia w misji | O |
| Zamiana stron sterowania dotykowego | Tab |
| Aktywacja celu | Podejdź do znacznika na właściwym piętrze. Przy celu czasowym pozostań w zasięgu. |
| Ponowienie po śmierci lub powrót do menu po ewakuacji | R, Enter albo przycisk na ekranie |
| Przejście między mapami 15 i 1 | M zachowuje klasę, zeruje postęp bieżącej misji. Puść klawisz przed kolejnym przejściem. |
| Trening walki z bossem | B w wersji deweloperskiej przenosi do areny aktualnej kolonii. W tym trybie gra pomija nagrody. |
| Zamknięcie okna gry | Alt+F4 |

## Co można sprawdzić

- **Stratos** ma przy pierwszej ścianie przejście z boku. Skok pozwala pokonywać osłony o wysokości do 1,5 m. Wyższe kontenery i ściany trzeba obejść. Nad nimi nadal można strzelać.
- **Dawne zapisy** z wybraną misją 16 kierują na mapę 15. Gra zachowuje pozostałe ustawienia i postęp. Plik `RedArsenal.umap` jest potrzebny do uruchamiania kolonii. Dawny układ mapy 16 służy wyłącznie do testów deweloperskich z `?Mission=16` i `-FrontierVerify`.
- **Statek Frontier** ma pięć sekcji, cztery śluzy, 24 strażników i Regenta. Rozwiąż zadania terminali, przejdź na mostek, pokonaj bossa i wejdź na pole ewakuacji na 1,5 s.
- **Mapy 2–15** mają 137 sektorów oraz 22 dwupoziomowe kładki. [Opis generatora](Tools/ColonyBake.md) zawiera sposób weryfikacji geometrii.
- **Klasy** korzystają z animacji opartej na 19 kościach, wyposażonych modeli broni i widocznych pancerzy. Zwiadowca uruchamia kamuflaż, Szturmowiec przyspiesza i otrzymuje mniej obrażeń, Medyk stawia pole leczenia, a Technik przywołuje drona obronnego. Tytan szarżuje i zwiększa szybkostrzelność i odporność na sześć sekund. Taran używa strzelb i ciężkiego pancerza. Wyłom od razu napełnia magazynek, na sześć sekund wzmacnia obronę i zwiększa obrażenia do pięciu metrów. Aktywacja rozpoczyna odnowienie, którego zmiana klasy nie skraca. Brak pasków życia nad postaciami.

![Hangar statku Frontier](Docs/Frontier-Hangar.png)

Do dalszych prac należą m.in. porównanie zachowania AI i animacji w silniku, pozostałe zakładki menu oraz sieć. Walka korzysta ze statystyk po uwzględnieniu talentów, badań i sprzętu. Balans i trafienia wymagają porównania z Unity. Sterowanie mobilne i kompilacja na Androida czekają na próby na urządzeniu.

## Katalog projektu

Katalog `FrontierUE` leży obok projektu Unity w `C:\UNITY GRY\Project Frontier\Project Frontier`. Gra korzysta z zasobów we własnym katalogu `Content`. Narzędzia eksportu i porównania danych odczytują sąsiedni katalog `Project Frontier/Assets`.

Projekt na Windows wymaga edytora UE 5.9. Plik `Binaries/Win64/UnrealEditor.modules` wskazuje aktywny moduł edytora. Wersja do przeniesienia zawiera wcześniejszy podgląd w `Saved/Preview`. Silnik odtworzy pamięć podręczną przy pierwszym uruchomieniu. Przy kolejnych aktualizacjach zachowaj własny katalog `Saved/SaveGames`.

W folderze `Docs` znajdziesz plan migracji z 22 grudnia i zrzuty bezpośrednio z gry. Stan opisany w planie pochodzi sprzed prac nad menu. W `MaterialyUE` są też starsze modele GLB, dane oświetlenia i skrypty używane przy tworzeniu prototypów. To archiwum robocze. Narzędzia do bieżącej wersji projektu są w `Tools`.

## Kompilacja i testy

Po kompilacji uruchom `./Tools/CheckSticks.ps1` i `./Tools/CheckSticks.ps1 -Map MapOne`. Testy podają pozycje dwóch palców i myszy do tego samego kodu wejścia, który obsługuje gracza. Osobny test `Frontier.Data.TwinSticks` sprawdza pięć rozdzielczości. Potrzebny jest dodatkowy test na prawdziwym ekranie dotykowym.

Po kompilacji uruchom `./Tools/CheckMenu.ps1`. Test korzysta z osobnego zapisu `FrontierMenuTest`, sprawdza przyciski menu, zmianę ustawień, blokadę niedostępnej misji, start gry, pauzę i wznowienie. Wymaga karty graficznej i tworzy zrzuty w `Saved/Screenshots/WindowsEditor`.


1. Po pobraniu źródeł z Git lub zmianie kodu C++ zamknij grę i edytor projektu. W katalogu FrontierUE uruchom w PowerShell `./Tools/Build.ps1`. Konfiguracja robocza Win64 Development Editor korzysta z UE 5.9, Visual Studio Community, MSVC 14.52 i Windows SDK 10.0.28000.0. Katalog domyślny silnika to `%USERPROFILE%\Epic Games\UE_5.9`. W razie innej lokalizacji dodaj do skryptu parametr `-UnrealRoot` ze ścieżką instalacji. Dziennik znajduje się w `Saved/FrontierBuild.log`.
2. Uruchom `./Tools/CheckNative.ps1` po kompilacji. Skrypt testuje moduł gry bez grafiki w procesach UnrealEditor-Cmd. Obejmuje zapis ustawień w osobnym slocie, wczytanie danych, model Komendanta, strzelanie, obrażenia, przeładowanie, aktywację umiejętności i przejście na statek przy trzymaniu M. Opcja `-DataOnly` ogranicza test do grupy `Frontier.Data` obejmującej też import i magazyn. Przełącznik `-FrontierVerify` omija menu na potrzeby tych prób. Dzienniki trafiają do `Saved/QA-*.log`.
3. Uruchom `./Tools/MapOneStage.ps1`, aby odczytać geometrię statku w oddzielnym procesie UE. Parametr `-Rebuild` odtwarza dane źródłowe i przebudowuje poziom w Saved/StageOne. Po sprawdzeniu należy przenieść razem MapOne.umap oraz katalog Frontier/MapOne.
4. Sprawdź menu w oknie gry. Wybierz portret, zmień klasę, uruchom mapę 1 i włącz pauzę. Wznów grę, wróć do menu i uruchom mapę 15. Po ponownym otwarciu gry porównaj zapamiętane wybory i ustawienia.

### Podgląd bez SDK

`Graj-Tytanem.cmd` to wcześniejszy podgląd ruchu w Blueprintach. Przygotowuje go `./Tools/Preview.ps1 -PrepareOnly`. Działa tylko na mapie 16 z Tytanem, bez walki i misji. Pliki w `Saved/Preview` są tymczasowe.

## Odtwarzanie i testy

- `./Tools/Check.ps1` porównuje dane z Unity, uruchamia testy Node i sprawdza 37 warunków ruchu i walki z bossem przez MSVC w C++17 i C++20. UnrealEditor-Cmd weryfikuje rozmieszczenie obiektów, kolizje, materiały i miejsce startu. Na osobnej kopii podglądu w Saved/PreviewQA mierzy ruch, obrót, pracę nóg, kamerę, skok i lądowanie w dwóch przebiegach gry po 150 klatek. Opcja `-SkipPilot` pomija część z postacią. Test nie kompiluje modułu Frontier.
- `node Tools/MigrateData.cjs` eksportuje do Campaign.json dane 16 map, 154 sektorów, 6 klas, 53 definicji broni, 124 modułów, 63 przedmiotów użytkowych i 26 gatunków. Nie wszystkie bronie występują w aktualnej puli grywalnej. Dane obejmują 142 wpisy ataków oraz reguły nagród.
- `node Tools/Arsenal.cjs` tworzy Arsenal.json z opisem poziomu i sprawdza drogi przejścia. Po zmianie geometrii trzeba ponownie zbudować mapę.
- `node Tools/MediaInventory.cjs` buduje Media.json z identyfikatorami, ścieżkami i sumami kontrolnymi. Dodanie `--check` do każdego z tych trzech poleceń sprawdza zgodność bez zapisu.
- `node Tools/Pilots.cjs` zapisuje 525 elementów sześciu zestawów startowych, punkty obrotu oraz wyloty luf w Pilots.json. `Tools/BakePilots.py` generuje siatki i Blueprinty. Model Tarana powstaje w UE podczas gry z geometrii opisanej w `FrontierAvatarBreacher.h`. Przy przebudowie użyj osobnego projektu roboczego z włączonym GeometryScripting, Campaign.json i Pilots.json w Content/FrontierData oraz pustymi katalogami Pilots i Playtest w Content/Frontier. Gotowy podgląd nie wymaga tego dodatku.
- `node Tools/Meshes.cjs` i `node Tools/Meshes.cjs --rigged` tworzą pliki wymiany GLB w Saved/Meshes. Po imporcie tekstur wykonaj w UE kolejno `Tools/ImportMeshes.py` i `Tools/ImportRigged.py`. W Originals są cztery oryginalne postacie i pięć broni. W Skinned są cztery postacie z 19 kośćmi każda i zestawami fizyki. UE przy imporcie usunął ze statycznego modelu Recon 1270 trójkątów o zerowej powierzchni. W etapie 5 wszystkie klasy korzystają z animacji proceduralnej. Tytan używa własnej geometrii na wspólnym szkielecie. Sprawdź katalog broni przez `node Tools/FrontierRig.cjs --check`.
- Przy zmianie oświetlenia uruchom `node Tools/ArsenalLight.cjs`. W czystym projekcie tymczasowym w `Saved/LightStage1` umieść Arsenal.json w Content/FrontierData oraz DuneMetalWear i DuneSandField w Content/Frontier/Textures. Uruchom tam `BakeMap.py`, potem `LightMap.py`, następnie `VerifyMap.py`. Przenieś zweryfikowane Surfaces i RedArsenal.umap do projektu. Zwykła przebudowa mapy używa istniejących materiałów.
- Po kompilacji modułu import można powtórzyć poleceniami poniżej z poziomu FrontierUE. Przy zmianie katalogu instalacji popraw pierwszą linię. Przebudowa nadpisuje wygenerowaną mapę, także ręczne zmiany w jej obrębie. Przed przebudową zatwierdź własne zmiany w Git.

```powershell
$editor = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$project = (Resolve-Path .\Frontier.uproject).Path
& $editor $project -run=pythonscript "-script=$PWD\Tools\MediaImport.py" -unattended -nullrhi -NoSound -NoP4
& $editor $project -run=pythonscript "-script=$PWD\Tools\BakeMap.py" -unattended -nullrhi -NoSound -NoP4 -FrontierRebuild
& $editor $project -run=pythonscript "-script=$PWD\Tools\VerifyMap.py" -unattended -nullrhi -NoSound -NoP4
```

Przeliczenie osi z Unity na UE to (z, x, y) × 100 cm. Dla skal podstawowych brył o boku lub średnicy 1 m stosujemy kolejność (głębokość, szerokość, wysokość). Obiekty hull pozostają niewidoczne i blokują ruch. Mapę zapisujemy w Content/Maps, dźwięki, tekstury i materiały w Content/Frontier, a dane źródłowe w Content/FrontierData. Foldery Saved, Intermediate i Binaries są lokalne i pomijane przez Git.
