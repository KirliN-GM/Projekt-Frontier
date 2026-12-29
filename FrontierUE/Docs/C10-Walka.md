# C10 · Wspólna walka i lądownik Kestrel 07

28.12.2026 · Unreal Engine 5.9 · Windows Development · jeden komputer

Aktualizacja z 29.12.2026 obejmuje [pojedynki 1v1, nowe głosy, beczki i płomienie](C10-Pojedynek.md). Poniższe wyniki opisują wcześniejszą serię z 28 grudnia.

## Jak zagrać

Otwórz `Builds/Windows/Frontier.exe`, wybierz **PvE → PvE / PvP · Prototyp na jednym PC**, mapę, kanał i liczbę osób. Po utworzeniu meczu uruchom dla kolejnych miejsc osobne lokalne profile, zgodnie z [instrukcją](Plan-kooperacji.md#drugi-gracz-na-tym-samym-komputerze). Dla przykładowego meczu dwóch osób na mapie 1 i kanale 1 drugi profil z Technikiem można uruchomić z folderu FrontierUE poleceniem `./Tools/StartLocalPilot.ps1 -Seat 2 -Map 1 -Channel 1 -Party 2 -Class 3`. Wejście trafia do aktywnego okna. Dla testów bez drugiej osoby skorzystaj z poniższego skryptu.

WASD porusza postacią. Q/E lub prawy przycisk myszy zmienia kierunek. Lewy przycisk lub spacja strzela. Klawisz C lub przycisk u dołu po prawej uruchamia zdolność. Esc otwiera stan meczu, a pozostałe osoby mogą dalej walczyć. W menu gracz jest podatny na trafienia. Po wyczerpaniu żyć Q/E wybiera żywego sojusznika do obserwacji.

## Co rozstrzyga serwer

- PvE ma trzy potyczki po jednym wzmocnionym dowódcy i dwóch strażników oraz bossa mapy. Potyczka rozgrywa się przy punkcie lądowania. Serwer korzysta z danych kampanii i skali 140% lub 170% dla HP i pancerza. Dowódca fali zachowuje dodatkowy mnożnik 1,25. Bez zmiany liczby przedmiotów.
- Każdy klient podaje zamiar ruchu, kierunek, spust, aktywację i stan menu. Serwer sprawdza właściciela, kolejność i parametry, przelicza amunicję, przeładowanie, odnowę, obrażenia, pancerz i życia. Trafienia graczy w jednym kroku są sumowane przed zniszczeniem celu.
- Wspólna beczka przy lądowisku ma 50 HP. Od 29 grudnia obowiązują promienie 7,70 m dla paliwa i 9,20 m dla plazmy oraz 500 obrażeń przed redukcją. Obrażenia wymagają widoczności celu. Serwer pamięta częściowe uszkodzenia. Klienci otrzymują trwałą maskę zniszczeń do 64 pozycji na mapę i odtwarzają efekt raz. Dane map muszą mieć identyczną kolejność po obu stronach.
- Medyk pozostawia pole o promieniu 10 m. Dron Technika porusza się wraz z nim. Wsparcie wymaga żywego sojusznika, odpowiedniej wysokości i drożnej linii działania. Pola leczenia nie mnożą efektu, a ochrona korzysta z mocniejszej redukcji. Zwiadowca ma kamuflaż, Szturmowiec wzmocnienie i sprint, Tytan szarżę i ochronę, Taran przeładowanie i premię z bliska. Zachowano różnice klas.
- Wyświetlane są oznaczenia wrogich ataków, paski HP i pancerza, stan broni i umiejętności. Dla bossa dodano odstęp podczas podejścia i szarży, aby nie przykrywał modeli graczy na starcie.

## Pomiary z 28 grudnia

Każdy wiersz obejmuje oddzielny proces serwera oraz oddzielny proces na każdego gracza. Skrypt sprawdza tożsamość miejsca, komplet rozliczeń, zgodność skrótów stanu finałowego i przebieg walki. W każdym starciu PvE wymagano przynajmniej dwóch trafiających w tej samej salwie osobno dla beczki i bossa, jednego wybuchu beczki, jednej śmierci bossa i dodatnich efektów obu rodzajów wsparcia.

| Próba | Mecze zgodne | Rozliczenia | Trafienia podczas otwartego statusu |
|---|---:|---:|---:|
| PvE 2 osoby, mapy 1–15, krótsze starcia | 15/15 | 30 | 138 |
| PvE 3 osoby z Taranem, mapy 1–15, krótsze starcia | 15/15 | 45 | 308 |
| PvE ze Zwiadowcą, mapa 1, pełna wytrzymałość | 1/1 | 3 | 13 |
| PvE z Tytanem, mapa 11, krótsze starcie | 1/1 | 3 | 43 |
| PvP 3v3 i 5v5, mapa 4 | 2/2 | 16 | 136 |

W pełnej próbie na mapie 1 Regent miał 16 427,1 HP i 5 162,9 pancerza. Drużyna poniosła sześć śmierci, jeden pilot wykorzystał wszystkie życia. Po zwycięstwie odnotowano trzy rozliczenia. Serwer i klienci zakończyli próbę ze skrótem `96F3B9CE`. Próba obejmowała 89,5 s wraz z uruchomieniem procesów. Wynik innego przebiegu może mieć inny skrót.

Testowe klienty mierzą automatycznie. W izolowanych próbach serwer synchronizuje pierwszą salwę i otwarcie walki z bossem oraz podaje kontrolny impuls 28 obrażeń do sprawdzenia wsparcia. Krótsze próby ograniczają sumę HP i pancerza do 210 dla strażnika, 410 dla dowódcy i 1850 dla bossa. W meczu z menu tych ułatwień ani impulsu nie ma. W PvP strzelała drużyna A, zdolności używały obie. Próby sprawdzają logikę serwera i klienta, nie mierzą zbalansowania meczu graczy.

Dodatkowo sprawdzono granicę 1000 i 1001 cm, różnicę wysokości 146 cm, przeciwnika w polu, wyłączonego i martwego odbiorcę, dwa pola tego samego typu oraz przemieszczenie źródła. W 15 jednoprocesowych audytach świata UE sprawdzono 515 obiektów, w tym 292 wybuchowe, także po ponowieniu informacji o zniszczeniu. Próby autorytetu przeszły dla wszystkich sześciu klas na mapach 1, 11 i 15, powtórny odbiór wyniku na mapie 2, testy danych i mechanik 92/92.

## Kestrel 07

Dodano szczegóły osłon silników, dysz, podwozia, rampy, oznaczenie 07 i detale kadłuba. Cztery strugi zmieniają długość, rozchylenie i jasność niezależnie, zgodnie z położeniem dysz i ciągiem. Strumień wznieca pył zależny od nawierzchni. Przy wyjściu postaci efekt słabnie w osi kamery. Lądownik w bazie Ares korzysta z nowych detali.

Zweryfikowano 135 kadrów w serii 15 map i 10 w osobnej próbie lądowania oraz startu na mapie 11. Geometria dodatkowych detali ma 5392 trójkąty. Cztery strugi mają łącznie 2480 trójkątów. Limit kłębów to 92 w wariancie mobilnym i 148 na wysokich ustawieniach. Na mapie 11 przy starcie zarejestrowano 83 aktywne obłoki. Nie wykonano pomiaru na telefonie.

## Odtworzenie testów

Polecenia dla PowerShell w katalogu FrontierUE. Próby tworzą oddzielne profile testowe.

```powershell
./Tools/CheckC10.ps1 -Maps 1 -Through 15 -Party 2,3 -ThirdPilot 5
./Tools/CheckC10.ps1 -Maps 1 -Party 3 -ThirdPilot 0 -FullEncounter -Render
./Tools/CheckC10.ps1 -Maps 11 -Party 3 -ThirdPilot 4 -Render
./Tools/CheckC10.ps1 -Maps 4 -Party 6,10
foreach ($map in 1..15) { ./Tools/CheckRescue.ps1 -Map $map -Roles 1 -Audit }
./Tools/CheckRescue.ps1 -Map 11 -Roles 1 -Transport
./Tools/CheckSkies.ps1 -Flights
./Tools/CheckLink.ps1 -Maps 2 -Party 3 -Replay
./Tools/CheckAuthority.ps1 -Mode Combat -Maps 1,11,15 -Pilots 0,1,2,3,4,5 -Seats 3
```

## Granice obecnego etapu

Szacuję C10 na 89%. Wspólna walka, obsługa statusu i wsparcie są sprawdzone lokalnie. Brakuje dłuższych prób z ludźmi, pełnej wytrzymałości na mapach 2–15 i odwzorowania lotu pocisków AI. Ostrzał SI jest rozliczany kierunkowo po ostrzeżeniu, a odrzut szarży działa od razu. Używane są podstawowe zestawy klas. C11 obejmuje trasę misji, wyposażenie z kariery, wspólny transport i odzyskiwanie sesji. W tym etapie nie badano gry przez internet, utraty pakietów ani wydajności na urządzeniu Android.
