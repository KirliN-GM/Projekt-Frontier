# B7. Klasy, wyposażenie, apteczki i wsparcie

Wyniki symulacji walki na mapach 1–15. Ziarno 20261228.

## Wnioski

Przeprowadzono 90000 par solo i 6000 par w składach trzyosobowych. W każdej parze zachowano mapę, broń, pancerz, poziom, tryb celowania, rozkład przeciwników i początkowe ziarna zachowania gracza. Zwycięstwo w modelu oznacza wykonanie głównych celów i pokonanie bossa. Nie obejmuje powrotu do statku.

Medyk osiągnął 130,6 DPS, Tytan 146,4, a Szturmowiec 148,1. Średnia liczba zgonów na mapę wyniosła 0,000 u Medyka i 0,076 u Tytana.

W grupie korzystającej z apteczek wystąpiło 7131 zgonów. Przy wyłączonym użyciu tych samych zapasów wystąpiło ich 48401. W 28137 parach odnotowano mniej zgonów po włączeniu apteczek, w 21 więcej i w 61842 tyle samo. Odrodzenie wpływa na dalsze czasy odnowienia i kolejność ataków, więc pojedyncza para może mieć wynik przeciwny do średniej.

W trzech życiach ukończono 89149 z 90000 prób z apteczkami (99,05%) i 85484 prób kontrolnych (94,98%).

## Skuteczność klas solo

Liczba symulacji głównych dla każdej kombinacji klasy i mapy wynosi 1000. Kolumna „≤ 2 zgony” oznacza ukończenie w trzech życiach. W trybie solo UE pozwala ponawiać walkę z zachowaniem postępu, więc po trzecim zgonie kontynuowano do zwycięstwa albo do limitu bezpieczeństwa 40 zgonów. Czas przy bossie obejmuje walkę po odrodzeniu. DPS liczy wyłącznie zdjęty pancerz i HP na sekundę walki łącznie z przeładowaniem i unikami.

| Klasa | Zgony | Na próbę | Kontrola / próbę | Bez zgonu | ≤ 2 zgony | DPS | DPS na bossie | Boss P50 / P90 [s] |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 2704 | 0,180 | 0,855 | 91,98% | 97,56% | 164,4 | 216,2 | 81,5 / 145,7 |
| Szturmowiec | 1832 | 0,122 | 0,749 | 93,70% | 98,43% | 148,1 | 191,0 | 96,7 / 153,0 |
| Medyk | 2 | 0,000 | 0,001 | 99,99% | 100,00% | 130,6 | 166,4 | 113,9 / 165,9 |
| Technik | 1304 | 0,087 | 0,675 | 94,96% | 99,11% | 131,3 | 168,2 | 111,2 / 168,2 |
| Tytan | 1142 | 0,076 | 0,632 | 95,35% | 99,23% | 146,4 | 188,7 | 99,4 / 150,8 |
| Taran | 147 | 0,010 | 0,314 | 99,15% | 99,99% | 206,2 | 222,1 | 84,5 / 133,4 |

P50 i P90 to mediana i 90. percentyl czasu zabicia bossa w zwycięskich próbach.

## Przebieg misji solo

Każda mapa ma 6000 prób głównych. Pokazano zgony na trasie i przy bossie w liczbach bezwzględnych. Próby kontrolne są wyłączone z tej tabeli.

