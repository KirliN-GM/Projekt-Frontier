# B7. Klasy, wyposażenie, apteczki i wsparcie

Wyniki symulacji walki na mapach 1–15. Ziarno 20261228.

Wariant zwiększonej ekspozycji. Co 6 s pilot na 1,8 s przerywa strzał i podejście do celu. Wskaźnik błędu zejścia z linii ataku zwiększono o 18 punktów procentowych przed ograniczeniem do 55%. Szansę wykonania uniku zmniejszono o połowę, a rozpiętość ruchu w poprzek pola wsparcia zwiększono do 8 m. Przeciwnicy kontynuują ataki. Parametry gry, ekwipunek, początkowy zapas apteczek i polityka leczenia są takie jak w wariancie podstawowym.

## Wnioski

Przeprowadzono 90000 par solo i 6000 par w składach trzyosobowych. W każdej parze zachowano mapę, broń, pancerz, poziom, tryb celowania, rozkład przeciwników i początkowe ziarna zachowania gracza. Zwycięstwo w modelu oznacza wykonanie głównych celów i pokonanie bossa. Nie obejmuje powrotu do statku.

Medyk osiągnął 99,4 DPS, Tytan 121,6, a Szturmowiec 121,6. Średnia liczba zgonów na mapę wyniosła 0,136 u Medyka i 0,815 u Tytana.

W grupie korzystającej z apteczek wystąpiło 83178 zgonów. Przy wyłączonym użyciu tych samych zapasów wystąpiło ich 220832. W 68214 parach odnotowano mniej zgonów po włączeniu apteczek, w 225 więcej i w 21561 tyle samo. Odrodzenie wpływa na dalsze czasy odnowienia i kolejność ataków, więc pojedyncza para może mieć wynik przeciwny do średniej.

W trzech życiach ukończono 78254 z 90000 prób z apteczkami (86,95%) i 57248 prób kontrolnych (63,61%).

## Skuteczność klas solo

Liczba symulacji głównych dla każdej kombinacji klasy i mapy wynosi 1000. Kolumna „≤ 2 zgony” oznacza ukończenie w trzech życiach. W trybie solo UE pozwala ponawiać walkę z zachowaniem postępu, więc po trzecim zgonie kontynuowano do zwycięstwa albo do limitu bezpieczeństwa 40 zgonów. Czas przy bossie obejmuje walkę po odrodzeniu. DPS liczy wyłącznie zdjęty pancerz i HP na sekundę walki łącznie z przeładowaniem i unikami.

| Klasa | Zgony | Na próbę | Kontrola / próbę | Bez zgonu | ≤ 2 zgony | DPS | DPS na bossie | Boss P50 / P90 [s] |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 26052 | 1,737 | 3,630 | 55,79% | 76,28% | 133,4 | 174,2 | 101,6 / 178,0 |
| Szturmowiec | 19410 | 1,294 | 3,209 | 61,11% | 81,27% | 121,6 | 163,4 | 112,7 / 178,8 |
| Medyk | 2039 | 0,136 | 0,345 | 93,49% | 98,10% | 99,4 | 130,7 | 145,3 / 211,6 |
| Technik | 16746 | 1,116 | 2,997 | 63,42% | 83,59% | 99,9 | 129,0 | 146,5 / 217,9 |
| Tytan | 12219 | 0,815 | 2,495 | 70,19% | 88,26% | 121,6 | 159,2 | 118,5 / 176,9 |
| Taran | 6712 | 0,447 | 2,047 | 77,09% | 94,19% | 151,8 | 157,4 | 117,7 / 187,7 |

P50 i P90 to mediana i 90. percentyl czasu zabicia bossa w zwycięskich próbach.

## Przebieg misji solo

Każda mapa ma 6000 prób głównych. Pokazano zgony na trasie i przy bossie w liczbach bezwzględnych. Próby kontrolne są wyłączone z tej tabeli.

