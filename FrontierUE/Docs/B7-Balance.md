# B7. Klasy, wyposażenie, apteczki i wsparcie

Wyniki symulacji walki na mapach 1–15. Ziarno 20261227.

## Wnioski

Przeprowadzono 90000 par solo i 6000 par w składach trzyosobowych. W każdej parze zachowano mapę, broń, pancerz, poziom, tryb celowania, rozkład przeciwników i początkowe ziarna zachowania gracza. Zwycięstwo w modelu oznacza wykonanie głównych celów i pokonanie bossa. Nie obejmuje powrotu do statku.

Medyk osiągnął 130,6 DPS, Tytan 146,4, a Szturmowiec 148,1. Średnia liczba zgonów na mapę wyniosła 0,001 u Medyka i 0,073 u Tytana.

W grupie korzystającej z apteczek wystąpiło 6867 zgonów. Przy wyłączonym użyciu tych samych zapasów wystąpiło ich 48689. W 28397 parach odnotowano mniej zgonów po włączeniu apteczek, w 22 więcej i w 61581 tyle samo. Odrodzenie wpływa na dalsze czasy odnowienia i kolejność ataków, więc pojedyncza para może mieć wynik przeciwny do średniej.

W trzech życiach ukończono 89125 z 90000 prób z apteczkami (99,03%) i 85447 prób kontrolnych (94,94%).

## Skuteczność klas solo

Liczba symulacji głównych dla każdej kombinacji klasy i mapy wynosi 1000. Kolumna „≤ 2 zgony” oznacza ukończenie w trzech życiach. W trybie solo UE pozwala ponawiać walkę z zachowaniem postępu, więc po trzecim zgonie kontynuowano do zwycięstwa albo do limitu bezpieczeństwa 40 zgonów. Czas przy bossie obejmuje walkę po odrodzeniu. DPS liczy wyłącznie zdjęty pancerz i HP na sekundę walki łącznie z przeładowaniem i unikami.

| Klasa | Zgony | Na próbę | Kontrola / próbę | Bez zgonu | ≤ 2 zgony | DPS | DPS na bossie | Boss P50 / P90 [s] |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 2614 | 0,174 | 0,844 | 92,19% | 97,51% | 164,5 | 216,3 | 81,7 / 145,4 |
| Szturmowiec | 1770 | 0,118 | 0,756 | 93,86% | 98,41% | 148,1 | 190,9 | 96,7 / 153,0 |
| Medyk | 15 | 0,001 | 0,018 | 99,92% | 99,99% | 130,6 | 166,4 | 114,0 / 166,0 |
| Technik | 1251 | 0,083 | 0,679 | 95,09% | 99,04% | 131,3 | 168,2 | 111,5 / 168,4 |
| Tytan | 1099 | 0,073 | 0,634 | 95,60% | 99,21% | 146,4 | 188,7 | 99,4 / 151,0 |
| Taran | 118 | 0,008 | 0,316 | 99,27% | 100,00% | 206,3 | 222,2 | 84,4 / 133,4 |

P50 i P90 to mediana i 90. percentyl czasu zabicia bossa w zwycięskich próbach.

## Przebieg misji solo

Każda mapa ma 6000 prób głównych. Pokazano zgony na trasie i przy bossie w liczbach bezwzględnych. Próby kontrolne są wyłączone z tej tabeli.