| Mapa | Boss | Wygrane | Bez zgonu | ≤ 2 zgony | Trasa | Boss – zgony | Czas bossa P50 / P90 [s] | Apteczki / próbę | U bossa / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1. Frontier | Regent | 6000 | 100,00% | 100,00% | 0 | 0 | 68,5 / 84,4 | 0,25 | 0,22 |
| 2. Khepri | Królowa Szczeliny | 6000 | 99,28% | 100,00% | 11 | 38 | 75,3 / 98,8 | 0,69 | 0,32 |
| 3. Nereida | Strażnik Głębin | 6000 | 99,45% | 100,00% | 8 | 30 | 81,5 / 108,2 | 0,83 | 0,39 |
| 4. Stratos | Gromowładca | 6000 | 99,68% | 100,00% | 0 | 19 | 86,7 / 111,6 | 0,66 | 0,46 |
| 5. Eden-0 | Matka Korzeni | 6000 | 99,70% | 100,00% | 1 | 18 | 91,2 / 119,8 | 0,58 | 0,36 |
| 6. Borealis | Lewiatan | 6000 | 98,08% | 99,90% | 25 | 133 | 97,6 / 128,3 | 1,07 | 0,56 |
| 7. Vulcan | Hefajstos | 6000 | 97,87% | 99,85% | 65 | 112 | 102,0 / 126,6 | 1,13 | 0,41 |
| 8. Helix | Złomiarz | 6000 | 96,87% | 99,75% | 73 | 208 | 108,7 / 141,1 | 1,34 | 0,54 |
| 9. Lumen | Grzybnia | 6000 | 94,82% | 99,08% | 225 | 296 | 113,5 / 150,9 | 1,49 | 0,43 |
| 10. Nexus | Arbiter | 6000 | 93,93% | 98,88% | 252 | 382 | 119,3 / 155,9 | 1,75 | 0,55 |
| 11. Rdzawy Azyl | Nadzorca | 6000 | 92,77% | 98,28% | 362 | 454 | 125,2 / 167,6 | 1,80 | 0,51 |
| 12. Bastion Helios | Kustosz | 6000 | 93,42% | 98,48% | 321 | 405 | 129,8 / 162,7 | 1,84 | 0,52 |
| 13. Odlewnia Ferrum | Wytapiacz | 6000 | 92,13% | 98,07% | 483 | 428 | 134,2 / 169,2 | 1,89 | 0,42 |
| 14. Nocny Pasaż | Syreniarz | 6000 | 90,60% | 97,07% | 672 | 612 | 141,8 / 188,9 | 1,96 | 0,42 |
| 15. Stacja Polarna | Strażnik Szronu | 6000 | 89,23% | 96,45% | 982 | 516 | 145,8 / 183,7 | 2,16 | 0,36 |

## Apteczki

Każda próba zaczyna się z dwiema zachowanymi małymi apteczkami oraz łupem z jednej skrzyni wylosowanym przez reguły gry. Szanse wynoszą 80% na 3–5 małych i 40% na 1–2 duże. To założony zapas testowy, niezależny dla każdej mapy. Przy HP ≤ 52% pilot używa apteczki po sprawdzeniu stanu kieszeni. Duża ma pierwszeństwo przy HP ≤ 29% lub braku małej. Symulowany czas ponownej decyzji wynosi 0,55 s. Zapas nie odnawia się po śmierci. Przy pełnym pasku i po śmierci pilot nie leczy się.

W 50306 z 90000 prób użyto co najmniej jednej apteczki. Pozostali piloci nie zeszli poniżej progu z dostępnym zapasem i czasem na reakcję. Użyto 113090 małych oraz 3562 dużych, w tym 38863 podczas walk z bossami. Odzyskano 7980221 HP, a 175069 HP przekroczyło maksimum.

| Klasa | Próby z użyciem | Małe | Duże | U bossa | Odzyskane HP / próbę | Nadmiar HP / próbę | Własna moc HP / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 65,47% | 25469 | 1079 | 6994 | 83,76 | 1,91 | 0,00 |
| Szturmowiec | 68,15% | 24477 | 866 | 7688 | 108,85 | 2,56 | 0,00 |
| Medyk | 8,26% | 1757 | 8 | 639 | 6,16 | 0,05 | 193,18 |
| Technik | 69,28% | 23648 | 744 | 7909 | 120,87 | 3,01 | 0,00 |
| Tytan | 67,26% | 22647 | 679 | 7624 | 133,74 | 3,06 | 0,00 |
| Taran | 56,95% | 15092 | 186 | 8009 | 78,63 | 1,09 | 0,00 |

## Rozwój i metody celowania

Poziom 1 to świeży profil z bronią startową, hełmem i napierśnikiem zwykłej jakości. Na poziomie 15 pilot ma broń klasy rzadkiej, sześć elementów pancerza tej samej jakości, moduły Magazine-002 i Grip-009 oraz osiem legalnie przyznanych punktów talentów. Oba profile wyposażono z katalogu gry. Każdy wariant ma 250 prób głównych na mapę i klasę oraz tyle samo kontrolnych. To porównanie dwóch stanów kariery. Nie odwzorowuje tempa zdobywania łupów w pojedynczej kampanii.

