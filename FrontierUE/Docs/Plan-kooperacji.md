# Project Frontier · plan kooperacji

Aktualizacja z 25.12.2026. Przy zamykaniu każdego zadania należy powtórzyć trzy etapy i wszystkie trzynaście punktów w odpowiedzi, zaktualizować oceny w tym pliku i krótko wskazać dowody. Zachować numerację. Procenty są oceną wykonania poszczególnych punktów. Nie należy ich uśredniać jako gotowości gry online. Dokładne [kryteria odbioru](Przed-multiplayerem.md) pozostają osobno.

## A · Reguły i architektura

| Nr | Zadanie | Ocena | Podstawa i najbliższa praca |
|---|---|---:|---|
| 1 | Zasady kooperacji PvE | 90% | Działają lokalne lobby, drużyna, punkty odrodzenia, status, kary i osobiste nagrody. Sprawdzono skalę 100/140/170%. Pozostają balans trzech żyć i rzeczywista sesja. |
| 2 | Przebudowa architektury rozgrywki | 15% | Katalog sesji przeżywa zmianę mapy. Odłączyć symulację walki od wejścia i widoku pilota. |
| 3 | Jeden wspólny świat misji | 25% | Trzy lokalne postacie korzystają z tych samych bram, celów i bossa. Wydzielić stan świata z pilota i uruchomić bez lokalnego kontrolera. |
| 4 | Identyfikacja wszystkich obiektów | 15% | Sesja i członkowie mają identyfikatory. Nadać trwałe identyfikatory obiektom na obu piętrach i sprawdzić odtwarzanie stanu. |
| 5 | Walka pod kontrolą serwera | 10% | Lokalne reguły trafień i obrażeń działają. Potrzebne jest niezależne rozstrzyganie i sprawdzanie poleceń przez serwer. |
| 6 | Zapisy kariery i ekwipunku | 35% | Wspólny lokalny zapis identyfikatora wypłaty i nagrody blokuje duplikat. Do wdrożenia trwałe konta, ponowienia i obsługa konfliktów online. |

## B · Balans i urządzenia

| Nr | Zadanie | Ocena | Podstawa i najbliższa praca |
|---|---|---:|---|
| 7 | Kompleksowy balans sześciu klas | 12% | Porównano drużyny ze Szturmowcem i Taranem przed zmianą i po niej. Brakuje 1000 par prób na klasę z apteczkami i bez nich oraz podziału według rozwoju postaci. |
| 8 | Optymalizacja mobilna | 20% | Podgląd mobilny działa na Windows. Zmierzyć czasy klatek, pamięć, zużycie baterii i temperaturę na telefonach podczas 20 minut gry. |

## C · Multiplayer

| Nr | Zadanie | Ocena | Podstawa i najbliższa praca |
|---|---|---:|---|
| 9 | Prototyp sieci na Stratos | 0% | Uruchomić oddzielne procesy, najpierw dwóch klientów w jednej sesji, następnie trzech klientów i osobny serwer. |
| 10 | Wspólna walka i umiejętności drużynowe | 10% | Towarzysze lokalni walczą ze wspólnymi celami. Zweryfikować sieciowo wsparcie Medyka i Technika, wybuchy, równoczesne trafienia i śmierć. |
| 11 | Pełna misja kooperacyjna | 10% | Przećwiczono lokalne połączenie lobby i mapy. Potrzeba pełnego cyklu wieloosobowego, odtworzenia po awarii i rozliczenia kont. |
| 12 | Testy jakości połączenia | 0% | Sprawdzić opóźnienie, utratę pakietów, przejście Wi-Fi/LTE i powrót z tła. |
| 13 | Infrastruktura online | 0% | Wybrać usługę sesji i kont, dodać katalog znajomych, gildie, limity prób PIN, monitoring, zgodność wersji i plan kosztów. |

## Punkt 1 · obsługa w Windows

W głównym menu wybierz **Kooperacja** albo klawisz **L**. Utwórz lobby, wybierz mapę oraz dostęp publiczny lub prywatny. Górne przyciski przełączają cztery lokalne profile, żeby można było przetestować różne osoby i kilka pokoi. Pierwszy profil należy do użytkownika. Pozostałe trzy to symulowani znajomi, członkowie gildii lub odbiorcy zaproszeń po nicku. Do jednego pokoju wejdą najwyżej trzy osoby łącznie z założycielem. Poniższe kroki pokazują, jak zacząć z nową karierą.