| Mapa | Boss | Wygrane | Bez zgonu | ≤ 2 zgony | Trasa | Boss – zgony | Czas bossa P50 / P90 [s] | Apteczki / próbę | U bossa / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1. Frontier | Regent | 6000 | 100,00% | 100,00% | 0 | 0 | 68,5 / 84,2 | 0,24 | 0,21 |
| 2. Khepri | Królowa Szczeliny | 6000 | 99,50% | 100,00% | 8 | 27 | 75,2 / 98,9 | 0,73 | 0,33 |
| 3. Nereida | Strażnik Głębin | 6000 | 99,03% | 99,98% | 18 | 53 | 81,7 / 108,0 | 0,84 | 0,39 |
| 4. Stratos | Gromowładca | 6000 | 99,55% | 100,00% | 2 | 30 | 86,8 / 112,0 | 0,67 | 0,46 |
| 5. Eden-0 | Matka Korzeni | 6000 | 99,78% | 100,00% | 4 | 12 | 91,0 / 119,0 | 0,63 | 0,39 |
| 6. Borealis | Lewiatan | 6000 | 98,48% | 99,97% | 27 | 101 | 97,6 / 128,6 | 1,08 | 0,57 |
| 7. Vulcan | Hefajstos | 6000 | 98,03% | 99,83% | 60 | 107 | 101,8 / 126,7 | 1,14 | 0,43 |
| 8. Helix | Złomiarz | 6000 | 96,88% | 99,70% | 71 | 203 | 108,8 / 140,7 | 1,34 | 0,53 |
| 9. Lumen | Grzybnia | 6000 | 95,03% | 98,93% | 219 | 302 | 113,3 / 150,6 | 1,51 | 0,43 |
| 10. Nexus | Arbiter | 6000 | 93,20% | 98,67% | 296 | 440 | 119,3 / 155,6 | 1,78 | 0,56 |
| 11. Rdzawy Azyl | Nadzorca | 6000 | 93,00% | 98,37% | 347 | 443 | 125,2 / 167,0 | 1,85 | 0,51 |
| 12. Bastion Helios | Kustosz | 6000 | 93,48% | 98,45% | 326 | 400 | 129,8 / 162,8 | 1,86 | 0,51 |
| 13. Odlewnia Ferrum | Wytapiacz | 6000 | 92,68% | 98,05% | 458 | 377 | 134,2 / 169,5 | 1,97 | 0,44 |
| 14. Nocny Pasaż | Syreniarz | 6000 | 91,60% | 97,15% | 593 | 521 | 141,9 / 189,6 | 2,08 | 0,47 |
| 15. Stacja Polarna | Strażnik Szronu | 6000 | 89,57% | 96,32% | 908 | 514 | 145,6 / 183,9 | 2,22 | 0,37 |

## Apteczki

Każda próba zaczyna się z dwiema zachowanymi małymi apteczkami oraz łupem z jednej skrzyni wylosowanym przez reguły gry. Szanse wynoszą 80% na 3–5 małych i 40% na 1–2 duże. To założony zapas testowy, niezależny dla każdej mapy. Przy HP ≤ 52% pilot używa apteczki po sprawdzeniu stanu kieszeni. Duża ma pierwszeństwo przy HP ≤ 29% lub braku małej. Symulowany czas ponownej decyzji wynosi 0,55 s. Zapas nie odnawia się po śmierci. Przy pełnym pasku i po śmierci pilot nie leczy się.

W 51282 z 90000 prób użyto co najmniej jednej apteczki. Pozostali piloci nie zeszli poniżej progu z dostępnym zapasem i czasem na reakcję. Użyto 116100 małych oraz 3542 dużych, w tym 39718 podczas walk z bossami. Odzyskano 8159639 HP, a 175803 HP przekroczyło maksimum.

| Klasa | Próby z użyciem | Małe | Duże | U bossa | Odzyskane HP / próbę | Nadmiar HP / próbę | Własna moc HP / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 65,75% | 25656 | 1025 | 7012 | 84,17 | 1,81 | 0,00 |
| Szturmowiec | 68,02% | 24812 | 863 | 7680 | 110,26 | 2,57 | 0,00 |
| Medyk | 13,37% | 3498 | 53 | 1177 | 12,42 | 0,17 | 185,85 |
| Technik | 69,61% | 23986 | 720 | 8053 | 122,43 | 2,95 | 0,00 |
| Tytan | 67,70% | 22866 | 687 | 7715 | 135,04 | 3,11 | 0,00 |
| Taran | 57,43% | 15282 | 194 | 8081 | 79,66 | 1,11 | 0,00 |

## Rozwój i metody celowania

Poziom 1 to świeży profil z bronią startową, hełmem i napierśnikiem zwykłej jakości. Na poziomie 15 pilot ma broń klasy rzadkiej, sześć elementów pancerza tej samej jakości, moduły Magazine-002 i Grip-009 oraz osiem legalnie przyznanych punktów talentów. Oba profile wyposażono z katalogu gry. Każdy wariant ma 250 prób głównych na mapę i klasę oraz tyle samo kontrolnych. To porównanie dwóch stanów kariery. Nie odwzorowuje tempa zdobywania łupów w pojedynczej kampanii.