| Mapa | Boss | Wygrane | Bez zgonu | ≤ 2 zgony | Trasa | Boss – zgony | Czas bossa P50 / P90 [s] | Apteczki / próbę | U bossa / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1. Frontier | Regent | 6000 | 98,45% | 100,00% | 1 | 104 | 85,6 / 108,4 | 1,47 | 1,21 |
| 2. Khepri | Królowa Szczeliny | 6000 | 88,63% | 97,63% | 361 | 873 | 94,3 / 122,3 | 2,75 | 1,09 |
| 3. Nereida | Strażnik Głębin | 6000 | 85,52% | 96,22% | 464 | 1242 | 101,1 / 134,0 | 3,16 | 1,23 |
| 4. Stratos | Gromowładca | 6000 | 89,75% | 98,65% | 75 | 886 | 107,1 / 141,4 | 2,67 | 1,59 |
| 5. Eden-0 | Matka Korzeni | 6000 | 90,03% | 98,72% | 108 | 807 | 113,3 / 148,5 | 2,62 | 1,43 |
| 6. Borealis | Lewiatan | 6000 | 76,07% | 93,33% | 665 | 2412 | 119,9 / 157,5 | 3,53 | 1,50 |
| 7. Vulcan | Hefajstos | 6000 | 77,07% | 92,52% | 1183 | 2015 | 125,9 / 160,3 | 3,66 | 1,15 |
| 8. Helix | Złomiarz | 6000 | 69,58% | 89,73% | 1605 | 2909 | 132,8 / 174,9 | 3,87 | 1,15 |
| 9. Lumen | Grzybnia | 6000 | 63,72% | 85,07% | 2841 | 3442 | 140,2 / 184,7 | 3,96 | 0,91 |
| 10. Nexus | Arbiter | 6000 | 56,95% | 80,10% | 3682 | 4432 | 146,4 / 191,6 | 4,44 | 0,95 |
| 11. Rdzawy Azyl | Nadzorca | 6000 | 55,37% | 78,72% | 3955 | 4910 | 153,7 / 203,9 | 4,48 | 0,94 |
| 12. Bastion Helios | Kustosz | 6000 | 55,70% | 78,82% | 3898 | 4677 | 159,6 / 204,1 | 4,51 | 0,90 |
| 13. Odlewnia Ferrum | Wytapiacz | 6000 | 53,10% | 76,12% | 5277 | 4518 | 165,7 / 212,3 | 4,54 | 0,72 |
| 14. Nocny Pasaż | Syreniarz | 6000 | 48,38% | 71,08% | 6322 | 5739 | 173,5 / 232,0 | 4,61 | 0,68 |
| 15. Stacja Polarna | Strażnik Szronu | 6000 | 44,43% | 67,53% | 8544 | 5231 | 178,7 / 229,9 | 4,79 | 0,50 |

## Apteczki

Każda próba zaczyna się z dwiema zachowanymi małymi apteczkami oraz łupem z jednej skrzyni wylosowanym przez reguły gry. Szanse wynoszą 80% na 3–5 małych i 40% na 1–2 duże. To założony zapas testowy, niezależny dla każdej mapy. Przy HP ≤ 52% pilot używa apteczki po sprawdzeniu stanu kieszeni. Duża ma pierwszeństwo przy HP ≤ 29% lub braku małej. Symulowany czas ponownej decyzji wynosi 0,55 s. Zapas nie odnawia się po śmierci. Przy pełnym pasku i po śmierci pilot nie leczy się.

W 81625 z 90000 prób użyto co najmniej jednej apteczki. Pozostali piloci nie zeszli poniżej progu z dostępnym zapasem i czasem na reakcję. Użyto 309307 małych oraz 21111 dużych, w tym 95705 podczas walk z bossami. Odzyskano 22632729 HP, a 917167 HP przekroczyło maksimum.

| Klasa | Próby z użyciem | Małe | Duże | U bossa | Odzyskane HP / próbę | Nadmiar HP / próbę | Własna moc HP / próbę |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 98,61% | 61205 | 4799 | 15270 | 209,01 | 7,97 | 0,00 |
| Szturmowiec | 98,98% | 59905 | 4432 | 15537 | 278,95 | 11,96 | 0,00 |
| Medyk | 51,02% | 21833 | 1143 | 7945 | 81,23 | 2,37 | 602,98 |
| Technik | 98,92% | 59189 | 4206 | 16680 | 316,24 | 14,33 | 0,00 |
| Tytan | 98,22% | 54850 | 3541 | 16295 | 338,29 | 13,82 | 0,00 |
| Taran | 98,41% | 52325 | 2990 | 23978 | 285,12 | 10,70 | 0,00 |

## Rozwój i metody celowania

Poziom 1 to świeży profil z bronią startową, hełmem i napierśnikiem zwykłej jakości. Na poziomie 15 pilot ma broń klasy rzadkiej, sześć elementów pancerza tej samej jakości, moduły Magazine-002 i Grip-009 oraz osiem legalnie przyznanych punktów talentów. Oba profile wyposażono z katalogu gry. Każdy wariant ma 250 prób głównych na mapę i klasę oraz tyle samo kontrolnych. To porównanie dwóch stanów kariery. Nie odwzorowuje tempa zdobywania łupów w pojedynczej kampanii.