| Klasa i poziom | Broń | HP | Pancerz % | Auto DPS | Pro DPS | Auto zgony / próbę | Pro zgony / próbę | Auto celność | Pro celność |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca 1 | Horizon | 94,5 | 5,9 | 172,5 | 100,2 | 0,051 | 0,624 | 100,00% | 58,08% |
| Szturmowiec 1 | Vektor | 126,0 | 16,7 | 160,8 | 98,3 | 0,036 | 0,416 | 100,00% | 58,94% |
| Medyk 1 | Mica | 105,0 | 10,9 | 151,4 | 91,6 | 0,000 | 0,001 | 100,00% | 59,03% |
| Technik 1 | Spectra | 147,0 | 22,4 | 146,2 | 90,0 | 0,020 | 0,301 | 100,00% | 59,07% |
| Tytan 1 | Cyclone | 168,0 | 3,0 | 160,8 | 101,5 | 0,024 | 0,263 | 100,00% | 58,93% |
| Taran 1 | Breach | 155,4 | 22,4 | 178,0 | 160,8 | 0,014 | 0,025 | 100,00% | 96,38% |
| Zwiadowca 15 | Polaris | 94,5 | 19,6 | 318,2 | 184,5 | 0,000 | 0,046 | 100,00% | 57,33% |
| Szturmowiec 15 | Strix | 136,5 | 32,3 | 247,7 | 151,8 | 0,000 | 0,037 | 100,00% | 58,74% |
| Medyk 15 | Volt | 117,6 | 23,9 | 201,8 | 122,7 | 0,000 | 0,000 | 100,00% | 58,88% |
| Technik 15 | Prism | 155,4 | 38,6 | 208,1 | 129,5 | 0,000 | 0,026 | 100,00% | 58,94% |
| Tytan 15 | Rampart | 184,8 | 22,5 | 227,1 | 145,9 | 0,000 | 0,017 | 100,00% | 58,78% |
| Taran 15 | Rook | 155,4 | 38,6 | 282,1 | 249,1 | 0,000 | 0,000 | 100,00% | 95,47% |

Asysta czeka na cel w dozwolonym stożku 12° lub 6° podczas sterowania. Pro strzela w wybranym kierunku. W otwartej linii widzenia korekta w tym modelu niemal gwarantuje trafienie. Nie uwzględnia zasłonięcia lufy, zmiany wysokości ani spóźnienia użytkownika przy rzeczywistym dotyku. Taran podchodzi na ok. 4,5 m, co silnie ogranicza rozrzut i zwiększa skuteczność Pro. Dane o celności nie są pomiarem interfejsu.

| Poziom | Celowanie | Próby | ≤ 2 zgony | Kontrola ≤ 2 zgony | Zgony / próbę | Zgony kontroli / próbę | Boss P50 [s] | Zużyte apteczki |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | Auto | 22500 | 99,98% | 98,26% | 0,024 | 0,505 | 116,1 | 31430 |
| 1 | Pro | 22500 | 96,26% | 83,58% | 0,272 | 1,176 | 132,5 | 51252 |
| 15 | Auto | 22500 | 100,00% | 100,00% | 0,000 | 0,092 | 73,8 | 10232 |
| 15 | Pro | 22500 | 99,98% | 98,09% | 0,021 | 0,378 | 84,7 | 23738 |

## Wsparcie trójki

Każdy skład obejmuje wskazaną klasę, Medyka i Technika. Na każdą mapę i skład przypada 100 par. Oba warianty używają apteczek. W kontroli wyłączono tylko leczenie sojuszników i ochronę innych graczy przez drona. Osobiste moce działają nadal. Zastosowano trzy życia na osobę, powrót po 2 s, trzy grupy etapowe, mnożnik wytrzymałości ×1,70 i dodatkowo ×1,25 dla kapitanów.

| Trzecia klasa | Wygrane | Zgony | Zgony kontroli | Apteczki | Apteczki kontroli | Leczenie drużyny HP / misję | Ochrona HP / misję |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 1500 / 1500 | 0 | 3 | 38 | 1401 | 78,0 | 9,1 |
| Szturmowiec | 1500 / 1500 | 0 | 2 | 3 | 1176 | 82,7 | 9,1 |
| Tytan | 1500 / 1500 | 0 | 2 | 5 | 1034 | 89,4 | 9,7 |
| Taran | 1500 / 1500 | 0 | 0 | 10 | 579 | 61,3 | 7,1 |

Sojusznicy odzyskali średnio 77,9 HP na misję, a dron zapobiegł utracie 8,7 HP. W tych samych składach zużycie apteczek wyniosło 4190 w kontroli i 56 przy włączonym wsparciu.

| Klasa | Udziałów | DPS | Obrażenia na bossie / udział | Wykonane cele | Cele / udział | Samoleczenie HP / udział |
|---|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 1500 | 177,1 | 13554 | 3244 | 2,16 | 0,00 |
| Szturmowiec | 1500 | 148,1 | 12244 | 3244 | 2,16 | 0,00 |
| Medyk | 6000 | 134,4 | 10328 | 11824 | 1,97 | 44,98 |
| Technik | 6000 | 136,2 | 10493 | 12400 | 2,07 | 0,00 |
| Tytan | 1500 | 148,9 | 12133 | 3244 | 2,16 | 0,00 |
| Taran | 1500 | 213,4 | 12743 | 3244 | 2,16 | 0,00 |