| Klasa i poziom | Broń | HP | Pancerz % | Auto DPS | Pro DPS | Auto zgony / próbę | Pro zgony / próbę | Auto celność | Pro celność |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca 1 | Horizon | 94,5 | 5,9 | 172,5 | 100,4 | 0,047 | 0,609 | 100,00% | 58,16% |
| Szturmowiec 1 | Vektor | 126,0 | 16,7 | 160,8 | 98,3 | 0,031 | 0,410 | 100,00% | 58,96% |
| Medyk 1 | Mica | 105,0 | 10,9 | 151,4 | 91,6 | 0,000 | 0,004 | 100,00% | 59,03% |
| Technik 1 | Spectra | 147,0 | 22,4 | 146,2 | 90,0 | 0,018 | 0,293 | 100,00% | 59,07% |
| Tytan 1 | Cyclone | 168,0 | 3,0 | 160,8 | 101,5 | 0,019 | 0,259 | 100,00% | 58,92% |
| Taran 1 | Breach | 155,4 | 22,4 | 177,9 | 161,0 | 0,009 | 0,023 | 100,00% | 96,42% |
| Zwiadowca 15 | Polaris | 94,5 | 19,6 | 318,3 | 184,8 | 0,000 | 0,042 | 100,00% | 57,44% |
| Szturmowiec 15 | Strix | 136,5 | 32,3 | 247,7 | 151,8 | 0,000 | 0,031 | 100,00% | 58,74% |
| Medyk 15 | Volt | 117,6 | 23,9 | 201,8 | 122,7 | 0,000 | 0,000 | 100,00% | 58,90% |
| Technik 15 | Prism | 155,4 | 38,6 | 208,1 | 129,6 | 0,000 | 0,023 | 100,00% | 58,94% |
| Tytan 15 | Rampart | 184,8 | 22,5 | 227,2 | 145,9 | 0,000 | 0,015 | 100,00% | 58,77% |
| Taran 15 | Rook | 155,4 | 38,6 | 281,9 | 249,0 | 0,000 | 0,000 | 100,00% | 95,48% |

Asysta czeka na cel w dozwolonym stożku 12° lub 6° podczas sterowania. Pro strzela w wybranym kierunku. W otwartej linii widzenia korekta w tym modelu niemal gwarantuje trafienie. Nie uwzględnia zasłonięcia lufy, zmiany wysokości ani spóźnienia użytkownika przy rzeczywistym dotyku. Taran podchodzi na ok. 4,5 m, co silnie ogranicza rozrzut i zwiększa skuteczność Pro. Dane o celności nie są pomiarem interfejsu.

| Poziom | Celowanie | Próby | ≤ 2 zgony | Kontrola ≤ 2 zgony | Zgony / próbę | Zgony kontroli / próbę | Boss P50 [s] | Zużyte apteczki |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | Auto | 22500 | 100,00% | 98,21% | 0,020 | 0,504 | 116,0 | 32214 |
| 1 | Pro | 22500 | 96,15% | 83,46% | 0,266 | 1,187 | 132,3 | 53016 |
| 15 | Auto | 22500 | 100,00% | 100,00% | 0,000 | 0,094 | 73,8 | 10375 |
| 15 | Pro | 22500 | 99,96% | 98,09% | 0,018 | 0,379 | 84,9 | 24037 |

## Wsparcie trójki

Każdy skład obejmuje wskazaną klasę, Medyka i Technika. Na każdą mapę i skład przypada 100 par. Oba warianty używają apteczek. W kontroli wyłączono tylko leczenie sojuszników i ochronę innych graczy przez drona. Osobiste moce działają nadal. Zastosowano trzy życia na osobę, powrót po 2 s, trzy grupy etapowe, mnożnik wytrzymałości ×1,70 i dodatkowo ×1,25 dla kapitanów.

| Trzecia klasa | Wygrane | Zgony | Zgony kontroli | Apteczki | Apteczki kontroli | Leczenie drużyny HP / misję | Ochrona HP / misję |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 1500 / 1500 | 0 | 10 | 39 | 1294 | 71,2 | 8,9 |
| Szturmowiec | 1500 / 1500 | 0 | 4 | 12 | 1128 | 77,6 | 9,1 |
| Tytan | 1500 / 1500 | 0 | 0 | 11 | 972 | 83,2 | 9,4 |
| Taran | 1500 / 1500 | 0 | 0 | 12 | 566 | 55,2 | 7,0 |

Sojusznicy odzyskali średnio 71,8 HP na misję, a dron zapobiegł utracie 8,6 HP. W tych samych składach zużycie apteczek wyniosło 3960 w kontroli i 74 przy włączonym wsparciu.