1. Wybierz **Pilot 01**, utwórz prywatne lobby na mapie 04 Stratos, wpisz trzy cyfry.
2. Zaproś Mirę. Przełącz aktywny profil na Mirę, przyjmij zaproszenie i wybierz klasę.
3. Przełącz na Atlas, wybierz lobby z kłódką i podaj PIN. Można powtórzyć klasę innej osoby.
4. Wróć do profilu gospodarza i wybierz **Start misji**. Pierwszy profil musi należeć do drużyny. W trakcie walki dodatkowych pilotów prowadzi SI.
5. Otwórz **Status** klawiszem **P**. Walka trwa. Na tym ekranie można lokalnie zasymulować odłączenie i powrót. Wyjście z misji wymaga potwierdzenia.

## Reguły przyjęte do prototypu

- Wszystkie oczekujące lobby są widoczne. PIN dopuszcza zera wiodące. Indywidualne zaproszenie uprawnia do wejścia bez podawania kodu. Wyszukiwanie ignoruje wielkość liter, także polskich. Tylko gospodarz zaprasza, usuwa członków i rozpoczyna misję. Usunięty gracz może wrócić po kolejnym zaproszeniu. Po starcie skład jest zamknięty dla nowych osób.
- Trzy życia oznaczają pierwsze wejście i dwa odrodzenia. Punkt początkowy obowiązuje do pokonania pierwszej trójki. Nie można wskrzeszać innych graczy. Po utracie ostatniego życia pilota lokalny użytkownik może prowadzić ocalałego towarzysza. Towarzysz zachowuje stan HP i amunicji, a właściciel nie odzyskuje żyć, nie zużywa apteczek za towarzysza i rozlicza postęp w pierwotnej klasie. Po wyczerpaniu żyć wszystkich uczestników następuje porażka.
- Kampania kooperacyjna obejmuje mapy 1–15. W każdym etapie na istniejących pozycjach przeciwników walczy jeden wzmocniony epicki dowódca i dwóch elitarnych strażników. Trzy kolejne komplety zabezpieczają przejścia i punkty odrodzenia. Po trzecim pozostaje dotychczasowy finał mapy. Wariant solo poza lobby zachowuje swoją trasę.
- Liczba graczy przy starcie ustala wytrzymałość przeciwników na całą misję. Dla jednego gracza HP i pancerz wynoszą 100% wartości bazowej, dla dwóch 140%, dla trzech 170%. Dotyczy to również bossów i połączonej puli wytrzymałości zwykłych wrogów na powierzchni. Dowódca etapu zachowuje dodatkowe 25% wytrzymałości. Obrażenia ataków pozostają takie same.
- Każdy uprawniony gracz otrzymuje własne losowanie ekwipunku. Skład drużyny nie mnoży nagród. Udane losowanie materiału daje jedną sztukę, pokonanie bossa zapewnia jedną sztukę. Liczba i rodzaj pokonanych przeciwników nadal mają znaczenie. Szanse na wyposażenie i jego rzadkość, zasady apteczek i waluty pozostają bez zmian.
- Uczestnik zwycięskiej drużyny ma własną skrzynię. Na urządzeniu zapisywany jest profil użytkownika. Rozliczenia symulowanych gości są ulotne. Przedwczesne opuszczenie aktywnej misji oznacza utratę nagród oraz 180 sekund zakazu tworzenia i dołączania do lobby. Wyjście z poczekalni i porażka nie karzą. Brak połączenia pozwala powrócić przez 30 sekund. Postać pozostaje bezczynna i podatna na ataki. Gdy termin minie, zaczyna się taka sama kara. W lokalnym prototypie działa zegar sesji i zapis terminu kary po wyjściu. Zamknięcie procesu nie zachowuje aktywnego świata.
- Sześć skrzyń PVP to sześć wariantów osobistej nagrody. Argus daje hełm, Citadel napierśnik, Drift buty, Torque rękawice, Stride spodnie i Relay plecak. Kolekcja jest oznaczona PVP, wyłączona z PvE i nie podnosi parametrów względem odpowiedników tej samej rzadkości. Dostępny jest podgląd oraz mechanizm rozliczania wyniku. Gra nie ma jeszcze meczów PvP.
- Katalog pokoi, znajomi i gildie działają w obrębie jednego uruchomienia gry. Utrata połączenia w teście jest zdarzeniem kontrolowanym. Połączenia między urządzeniami, awarie procesu, migracja gospodarza między komputerami oraz weryfikacja uprawnień online wymagają serwera.

## Wyniki lokalne z 25.12.2026

Obie kompilacje UE 5.9 dla Win64 Development zakończyły się powodzeniem. Próby uruchomiono w gotowej grze Windows z DX11 w trybie podglądu mobilnego i z osobnymi katalogami użytkownika. Nie uruchamiano serwera ani drugiego klienta. Nie powstało APK.

### Zmiana skali PvE (100%, 140%, 170%)

Test w grze sprawdza osobno początkowe HP i pancerz bossa. Na powierzchni sprawdza też pulę każdego zwykłego przeciwnika, elity i dowódcy. Regent na statku oblicza próg fazy względem nowej wytrzymałości. Liczba pilotów branych pod uwagę przy wybieraniu celu pozostaje bez zmian.