Cele przydziela się losowo żyjącym członkom zespołu. Na mapach 2 i 3 wykonawca ostrzeliwuje urządzenie, zużywając amunicję. Pozostałe interakcje uwzględniają czas podtrzymania z kampanii, a rozwiązanie zagadki przyjęto jako skuteczne. Są to założone zachowania drużyny. Nie oceniają zdolności klasy do rozwiązywania zadań.

## Wrażliwość na zwiększoną ekspozycję

W osobnych próbach w świecie gry UE zaobserwowano większe zużycie apteczek i więcej zgonów niż sugeruje podstawowy model. Z tego powodu wykonano dodatkowy eksperyment z tym samym ziarnem i tymi samymi zapasami. Nie dopasowywano współczynników do pojedynczego wyniku bota. Wariant pokazuje wrażliwość na założenia. Rzeczywiste prawdopodobieństwo ukończenia misji pozostaje do zmierzenia.

Wariant zwiększa wskaźnik błędu zejścia z linii ataku o 18 punktów procentowych przed ograniczeniem do 55%, zmniejsza szansę uniku o połowę i zwiększa rozpiętość ruchu w poprzek pola wsparcia do 8 m. Co 6 s pilot na 1,8 s przerywa strzał i podejście do celu. W tym czasie przeciwnicy nadal atakują. W obu wariantach ekspozycji zastosowano te same ustawienia klas i broni.

| Klasa | Zgony / próbę bazowo | Zgony / próbę pod presją | Apteczki / próbę pod presją | ≤ 2 zgony pod presją | DPS pod presją | Boss P50 [s] pod presją | Mapa 15 zgony / próbę pod presją |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 0,180 | 1,737 | 4,40 | 76,28% | 133,4 | 101,6 | 4,150 |
| Szturmowiec | 0,122 | 1,294 | 4,29 | 81,27% | 121,6 | 112,7 | 3,092 |
| Medyk | 0,000 | 0,136 | 1,53 | 98,10% | 99,4 | 145,3 | 0,432 |
| Technik | 0,087 | 1,116 | 4,23 | 83,59% | 99,9 | 146,5 | 2,801 |
| Tytan | 0,076 | 0,815 | 3,89 | 88,26% | 121,6 | 118,5 | 2,108 |
| Taran | 0,010 | 0,447 | 3,69 | 94,19% | 151,8 | 117,7 | 1,192 |

| Mapa pod presją | Zgony na trasie | Zgony u bossa | ≤ 2 zgony | Kontrola ≤ 2 zgony | Boss P50 / P90 [s] | Apteczki / próbę | U bossa / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1. Frontier | 1 | 104 | 100,00% | 99,07% | 85,6 / 108,4 | 1,47 | 1,21 |
| 2. Khepri | 361 | 873 | 97,63% | 86,78% | 94,3 / 122,3 | 2,75 | 1,09 |
| 3. Nereida | 464 | 1242 | 96,22% | 79,97% | 101,1 / 134,0 | 3,16 | 1,23 |
| 4. Stratos | 75 | 886 | 98,65% | 88,70% | 107,1 / 141,4 | 2,67 | 1,59 |
| 5. Eden-0 | 108 | 807 | 98,72% | 89,25% | 113,3 / 148,5 | 2,62 | 1,43 |
| 6. Borealis | 665 | 2412 | 93,33% | 69,60% | 119,9 / 157,5 | 3,53 | 1,50 |
| 7. Vulcan | 1183 | 2015 | 92,52% | 68,07% | 125,9 / 160,3 | 3,66 | 1,15 |
| 8. Helix | 1605 | 2909 | 89,73% | 60,73% | 132,8 / 174,9 | 3,87 | 1,15 |
| 9. Lumen | 2841 | 3442 | 85,07% | 55,72% | 140,2 / 184,7 | 3,96 | 0,91 |
| 10. Nexus | 3682 | 4432 | 80,10% | 47,83% | 146,4 / 191,6 | 4,44 | 0,95 |
| 11. Rdzawy Azyl | 3955 | 4910 | 78,72% | 45,35% | 153,7 / 203,9 | 4,48 | 0,94 |
| 12. Bastion Helios | 3898 | 4677 | 78,82% | 45,18% | 159,6 / 204,1 | 4,51 | 0,90 |
| 13. Odlewnia Ferrum | 5277 | 4518 | 76,12% | 43,93% | 165,7 / 212,3 | 4,54 | 0,72 |
| 14. Nocny Pasaż | 6322 | 5739 | 71,08% | 39,02% | 173,5 / 232,0 | 4,61 | 0,68 |
| 15. Stacja Polarna | 8544 | 5231 | 67,53% | 34,93% | 178,7 / 229,9 | 4,79 | 0,50 |