| Klasa | Udziałów | DPS | Obrażenia na bossie / udział | Wykonane cele | Cele / udział | Samoleczenie HP / udział |
|---|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 1500 | 177,3 | 13562 | 3072 | 2,05 | 0,00 |
| Szturmowiec | 1500 | 148,1 | 12252 | 3072 | 2,05 | 0,00 |
| Medyk | 6000 | 134,2 | 10324 | 12288 | 2,05 | 44,59 |
| Technik | 6000 | 135,9 | 10492 | 12624 | 2,10 | 0,00 |
| Tytan | 1500 | 148,4 | 12121 | 3072 | 2,05 | 0,00 |
| Taran | 1500 | 214,1 | 12757 | 3072 | 2,05 | 0,00 |

Cele przydziela się losowo żyjącym członkom zespołu. Na mapach 2 i 3 wykonawca ostrzeliwuje urządzenie, zużywając amunicję. Pozostałe interakcje uwzględniają czas podtrzymania z kampanii, a rozwiązanie zagadki przyjęto jako skuteczne. Są to założone zachowania drużyny. Nie oceniają zdolności klasy do rozwiązywania zadań.

## Powtórzenie przy innym ziarnie

Powtórzono pełny eksperyment dla drugiego ziarna. Wszystkie wcześniejsze tabele dotyczą wyłącznie pierwszej serii. Druga seria pozwala sprawdzić wrażliwość wyników na losowanie przy tych samych założeniach.

| Ziarno | Zgony solo | Kontrola | ≤ 2 zgony | Apteczki | Przy bossie | Zgony na mapie 15 | Zgony trójek | Zgony trójek w kontroli |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 20261227 | 6867 | 48689 | 99,03% | 119642 | 39718 | 1422 | 0 | 14 |
| 19740321 | 7005 | 49077 | 99,07% | 120335 | 40103 | 1447 | 0 | 24 |

| Klasa | DPS 1 | DPS 2 | Zgony 1 | Zgony 2 | Boss P50 1 [s] | Boss P50 2 [s] |
|---|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 164,5 | 164,2 | 2614 | 2664 | 81,7 | 81,8 |
| Szturmowiec | 148,1 | 147,7 | 1770 | 1789 | 96,7 | 96,9 |
| Medyk | 130,6 | 130,3 | 15 | 17 | 114,0 | 114,2 |
| Technik | 131,3 | 130,9 | 1251 | 1277 | 111,5 | 111,5 |
| Tytan | 146,4 | 146,0 | 1099 | 1120 | 99,4 | 99,5 |
| Taran | 206,3 | 206,1 | 118 | 138 | 84,4 | 84,5 |

W obu seriach różnica w liczbie zgonów między Taranem i Medykiem wyniosła odpowiednio 103 i 121 na 15000 prób klasy. Do potwierdzenia w UE pozostają czas dojścia w zasięg strzelby przy przeszkodach, skuteczność Polaris na otwartej przestrzeni i łatwość utrzymania całej drużyny w polach wsparcia. Kontrola drużynowa mierzy korzyść z pomocy sojusznikom w tym samym składzie. Nie dowodzi, że drużyna bez klas wsparcia przegra.

## Wrażliwość na zwiększoną ekspozycję

W osobnych próbach w świecie gry UE zaobserwowano większe zużycie apteczek i więcej zgonów niż sugeruje podstawowy model. Z tego powodu wykonano dodatkowy eksperyment z tym samym ziarnem i tymi samymi zapasami. Nie dopasowywano współczynników do pojedynczego wyniku bota. Wariant pokazuje wrażliwość na założenia. Rzeczywiste prawdopodobieństwo ukończenia misji pozostaje do zmierzenia.

Wariant zwiększa wskaźnik błędu zejścia z linii ataku o 18 punktów procentowych przed ograniczeniem do 55%, zmniejsza szansę uniku o połowę i zwiększa rozpiętość ruchu w poprzek pola wsparcia do 8 m. Co 6 s pilot na 1,8 s przerywa strzał i podejście do celu. W tym czasie przeciwnicy nadal atakują. W obu wariantach ekspozycji zastosowano te same ustawienia klas i broni.