| Gracze | HP i pancerz | Boss statku, HP + pancerz | Boss Stratos, HP + pancerz | Materiały na osobę w teście skrzyni |
|---:|---:|---:|---:|---:|
| 1 | 100% | 12 700 | 15 700 | 8 |
| 2 | 140% | 17 780 | 21 980 | 8 |
| 3 | 170% | 21 590 | 26 690 | 8 |

Próba nagród na mapie 1 obejmuje cztery zapasy, trzech pokonanych przeciwników i bossa. Wcześniej dawała odpowiednio 8, 12 i 16 materiałów na osobę. W osobnej próbie sam boss daje jedną sztukę. To dane dla ustalonego scenariusza, a nie stała zawartość każdej skrzyni. Sprawdzono także ponowienie odbioru oraz rozliczenie trzech osobnych profili po przejściu z lobby na Stratos.

W grze Windows powtórzono dziewięć scenariuszy z limitem trzech żyć na osobę. Automat nie używał apteczek ani uników. Każdy wariant rozegrano po jednym razie przed zmianą i po niej. Po utracie ostatniego życia pilota sterowanie przechodziło na ocalałego. Zgony w zwycięskich próbach dotyczą kolejno sterowanych pilotów. Przy porażce podano liczbę odblokowanych punktów.

| Mapa | Gracze | Klasa początkowa | Poprzednio | Po zmianie |
|---|---:|---|---|---|
| 1 | 1 | Szturmowiec | Porażka, 3/3 | Porażka, 3/3 |
| 1 | 2 | Szturmowiec | Porażka, 3/3 | Ewakuacja, 2 zgony |
| 1 | 3 | Szturmowiec | Ewakuacja, 7 zgonów | Ewakuacja, 2 zgony |
| 1 | 3 | Taran | Ewakuacja, 4 zgony | Ewakuacja, 1 zgon |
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
| 1 | 1 | Szturmowiec | 3/3 | Porażka, bez nagród |
| 4 | 1 | Szturmowiec | 2/3 | Porażka, bez nagród |
| 1 | 2 | Szturmowiec | 3/3 | Porażka, bez nagród |
| 4 | 2 | Szturmowiec | 2/3 | Porażka, bez nagród |
| 1 | 3 | Szturmowiec | 3/3 | Ewakuacja |
| 4 | 3 | Szturmowiec | 3/3 | Porażka, bez nagród |
| 15 | 3 | Szturmowiec | 1/3 | Porażka, bez nagród |
| 1 | 3 | Taran | 3/3 | Ewakuacja |
| 4 | 3 | Taran | 3/3 | Porażka, bez nagród |

Dwie trzyosobowe drużyny opuściły statek. Na Stratos obie wyczerpały życia po pokonaniu trzech grup. Przy nowych mnożnikach w punkcie 7 należy porównać czas ukończenia misji i materiały na minutę dla podobnego wyposażenia, z apteczkami i bez nich.

### Przechodniość całej kampanii przed zmianą wytrzymałości

Tu włączono ponowienia po wyczerpaniu żyć, bez nagród. Zespół składał się ze Szturmowca, Medyka i Tytana. Licznik zgonów dotyczy sterowanego automatycznie pierwszego pilota. W każdym przebiegu wymagano trzech kolejnych odblokowań, wejścia na arenę, realizacji zadań, lądowania i startu statku. Zaliczenie trasy potwierdza przechodniość przy dodatkowych odrodzeniach.

| Mapa | Punkty w kolejności | Zgony pilota |
|---|---|---:|
| 1 | 1 → 2 → 3 | 4 |
| 2 | 1 → 2 → 3 | 4 |
| 3 | 1 → 2 → 3 | 8 |
| 4 | 1 → 2 → 3 | 7 |
| 5 | 1 → 2 → 3 | 8 |
| 6 | 1 → 2 → 3 | 10 |
| 7 | 1 → 2 → 3 | 12 |
| 8 | 1 → 2 → 3 | 12 |
| 9 | 1 → 2 → 3 | 11 |
| 10 | 1 → 2 → 3 | 21 |
| 11 | 1 → 2 → 3 | 14 |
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
- Oddzielna próba wymusza śmiertelne trafienia, także podczas rozłączenia. Obejmuje początek mapy, podstawiony testowy punkt odrodzenia oraz przekazanie sterowania po trzech śmierciach. W teście wypłat podstawiono trzy zaliczone etapy. Dwukrotne rozliczenie dało jedną zapisaną skrzynię i dwie osobne wypłaty w pamięci. Przy dobrowolnym wyjściu i przy końcu okna powrotu test potwierdził brak skrzyni i zapisaną blokadę 180 sekund. Upływ 30 sekund zasymulowano zegarem reguł.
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