| Klasa i poziom | Broń | HP | Pancerz % | Auto DPS | Pro DPS | Auto zgony / próbę | Pro zgony / próbę | Auto celność | Pro celność |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca 1 | Horizon | 94,5 | 5,9 | 141,0 | 82,7 | 1,341 | 4,491 | 100,00% | 58,42% |
| Szturmowiec 1 | Vektor | 126,0 | 16,7 | 130,7 | 81,7 | 1,028 | 3,341 | 100,00% | 59,20% |
| Medyk 1 | Mica | 105,0 | 10,9 | 114,4 | 69,7 | 0,061 | 0,483 | 100,00% | 59,18% |
| Technik 1 | Spectra | 147,0 | 22,4 | 109,5 | 70,8 | 0,897 | 2,773 | 100,00% | 59,35% |
| Tytan 1 | Cyclone | 168,0 | 3,0 | 133,3 | 85,8 | 0,604 | 2,183 | 100,00% | 59,20% |
| Taran 1 | Breach | 155,4 | 22,4 | 130,5 | 118,2 | 0,681 | 0,975 | 100,00% | 96,24% |
| Zwiadowca 15 | Polaris | 94,5 | 19,6 | 250,4 | 146,9 | 0,102 | 1,013 | 100,00% | 57,61% |
| Szturmowiec 15 | Strix | 136,5 | 32,3 | 196,4 | 126,2 | 0,099 | 0,707 | 100,00% | 58,97% |
| Medyk 15 | Volt | 117,6 | 23,9 | 152,7 | 94,2 | 0,000 | 0,000 | 100,00% | 59,02% |
| Technik 15 | Prism | 155,4 | 38,6 | 155,2 | 96,9 | 0,087 | 0,709 | 100,00% | 59,11% |
| Tytan 15 | Rampart | 184,8 | 22,5 | 184,0 | 120,6 | 0,053 | 0,418 | 100,00% | 59,01% |
| Taran 15 | Rook | 155,4 | 38,6 | 208,9 | 183,8 | 0,043 | 0,091 | 100,00% | 95,23% |

Asysta czeka na cel w dozwolonym stożku 12° lub 6° podczas sterowania. Pro strzela w wybranym kierunku. W otwartej linii widzenia korekta w tym modelu niemal gwarantuje trafienie. Nie uwzględnia zasłonięcia lufy, zmiany wysokości ani spóźnienia użytkownika przy rzeczywistym dotyku. Taran podchodzi na ok. 4,5 m, co silnie ogranicza rozrzut i zwiększa skuteczność Pro. Dane o celności nie są pomiarem interfejsu.

| Poziom | Celowanie | Próby | ≤ 2 zgony | Kontrola ≤ 2 zgony | Zgony / próbę | Zgony kontroli / próbę | Boss P50 [s] | Zużyte apteczki |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | Auto | 22500 | 88,80% | 53,42% | 0,769 | 2,563 | 146,4 | 96743 |
| 1 | Pro | 22500 | 66,33% | 35,88% | 2,374 | 4,415 | 167,1 | 109000 |
| 15 | Auto | 22500 | 99,87% | 93,59% | 0,064 | 0,983 | 92,9 | 52326 |
| 15 | Pro | 22500 | 92,79% | 71,55% | 0,490 | 1,854 | 106,8 | 72349 |

## Wsparcie trójki

Każdy skład obejmuje wskazaną klasę, Medyka i Technika. Na każdą mapę i skład przypada 100 par. Oba warianty używają apteczek. W kontroli wyłączono tylko leczenie sojuszników i ochronę innych graczy przez drona. Osobiste moce działają nadal. Zastosowano trzy życia na osobę, powrót po 2 s, trzy grupy etapowe, mnożnik wytrzymałości ×1,70 i dodatkowo ×1,25 dla kapitanów.

| Trzecia klasa | Wygrane | Zgony | Zgony kontroli | Apteczki | Apteczki kontroli | Leczenie drużyny HP / misję | Ochrona HP / misję |
|---|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 1500 / 1500 | 0 | 304 | 666 | 6344 | 270,4 | 31,9 |
| Szturmowiec | 1500 / 1500 | 0 | 171 | 266 | 5459 | 287,3 | 29,9 |
| Tytan | 1500 / 1500 | 0 | 103 | 194 | 4821 | 300,8 | 30,6 |
| Taran | 1500 / 1500 | 0 | 19 | 175 | 4164 | 237,7 | 25,6 |

Sojusznicy odzyskali średnio 274,1 HP na misję, a dron zapobiegł utracie 29,5 HP. W tych samych składach zużycie apteczek wyniosło 20788 w kontroli i 1301 przy włączonym wsparciu.