| Klasa | Zgony / próbę bazowo | Zgony / próbę pod presją | Apteczki / próbę pod presją | ≤ 2 zgony pod presją | DPS pod presją | Boss P50 [s] pod presją | Mapa 15 zgony / próbę pod presją |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 0,174 | 1,720 | 4,41 | 76,15% | 133,5 | 101,6 | 4,112 |
| Szturmowiec | 0,118 | 1,294 | 4,29 | 81,37% | 121,6 | 112,5 | 3,105 |
| Medyk | 0,001 | 0,461 | 2,26 | 93,37% | 99,4 | 145,6 | 1,242 |
| Technik | 0,083 | 1,111 | 4,24 | 83,72% | 99,9 | 146,7 | 2,774 |
| Tytan | 0,073 | 0,801 | 3,91 | 88,46% | 121,6 | 118,4 | 2,101 |
| Taran | 0,008 | 0,444 | 3,71 | 94,05% | 151,9 | 117,5 | 1,209 |

| Mapa pod presją | Zgony na trasie | Zgony u bossa | ≤ 2 zgony | Kontrola ≤ 2 zgony | Boss P50 / P90 [s] | Apteczki / próbę | U bossa / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1. Frontier | 1 | 71 | 99,98% | 99,20% | 85,7 / 108,5 | 1,52 | 1,27 |
| 2. Khepri | 380 | 903 | 97,60% | 85,90% | 94,2 / 122,4 | 2,89 | 1,12 |
| 3. Nereida | 562 | 1406 | 95,90% | 78,97% | 100,6 / 134,3 | 3,21 | 1,23 |
| 4. Stratos | 77 | 934 | 98,47% | 87,47% | 107,1 / 141,2 | 2,77 | 1,66 |
| 5. Eden-0 | 98 | 822 | 98,67% | 88,57% | 113,2 / 148,7 | 2,74 | 1,48 |
| 6. Borealis | 633 | 2326 | 93,03% | 68,55% | 119,9 / 158,1 | 3,75 | 1,63 |
| 7. Vulcan | 1319 | 2255 | 91,77% | 65,92% | 126,1 / 160,0 | 3,78 | 1,19 |
| 8. Helix | 1655 | 3046 | 88,85% | 59,85% | 133,0 / 174,6 | 3,99 | 1,21 |
| 9. Lumen | 2905 | 3537 | 84,35% | 53,68% | 140,2 / 184,3 | 4,16 | 0,96 |
| 10. Nexus | 4089 | 4937 | 77,90% | 44,47% | 146,4 / 191,2 | 4,48 | 0,94 |
| 11. Rdzawy Azyl | 4104 | 5169 | 77,45% | 43,65% | 153,5 / 203,3 | 4,57 | 0,95 |
| 12. Bastion Helios | 4107 | 4865 | 78,40% | 43,30% | 159,1 / 203,8 | 4,65 | 0,93 |
| 13. Odlewnia Ferrum | 5532 | 4711 | 74,83% | 40,88% | 165,9 / 212,6 | 4,74 | 0,73 |
| 14. Nocny Pasaż | 6438 | 6029 | 70,33% | 36,03% | 173,7 / 232,4 | 4,91 | 0,72 |
| 15. Stacja Polarna | 9110 | 5433 | 65,30% | 32,77% | 178,8 / 230,0 | 4,89 | 0,49 |

Przy większej ekspozycji odnotowano 87454 zgonów w 90000 próbach solo z apteczkami, a bez ich użycia 231042. W trzech życiach ukończono 86,19% prób z apteczkami i 61,95% prób kontrolnych. Zużyto 342216 apteczek, w tym 99072 przy bossach. Liczba zgonów w trójkach wyniosła 14 z aktywnym wsparciem sojuszników i 638 w kontroli.

## Reguła leczenia Medyka

W czasie działania umiejętności Medyk odzyskuje 4% swojego maksymalnego HP na sekundę również po wyjściu z pola. Przez 8 sekund daje to do 32% HP. Sojusznicy nadal otrzymują 3% na sekundę w promieniu 3,5 m. Po śmierci leczenie ustaje. Nie zwiększono obrażeń Medyka.

Wcześniej Medyk odzyskiwał 3% HP na sekundę tylko we własnym polu. W próbie z większą ekspozycją tracił przewagę w przeżywalności nad Tytanem. Zestawienie obejmuje po 15000 prób z apteczkami na klasę w każdym wierszu. Sprawdzono zgodność wyników pozostałych pięciu klas solo przed zmianą i po niej.