Przy większej ekspozycji odnotowano 83178 zgonów w 90000 próbach solo z apteczkami, a bez ich użycia 220832. W trzech życiach ukończono 86,95% prób z apteczkami i 63,61% prób kontrolnych. Zużyto 330418 apteczek, w tym 95705 przy bossach. Liczba zgonów w trójkach wyniosła 0 z aktywnym wsparciem sojuszników i 597 w kontroli.

## Zasięg leczenia i ochrony

Medyk odzyskuje 6% maksymalnego HP na sekundę przez 8 sekund, także po wyjściu z pola. To maksymalnie 48% HP. Pole pozostaje w miejscu aktywacji i leczy sojuszników w promieniu 10 m o 3% ich maksymalnego HP na sekundę. Dron podąża za Technikiem i zmniejsza obrażenia sojuszników w promieniu 10 m o 25%. W grze przeszkody i różnica wysokości powyżej 1,45 m odcinają wsparcie. W modelu uczestnicy są na jednym poziomie bez przeszkód.

## Zakres weryfikacji

- Test UE Frontier.Data.B7 tworzy 12 karier w pamięci, zakłada sprzęt przez ToggleItem, rozwija talenty przez Train i oblicza zatwierdzone statystyki przez ApplyLoadout. Sprawdza odjęcie apteczki oraz powtórne przesłanie tej samej transakcji dla wszystkich trzech kieszeni w każdej karierze. Eksport nie zawiera danych użytkownika.
- Model C++17 czyta rozmieszczenie z ColonyRoutes.bin oraz stanowiska na statku. Korzysta z tabel gatunków i poziomów, reguł etapów, limitów jednoczesnych ataków, zużycia amunicji, trafienia w bryłę celu, absorpcji pancerza, faz bossa, obrony, leczenia i losowania apteczek. Dla sześciu dodatkowych wariantów potwierdza zgodność z archetypami.
- Krok wynosi 50 ms. Na klasę i mapę przypada 250 losowań zachowania, każde powtórzone dla dwóch metod celowania i dwóch profili. Model zakłada grupy od jednego do trzech przeciwników widocznych jednocześnie, skupianie ognia i wspólną wysokość. Symuluje reakcję, celowanie, podejście, uniki i przebywanie w zasięgu pól. Wybiera losowo sprawność pilota i zachowuje ją przy zmianie wyłącznie profilu lub metody celowania. Powtarzane warianty są zależne statystycznie.
- To symulacja starć. Nie testuje pełnego poziomu w UE, nadawania nagród, graczy online, wydajności telefonu, kolizji z otoczeniem, zadań pobocznych ani dynamiki lootu między kolejnymi misjami. Wyniki trójki są szczególnie optymistyczne przy założeniu utrzymania wspólnej linii ostrzału i obecności w polach. Nie zmieniano globalnych obrażeń ani odporności na podstawie tych danych.

## Odtworzenie

Uruchomić test UE Frontier.Data.B7 i odczytać ścieżkę z wpisu FRONTIER_B7_EXPORT. Zmienna środowiskowa B7_LOADOUTS może wskazać uzyskany Approved.csv. Domyślnie narzędzie korzysta z zapisanego eksportu Tools/B7Loadouts.csv. Po zmianie katalogu lub reguł wyposażenia trzeba ponowić eksport.

Uruchomić w katalogu projektu polecenie node Tools/B7.cjs 20261228 1000 100. Wyniki znajdują się w Saved/B7/20261228-1000-100/. Plik trials.csv zawiera 216000 wierszy udziałów graczy. Plik breakdown.csv obejmuje 2160 przekrojów według mapy, profilu, celowania, składu i wariantu kontrolnego. Pola obrażeń, czasów i zgonów są sumami. Ostatnie dwie kolumny podają percentyle czasu walki z bossem w sekundach.

Dodatkową serię z podwyższoną ekspozycją odtworzy polecenie node Tools/B7.cjs 20261228 1000 100 --exposed. Przed generowaniem porównania ustawić B7_EXPOSED na ścieżkę do metrics.json z tej dodatkowej serii.