| Klasa | Udziałów | DPS | Obrażenia na bossie / udział | Wykonane cele | Cele / udział | Samoleczenie HP / udział |
|---|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 1500 | 140,6 | 13728 | 3244 | 2,16 | 0,00 |
| Szturmowiec | 1500 | 123,9 | 13271 | 3244 | 2,16 | 0,00 |
| Medyk | 6000 | 102,8 | 10284 | 11824 | 1,97 | 165,64 |
| Technik | 6000 | 104,8 | 10211 | 12400 | 2,07 | 0,00 |
| Tytan | 1500 | 125,7 | 12771 | 3244 | 2,16 | 0,00 |
| Taran | 1500 | 159,4 | 12211 | 3244 | 2,16 | 0,00 |

Cele przydziela się losowo żyjącym członkom zespołu. Na mapach 2 i 3 wykonawca ostrzeliwuje urządzenie, zużywając amunicję. Pozostałe interakcje uwzględniają czas podtrzymania z kampanii, a rozwiązanie zagadki przyjęto jako skuteczne. Są to założone zachowania drużyny. Nie oceniają zdolności klasy do rozwiązywania zadań.

## Zasięg leczenia i ochrony

Medyk odzyskuje 6% maksymalnego HP na sekundę przez 8 sekund, także po wyjściu z pola. To maksymalnie 48% HP. Pole pozostaje w miejscu aktywacji i leczy sojuszników w promieniu 10 m o 3% ich maksymalnego HP na sekundę. Dron podąża za Technikiem i zmniejsza obrażenia sojuszników w promieniu 10 m o 25%. W grze przeszkody i różnica wysokości powyżej 1,45 m odcinają wsparcie. W modelu uczestnicy są na jednym poziomie bez przeszkód.

## Zakres weryfikacji

- Test UE Frontier.Data.B7 tworzy 12 karier w pamięci, zakłada sprzęt przez ToggleItem, rozwija talenty przez Train i oblicza zatwierdzone statystyki przez ApplyLoadout. Sprawdza odjęcie apteczki oraz powtórne przesłanie tej samej transakcji dla wszystkich trzech kieszeni w każdej karierze. Eksport nie zawiera danych użytkownika.
- Model C++17 czyta rozmieszczenie z ColonyRoutes.bin oraz stanowiska na statku. Korzysta z tabel gatunków i poziomów, reguł etapów, limitów jednoczesnych ataków, zużycia amunicji, trafienia w bryłę celu, absorpcji pancerza, faz bossa, obrony, leczenia i losowania apteczek. Dla sześciu dodatkowych wariantów potwierdza zgodność z archetypami.
- Krok wynosi 50 ms. Na klasę i mapę przypada 250 losowań zachowania, każde powtórzone dla dwóch metod celowania i dwóch profili. Model zakłada grupy od jednego do trzech przeciwników widocznych jednocześnie, skupianie ognia i wspólną wysokość. Symuluje reakcję, celowanie, podejście, uniki i przebywanie w zasięgu pól. Wybiera losowo sprawność pilota i zachowuje ją przy zmianie wyłącznie profilu lub metody celowania. Powtarzane warianty są zależne statystycznie.
- To symulacja starć. Nie testuje pełnego poziomu w UE, nadawania nagród, graczy online, wydajności telefonu, kolizji z otoczeniem, zadań pobocznych ani dynamiki lootu między kolejnymi misjami. Wyniki trójki są szczególnie optymistyczne przy założeniu utrzymania wspólnej linii ostrzału i obecności w polach. Nie zmieniano globalnych obrażeń ani odporności na podstawie tych danych.

## Odtworzenie

Uruchomić test UE Frontier.Data.B7 i odczytać ścieżkę z wpisu FRONTIER_B7_EXPORT. Zmienna środowiskowa B7_LOADOUTS może wskazać uzyskany Approved.csv. Domyślnie narzędzie korzysta z zapisanego eksportu Tools/B7Loadouts.csv. Po zmianie katalogu lub reguł wyposażenia trzeba ponowić eksport.

Uruchomić w katalogu projektu polecenie node Tools/B7.cjs 20261228 1000 100 --exposed. Wyniki znajdują się w Saved/B7/20261228-1000-100-exposed/. Plik trials.csv zawiera 216000 wierszy udziałów graczy. Plik breakdown.csv obejmuje 2160 przekrojów według mapy, profilu, celowania, składu i wariantu kontrolnego. Pola obrażeń, czasów i zgonów są sumami. Ostatnie dwie kolumny podają percentyle czasu walki z bossem w sekundach.