| Ziarno | Ekspozycja | Zgony Medyka przed | Zgony Medyka po | Zgony Tytana | Apteczki przed / po | DPS Medyka przed / po | ≤ 2 zgony Medyka przed / po |
|---|---:|---:|---:|---:|---:|---:|---:|
| 20261227 | Zwykła | 150 | 15 | 1099 | 6730 / 3551 | 130,6 / 130,6 | 99,97% / 99,99% |
| 19740321 | Zwykła | 143 | 17 | 1120 | 6592 / 3449 | 130,3 / 130,3 | 99,94% / 100,00% |
| 20261227 | Zwiększona | 21007 | 6911 | 12014 | 58021 / 33900 | 99,4 / 99,4 | 80,77% / 93,37% |

Przy dalszych testach w UE warto śledzić częstotliwość uruchamiania umiejętności, rzeczywiste leczenie i zużycie apteczek. Mała liczba zgonów w łatwym wariancie ogranicza możliwość oceny przewagi Medyka na późnym etapie kariery.

## Zakres weryfikacji

- Test UE Frontier.Data.B7 tworzy 12 karier w pamięci, zakłada sprzęt przez ToggleItem, rozwija talenty przez Train i oblicza zatwierdzone statystyki przez ApplyLoadout. Sprawdza odjęcie apteczki oraz powtórne przesłanie tej samej transakcji dla wszystkich trzech kieszeni w każdej karierze. Eksport nie zawiera danych użytkownika.
- Model C++17 czyta rozmieszczenie z ColonyRoutes.bin oraz stanowiska na statku. Korzysta z tabel gatunków i poziomów, reguł etapów, limitów jednoczesnych ataków, zużycia amunicji, trafienia w bryłę celu, absorpcji pancerza, faz bossa, obrony, leczenia i losowania apteczek. Dla sześciu dodatkowych wariantów potwierdza zgodność z archetypami.
- Krok wynosi 50 ms. Na klasę i mapę przypada 250 losowań zachowania, każde powtórzone dla dwóch metod celowania i dwóch profili. Model zakłada grupy od jednego do trzech przeciwników widocznych jednocześnie, skupianie ognia i wspólną wysokość. Symuluje reakcję, celowanie, podejście, uniki i przebywanie w zasięgu pól. Wybiera losowo sprawność pilota i zachowuje ją przy zmianie wyłącznie profilu lub metody celowania. Powtarzane warianty są zależne statystycznie.
- To symulacja starć. Nie testuje pełnego poziomu w UE, nadawania nagród, graczy online, wydajności telefonu, kolizji z otoczeniem, zadań pobocznych ani dynamiki lootu między kolejnymi misjami. Wyniki trójki są szczególnie optymistyczne przy założeniu utrzymania wspólnej linii ostrzału i obecności w polach. Nie zmieniano globalnych obrażeń ani odporności na podstawie tych danych.

## Odtworzenie

Uruchomić test UE Frontier.Data.B7 i odczytać ścieżkę z wpisu FRONTIER_B7_EXPORT. Zmienna środowiskowa B7_LOADOUTS może wskazać uzyskany Approved.csv. Domyślnie narzędzie korzysta z zapisanego eksportu Tools/B7Loadouts.csv. Po zmianie katalogu lub reguł wyposażenia trzeba ponowić eksport.

Uruchomić w katalogu projektu polecenie node Tools/B7.cjs 20261227 1000 100. Wyniki znajdują się w Saved/B7/20261227-1000-100/. Plik trials.csv zawiera 216000 wierszy udziałów graczy. Plik breakdown.csv obejmuje 2160 przekrojów według mapy, profilu, celowania, składu i wariantu kontrolnego. Pola obrażeń, czasów i zgonów są sumami. Ostatnie dwie kolumny podają percentyle czasu walki z bossem w sekundach.

Aby odtworzyć porównanie, najpierw uruchomić identyczne polecenie z ziarnem 19740321. Następnie ustawić B7_REFERENCE na ścieżkę do pliku metrics.json z tej serii i wykonać polecenie dla ziarna 20261227.

Dodatkową serię z podwyższoną ekspozycją odtworzy polecenie node Tools/B7.cjs 20261227 1000 100 --exposed. Przed generowaniem porównania ustawić B7_EXPOSED na ścieżkę do metrics.json z tej dodatkowej serii.

Aby uzyskać zestawienie sprzed zmiany, dla trzech serii wykonać dodatkowe uruchomienia z opcją --legacy-medic. Przy końcowym generowaniu podstawowego raportu B7_LEGACY_DIR powinno wskazywać katalog Saved/B7 z podkatalogami zakończonymi na -legacy.
