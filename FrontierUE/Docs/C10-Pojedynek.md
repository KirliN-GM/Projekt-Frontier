# C10 · Pojedynki 1v1, głosy, beczki i silniki

29.12.2026 · Unreal Engine 5.9 · Windows Development · jeden komputer

## Jak zagrać

1. Uruchom `Builds/Windows/Frontier.exe`. Wybierz **PvP → PvP / 1v1**, mapę, kanał i **Utwórz mecz**. Host uruchamia serwer w tle.
2. Drugi gracz potrzebuje oddzielnego profilu, tego samego formatu, mapy i kanału. Dla mapy 1 i kanału 1 można uruchomić Technika z folderu FrontierUE poleceniem `./Tools/StartLocalPilot.ps1 -Seat 2 -Duel -Map 1 -Channel 1 -Class 3`. Opcja `-Party 2` bez `-Duel` nadal oznacza kooperację.
3. Sterowanie trafia do aktywnego okna. To prototyp z osobnymi procesami na jednym PC. Nie ma połączeń przez internet, dwóch niezależnych urządzeń wejściowych ani pojedynków na Androidzie. W podglądzie mobilnym nadal można obejrzeć nagrody.

Każdy gracz ma trzy życia. Serwer szuka dwóch bezpiecznych punktów z widoczną linią ostrzału i odwraca graczy ku sobie przy odrodzeniu. W HUD widać klasę, życia i zdrowie rywala z uwzględnieniem kamuflażu. Status nie zatrzymuje walki. W pojedynku nie ma sojusznika do obserwowania. Utrata ostatniego życia kończy pojedynek, jednoczesna eliminacja daje remis. Obie strony otrzymują po jednej osobistej skrzyni PvP za zakończony mecz. Obowiązują dotychczasowe zasady porzucenia gry.

## Głosy

**Ustawienia → Dźwięk** pozwalają wybrać i odsłuchać głos. Identyfikatory Nova, Atlas i Echo pozostały bez zmian. Grom to twardy baryton, Luz to rozluźniony młody mężczyzna po imprezie, Lila mówi ciepło i delikatnie, Major ma szorstką barwę dojrzałej dowódczyni. Głosy syntetyczne. Wszystkie nagrania odtwarzają się lokalnie.

Każdy nowy głos ma po dwie kwestie dla użycia zdolności, przeładowania, eliminacji, uniku, trafienia i strzału. Dla sześciu klas i dwóch języków daje to 576 nowych klipów w 12 bankach PVA1, razem 52 918 547 bajtów. Wersja Windows szuka ich w `Frontier/Content/FrontierData/Cast*.bin`. Wspólna sesja odczytuje zdarzenia własnego pilota. Nie dodano czatu głosowego.

## Wybuchy

| Beczka | Poprzedni promień | Nowy promień | Obrażenia przed redukcją |
|---|---:|---:|---:|
| Paliwo | 3,85 m | 7,70 m | 250 → 500 |
| Plazma | 4,60 m | 9,20 m | 250 → 500 |

Zasięg liczony jest w 3D, granica wlicza się do obrażeń. Podwojenie promienia zwiększa powierzchnię koła na równym terenie czterokrotnie. Zachowano redukcje, testy widoczności i brak reakcji łańcuchowej. Celowanie ostrzega o ryzyku trafienia siebie. Zmieniono też odstęp beczki C10 od punktu startowego. Do kontroli podczas kolejnego badania balansu pozostają przypadkowe zgony, szczególnie w zwarciu.

## Silniki

Cztery dysze Kestrela mają wspólną sekcję siatki, oddzielne pulsowanie, biały rdzeń, wirujące smugi i rozproszone pomarańczowe krawędzie. Nisko nad gruntem strugi rozchodzą się przy powierzchni i oświetlają pył. Zastosowano trzy budżety geometrii płomieni. Pełny efekt ma 2744 trójkąty, wariant mobilny 1256, odległy ruch w bazie Ares 184. W ciemnym otoczeniu może być widoczny delikatny kontur poświaty.

## Próby

| Próba | Wynik |
|---|---|
| 1v1 na mapach 1–15 | 15/15 zgodnych rozstrzygnięć i 30 potwierdzeń klientów. Odstęp 8 m na każdej mapie. Trafienia w obie strony. |
| PvE po 2 i 3 graczy na mapach 1–15 | 30/30 skróconych potyczek, 75 potwierdzeń. Serwer potwierdził pojedynczą eksplozję i kontrolne wartości obrażeń w każdej próbie. |
| PvP 3v3 i 5v5 na mapie 4 | 2/2 i 16 potwierdzeń. |
| Obiekty i reguły | 292 wybuchowe beczki z danych map, 15/15 audytów, 18/18 prób reguł walki, 1024 przebiegi testu C++. Sprawdzone odległości 770 i 920 cm oraz po 1 cm dalej. |
| Dźwięk i interfejs | 84 kombinacje klasy, głosu i języka, 588 odtworzeń próbnych, brak zaległych kwestii. Przeszły testy zapisu ustawień, odroczonych i ponownych wypłat. Test dotyku w oknie Windows objął 20 ekranów, 286 dotknięć i 100 ze 108 akcji. |
| Kestrel i Ares | 2880 różnych próbek animacji, 135 ujęć na 15 mapach w profilu mobilnym Windows, lądowanie i start na mapie 11 w jakości PC. Baza przeszła próbę 119 ulepszeń i 6 usług. |

Serwer i klienci to osobne procesy na jednym komputerze. W próbie 1v1 obaj używali Szturmowca, drugi po rozpoczęciu wymiany ognia celowo otwierał status. Pierwszy wygrał wszystkie 15 prób. Test weryfikuje obsługę trafień, działanie statusu i zgodność wyników. Ocenę szans klas trzeba wykonać osobno bez wymuszonej przerwy, zamieniając strony. W PvE sprawdzono mechanikę potyczki przy lądowisku ze skróconym czasem walki. Pełny przebieg kampanii, Android oraz połączenia internetowe są poza zakresem tych pomiarów.

## Powtórzenie prób

Z katalogu FrontierUE w PowerShell na Windows po zbudowaniu wersji Development, z wolnymi portami lokalnymi i osobnymi profilami testowymi.

```powershell
./Tools/CheckC10.ps1 -Duel -Maps 1 -Through 15 -Render
./Tools/CheckC10.ps1 -Maps 1 -Through 15 -Party 2,3 -ThirdPilot 5
./Tools/CheckC10.ps1 -Maps 4 -Party 6,10
./Tools/CheckAuthority.ps1 -Mode Combat -Maps 1,11,15 -Pilots 0,1,2,3,4,5 -Seats 3
foreach ($map in 1..15) { ./Tools/CheckRescue.ps1 -Map $map -Roles 1 -Audit }
node ./Tools/PackCast.cjs --verify
./Tools/CheckDialogue.ps1
./Tools/CheckDialogue.ps1 -Automation
./Tools/CheckSkies.ps1 -Flights
./Tools/CheckRescue.ps1 -Map 11 -Roles 1 -Transport
./Tools/CheckAres.ps1
```
