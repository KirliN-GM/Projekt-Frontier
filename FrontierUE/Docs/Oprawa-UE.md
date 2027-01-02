# Project Frontier · Oprawa wizualna

## Stan wdrożenia

Zmiany obejmują kod renderowania i animacji, geometrię generowaną przez grę, nowe ilustracje menu i generator materiałów. Współdzielone materiały dodają kolejną warstwę do istniejących modeli, tekstur i właściwości powierzchni. Projekt nadal korzysta z części poprzednich zasobów. Osiągnięcie jakości referencyjnej wymaga porównania identycznych ujęć na urządzeniu po kompilacji i przygotowaniu zasobów. Ten etap nie obejmował uruchomienia silnika.

## Co da się odczytać z odniesienia

[Materiał wskazany przez autora projektu](https://www.youtube.com/watch?v=tRpn6YMcnZI) trwa 15 godzin, 5 minut i 7 sekund. Do analizy były dostępne 132 podglądy o wymiarach 160 × 90 pikseli rozmieszczone na osi nagrania. Odtwarzacz zatrzymywał się na buforowaniu. Próbki pozwalają ocenić kompozycję, barwy i większe plamy światła. Nie wystarczą do pomiaru ostrości tekstur, jakości deformacji skóry, czasu przejść między animacjami ani płynności ruchu. Podane przedziały łączą wybrane punkty obserwacji. Nie oznaczają ciągłego odtworzenia.

| Przykładowy czas | Widoczna cecha | Wniosek dla Frontier |
| --- | --- | --- |
| [00:05:28](https://www.youtube.com/watch?v=tRpn6YMcnZI&t=328s) – 00:48:36 | Grafitowe zabudowania na kilku planach. Błękitne i zielone akcenty wyznaczają kierunek. | Zachować kontrast sylwetki na tle wnętrza. Grupować źródła światła przy przejściach. |
| 01:23 – 01:53 (godziny i minuty) | Ochrowa skała, szczeliny, roślinność i rdza. Boczny blask na kratach. | Różnicować skałę, powłokę metalu i teren wokół osłon. |
| [02:03:32](https://www.youtube.com/watch?v=tRpn6YMcnZI&t=7412s) – 02:52:12 | Jasny wylot jaskini, wilgotna nawierzchnia, cieplejsze wnętrza. | Ograniczyć przepalenia i różnicować chropowatość niezależnie od barwy. |
| 03:12:50 – 03:44:59 | Turkusowa woda, rdza, cień na pierwszym planie, mleczne tło. | Oddzielać głębię mgłą i kolorystyką. Wodę i roślinność ocenić osobno w ruchu. |
| 04:10:53 – 04:22:58 | Grafit, jasna ceramika i lokalne barwne odbicia. | Rozdzielić materiał tkaniny, osłon i optyki. Zachować kolor oznaczeń. |
| 05:35:31 – 06:02:07 | Postacie na tle złotego pyłu. Ciepłe punkty w wysokiej chłodnej hali. | Inaczej oświetlać pustynię i korytarze. Utrzymać paletę misji na całej trasie. |
| 06:23:12 – 07:16:31 | Iskry we mgle, szare płyty z ciemnymi fugami, wyjście na słońce. | Wprowadzić kierunek szczotkowania, fugi i lokalne błyski. Sprawdzić ekspozycję przy zmianie kamery. |
| [07:42:48](https://www.youtube.com/watch?v=tRpn6YMcnZI&t=27768s) – 08:19:30 | Długie cienie, warstwy piaskowca, pomarańczowy pył i zgaszona zieleń. | Rozdzielić ziarno skał od kształtu terenu. Dodać detale przy ziemi bez zwężania przejść. |
| 08:35:46 – 09:11:45 | Bursztyn obok turkusu. Sylwetki na zimnym, mglistym tle. | Chronić rozpoznawalność klas i drużyn w ciemnych miejscach. |
| 09:28:29 – 10:24:09 | Przerywane odbicia pionowych lamp na płytach, zanik filarów z odległością. | Wiązać światło z istniejącymi oprawami i rozkładać je wzdłuż trasy. |
| 11:03:43 – 11:59:07 | Jasne smugi na stali oraz kilka planów dymu i ognia. | Sprawdzić błysk, łuski, chmurę i podłoże. Unikać zasłaniania celu. |
| 12:07:02 – 12:46:36 | Odbicia białych pionów w podłodze, jasne niebo i barwny blask obok postaci. | Ocenić czy pancerz reaguje na zmieniające się oświetlenie, a wizjer pozostaje czytelny. |
| 13:02:26 – 13:18:16 | Granatowe cienie i rozgrzane czerwone tło. | Nie nakładać jednej barwy na całą scenę. Osobno kontrolować cienie i światła. |
| 13:42:00 – 14:21:35 | Wąskie pasma lamp, gęste kraty i sygnały obrażeń na obrzeżach ekranu. | Chronić sygnały walki i jasność środka ekranu. Sprawdzić migotanie cienkich elementów. |
| [14:57:12](https://www.youtube.com/watch?v=tRpn6YMcnZI&t=53832s) – 15:05:07 | Punkty przy ziemi, ciepła kontra i jasna mgła, następnie plansza końcowa. | Porównać bliski detal i daleką sylwetkę przy tym samym ustawieniu kamery. |

## Zmiany w grze

- W menu pojawiły się hangar i cztery ujęcia trybów gry. Kadrowanie oddziela ilustracje od napisów i przycisków. Wskaźniki życia i doświadczenia zachowują dotychczasowe wartości.
- Na 20 grywalnych trasach kampanii zmieniono oświetlenie, szczegóły osłon i podłoża. Kod uwzględnia statek oraz 19 kolonii. Mapa 16 jest sceną testową. Areny korzystają ze wspólnego doboru powierzchni. Światła wybierane są z istniejących świecących powierzchni, z pominięciem chowanych stropów.
- Wszystkie 89 projektów broni dostało detale mechaniczne. Magazynek i elementy obrotowe utrzymują układ tekstury przy rozdzieleniu siatki. Wysokie ustawienia na Androidzie włączają też pełny wariant efektów wystrzału, dymu i łusek.
- U sześciu klas ruch barku, łokcia, hełmu i osłon pasa wynika m.in. z oddechu, odrzutu, przeładowania oraz lądowania. Wrażenie ciężaru broni zależy od klasy i długości lufy. Dłonie nadal prowadzi dotychczasowy układ celowania.
- U 27 stworzeń i 21 maszyn do istniejących szkieletów dołączono ruchome płyty, żebra i wirniki chłodzące. Dla statku zachowano kolor farby w 18 wariantach kadłuba. Światła sygnalizacyjne mają oddzielne materiały.
- Sześć okresowych tekstur 2048 × 2048 zawiera informację o kierunku nierówności, jasności i zużyciu. Obejmują metal szczotkowany, tkaninę, łupek, chitynę, płyty pokładu i lód. Dwadzieścia materiałów łączy te dane z kolorystyką i emisją oryginalnych powierzchni.
- Nowe profile rozpoczynają grę z ustawieniem **Ultra**, skalą sceny 100% i wyłączoną rozdzielczością adaptacyjną. Istniejące profile zachowują swój wybór. Przy ocenie użyć Ultra, wyłączyć oszczędzanie energii i skalowanie adaptacyjne, a następnie ponownie wczytać poziom. Część geometrii i lamp powstaje przy jego budowaniu.

## Przygotowanie zasobów w jednym folderze FrontierUE

1. Na Windowsie po synchronizacji gałęzi skompilować moduł poleceniem `Tools\Build.ps1`. Samo budowanie modułu nie uruchamia gry i nie przygotowuje nowych pakietów.
2. Przy pierwszym świadomym uruchomieniu gry przez `Frontier.cmd` lub przed nowym przygotowaniem treści Androida skrypt `Tools\BuildRelief.ps1` sprawdza pakiety. Jeżeli ich brakuje, uruchamia proces `UnrealEditor-Cmd.exe` z wtyczką Python i wyłączonym renderowaniem. Bezpośrednie otwarcie pliku projektu omija ten krok. Opcje ograniczające usługi online nie gwarantują izolacji sieciowej.
3. Generator C++ zapisuje pliki robocze do `Saved/Relief`. Skrypt `Tools/Relief.py` tworzy 6 tekstur i 20 materiałów w `Content/Frontier/Surfaces/Relief`. Oryginały pozostają nienaruszone. Katalog wynikowy jest objęty pakowaniem. W repozytorium znajdują się źródła generatora. Pakiety wymagają przygotowania na komputerze z UE.
4. `Tools\BuildRelief.ps1 -VerifyOnly` wyłącznie sprawdza obecność plików. `Frontier.cmd -check` zachowuje dotychczasową kontrolę projektu. Użycie starszej kompilacji bez generatora może pozostawić dawne powierzchnie w podglądzie. Nowe pakowanie Androida wymaga kompletu plików.
5. Przy pierwszym teście z renderowaniem sprawdzić log pod kątem błędów materiałów i uruchomić `Frontier.Art.SurfacePackages` oraz `Frontier.Data.ArmContact`. Oba testy wchodzą do zestawu `Tools/CheckWindows.ps1 -PilotControls` w wersji Development. Sprawdzić też paczkę na urządzeniu docelowym.

## Wyniki kontroli poza silnikiem

| Zakres | Wynik |
| --- | --- |
| Mapy i kolizje | 174 osłony, 1638 próbek terenu i 20 tras. Warstwa Habitat na wysokich ustawieniach ma 509 636 trójkątów łącznie, wcześniej 279 486. |
| Światła kolonii | 1494 lokalizacje w 197 z 197 sektorów. Na Khepri 54, na każdej z pozostałych 18 map po 80. Najmniejszy odstęp 510,8 cm. To liczba na wszystkich mapach łącznie. |
| Broń | 1068 wariantów, 3456 siatek bez odłączonych grup, 36 wylotów, 48 trajektorii. Katalog wysokiej jakości ma 1 827 956 trójkątów łącznie. |
| Ruch | 156 168 póz i 8 częstotliwości aktualizacji. Dodatkowe 2448 prób z lokalnym odpowiednikiem matematyki UE kontrolowało nadgarstki. |
| Przeciwnicy | 48 szkieletów, 346 ruchomych dodatków, 692 połączenia w dwóch poziomach szczegółowości, 2448 próbek póz. |
| Powierzchnie | 25 165 824 piksele i 24 588 porównań brzegów. Test zastępczy importu sprawdził ścieżki 16 materiałów bazowych oraz odmowę nadpisania obcego pakietu. Wersje 100 wyrażeń przetłumaczone na GLSL ES skompilowały się w Mesa. |
| Eskorta | 22 przejazdy i 360 006 próbek kontaktu kół z gruntem. |

## Pozostałe warunki odbioru

W silniku trzeba ocenić stronę wizualną i kompilację shaderów dla Windows oraz Androida. Na statku sprawdzić metal i lampy, na Khepri koła oraz cienie, na Borealis lód, na Lumen kryształy, na Nexusie oświetlenie końca trasy. Porównać ujęcia Top, TPP i FPS dla jednej broni przy obrocie i przeładowaniu, zbadać drgania tekstur, chowanie stropów, przenikanie rąk i działanie ekranów wyboru. Na telefonie sprawdzić stabilność wczytywania, poprawność kolorów i braki zasobów. Nie ma jeszcze wyników z tych prób ani oceny porównawczej pełnego nagrania.
