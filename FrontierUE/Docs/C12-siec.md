# C12 • Jakość połączenia w kooperacji

## Najważniejsze wyniki

W bieżącym module UE ukończono 50 z 50 lokalnych misji. Zestaw podstawowy obejmuje 20 map w grze na dwie i trzy osoby. Dwie dodatkowe serie obejmują po pięć misji na mapach 17–21 z trzema klientami. Pierwsza ponownie sprawdza poprawkę dojścia do terminalu, druga wymusza długie przerwy w łączności.

| Pomiar | Cała kampania | Powtórzenie 17–21 | Długie przerwy 17–21 | Razem |
|---|---:|---:|---:|---:|
| Misje w procesach UE | 40 | 5 | 5 | 50 |
| Odrębne porównania stanów | 22 154 | 2 967 | 5 080 | 30 201 |
| Rozbieżności | 0 | 0 | 0 | 0 |
| Skuteczne wznowienia | 80 | 10 | 10 | 100 |
| Osobiste nagrody | 100 | 15 | 15 | 130 |
| Dodatkowe odtworzenia dostawy stanu | 480 | 60 | 60 | 600 |

Spośród 32 064 próbek ciągłego ruchu 2328 wymagało korekty większej niż 1 cm. Żadna nie przekroczyła metra. Największa korekta wyniosła 91,93 cm. Powrót do gry od chwili wznowienia obsługi transportu zajął maksymalnie 476 ms. Dane wraz z parametrami procesów, bez nazw kont ani kluczy sesji, zawiera [C12-pomiary.json](C12-pomiary.json).

## Co jest testowane

Każda misja działa w trzech albo czterech oddzielnych procesach Unreal Editor 5.9. Jeden proces prowadzi rozgrywkę, a dwa lub trzy kolejne obsługują klientów. Używają różnych profili testowych, wspólnej skrzynki wyników dla danego uruchomienia i datagramów UDP kierowanych wyłącznie na 127.0.0.1. Test nie wymaga telefonu ani instalowania gry. Nie korzysta z publicznego serwera.

Rozgrywka zawiera potwierdzenie gotowości, lądowanie, trzy etapy, zmianę piętra, śmierć i odrodzenie przy punkcie kontrolnym, bossa, ewakuację i przyznanie każdej osobie jej własnej nagrody. Domyślna próba skraca czas sekwencji oraz walkę. Sprawdzanie wcześniejszych zapisów C11 obejmuje zgodność wyników u wszystkich graczy, jednorazowe przyznanie łupu, tożsamość klasy i profilu, liczbę śmierci, próby ponownego odebrania skrzyni oraz zamknięcie oczekujących roszczeń. Pozostawiono mapę 16 do testów archiwalnych poza kolejką misji.

## Jak odtwarzać próby

W katalogu FrontierUE, po zbudowaniu modułu edytora, można uruchomić poniższe polecenia w PowerShell. Każde uruchomienie tworzy osobny katalog danych QA pod Saved. Nazwę katalogu należy pobrać z końcowego wiersza wyniku. Nie wolno używać do tych prób profilu gracza.

```powershell
.\Tools\CheckC11.ps1 -Map 1 -Through 21 -Party 2 -Quality -ProfileOffset 5 -Port 31921
.\Tools\CheckC11.ps1 -Map 1 -Through 21 -Party 3 -Quality -ProfileOffset 5 -Port 32021

# Ten sam profil dla wybranego wycinka kampanii
.\Tools\CheckC11.ps1 -Map 17 -Through 21 -Party 3 -Quality -Rtt 200 -Loss 5 -Jitter 25

# Kontrola bez celowego rozłączania i bez zmian parametrów
.\Tools\CheckC11.ps1 -Map 17 -Party 2 -Quality -Rtt 0 -Loss 0 -Jitter 0 -Steady
```

Polecenie TestC12Results.ps1 z parametrem -Suites przyjmuje tablicę nazw katalogów C11_XXXXXXXX z Saved. Z opcją -RequireCoverage weryfikuje pełną macierz pokrycia map i wymaganych profili bazowych w obu liczebnościach drużyny. Ponownie analizuje zapisane pliki, bez uruchamiania UE. W wyniku powstają następujące pliki.

- channels.csv zawiera parametry wszystkich instancji klientów i serwera.
- resume.csv zawiera czasy przerwy, odzyskania pierwszego prawidłowego stanu oraz ich sumę.
- replay.csv obejmuje 12 wariantów dostarczania kopii stanu dla każdej misji.
- network-summary.csv w pierwszym badanym katalogu zestawia wyniki map dla całego wybranego zbioru.

## Metoda

1. Klient i serwer symulują opóźnienie na wyjściu, bez usypiania wątku gry. Każdy kierunek dodaje połowę RTT i niezależną składową losową o rozkładzie jednostajnym ±25 ms dla 60, 120 i 200 ms RTT. Dla 0 ms jitter wynosi 0. Prawdopodobieństwo zgubienia datagramu w dowolnym kierunku wynosi odpowiednio 0%, 1% albo 5%. Profile rotują według kolejności mapy i liczebności zespołu. Kolejka mieści do 256 pakietów, przetwarza je według terminu dostarczenia i dopuszcza zmianę kolejności. Błąd zapisu lub przepełnienie kolejki oznacza niezaliczenie.
2. Przy pierwszym terminalu drugi gracz traci transport na co najmniej 900 ms. Następnie uzyskuje nowe lokalne gniazdo i wraca na swoje miejsce z potwierdzeniem uprawnień. Do drugiego terminalu jego połączenie ma przynajmniej 120 ms RTT, 1% strat i ±35 ms zmiennego opóźnienia w każdym kierunku. Pozostali grają dalej. Przy następnym terminalu próba wstrzymuje obsługę sesji tego klienta na co najmniej 1550 ms, po czym odnawia transport i wraca do profilu bazowego. Serwer sprawdza bezczynność pilota po 300 ms ciszy, oba powroty i czas poniżej 30 sekund. To symulacja przerw w połączeniu i zatrzymania obsługi gry. Nie mierzy działania modemu, przełączenia karty sieciowej ani cyklu życia Androida.
3. Dla różnych numerów stanu serwer sprawdza zwróconą przez klienta sumę kontrolną wszystkich wierszy graczy i przeciwników. Rozbieżność powoduje niezaliczenie. Dodatkowa kontrola na końcu misji porównuje także zadania, wynik, zniszczone obiekty i sesję. Sumy służą wyłącznie do wykrywania rozbieżności w testach. Nie uwierzytelniają klientów.
4. Błąd pozycji to odległość w centymetrach pomiędzy predykcją własnego ruchu a otrzymanym stanem przed korektą. Ujęto tylko stany w trakcie życia, z pominięciem przejazdu windą, zmian etapu, śmierci i odrodzenia. Korekty liczone są od przekroczenia 1 cm. Duże korekty liczone są od przekroczenia metra. Skoki, uniki i szybkie zmiany kierunku pozostają w próbce. P95 to wartość, której nie przekracza co najmniej 95% próbek danego klienta. W zestawieniu każdej mapy pokazano najgorszy taki wynik w drużynie.
5. Czas otrzymania potwierdzenia wejścia obejmuje oba kierunki, harmonogram cykli UE i oczekiwanie na wysłanie stanu. Może być większy od zadanej wartości RTT. Szybkość transmisji w KiB/s to suma wysłanego i odebranego ładunku aplikacji podzielona przez czas pomiaru, bez nagłówków IP i UDP. Uwzględnia ruch kontroli dostępu generowany przez automatycznych klientów. Średnia dla klienta jest ważona czasem, obejmuje oczekiwanie na połączenie i zakończenie sesji. Próbki pamięci co 250 ms dotyczą całego procesu edytora z NullRHI i obejmują pozostałe zasoby gry. Nie są prognozą poboru pamięci na Androidzie. Pomiary nie obejmują krótszych skoków między próbkami. W liczniku wysłanych bajtów są też datagramy przekazane do systemu operacyjnego, gdy odbiorca miał wyłączone gniazdo. Licznik strat obejmuje jedynie pakiety usunięte bezpośrednio przez symulator.
6. Po misji UE dodatkowo odtwarza ślad pozycji i sum kontrolnych wyprodukowanych przez serwer w 12 profilach połączenia. Mierzy czas dostawy, różnicę położenia względem serwera w chwili dostawy, pomijanie nieaktualnych stanów oraz ponowienie brakującego wyniku. To odtworzenie wysyłki stanu z tej samej rozgrywki. Nie wywołuje ponownie sterowania, walki lub losowania przedmiotów. Osobny test Frontier.Data.C12Channels sprawdza na sygnale syntetycznym powtarzalność generatora, rozkład strat, granice jittera, porządek pakietów, wznowienia oraz wykrycie celowo zmienionego stanu.

## Poprawki

- Krótkie naciśnięcie apteczki, uniku lub skoku może zostać ponownie wysłane do pierwszego potwierdzenia, maksymalnie przez 220 ms. Blokady serwera są dłuższe. Bufor jest czyszczony podczas pauzy, po śmierci, po przejściu windą i przy ewakuacji.
- Po wznowieniu z nowego gniazda serwer uwzględnia bieżący licznik umiejętności klienta. Sam powrót nie powoduje ponownego rzucenia poprzedniej umiejętności.
- W pierwszym teście trzech klientów na mapie 17 jeden pilot zatrzymał się 2,64 m przed ostatnim terminalem. Weryfikacja drogi do terminalu obejmuje teraz osobno każdą czynną postać. Sterownik testowy szuka też możliwego obejścia przeszkody. Porusza się wyłącznie zwykłymi poleceniami ruchu, bez zmiany położenia z pominięciem kolizji.
- Mapy 17–21 zachowują własne numery w transmisji. Identyfikator strony bossa wynika ze wspólnej tabeli kampanii. Wariant 16 pozostaje wyłączony z wyboru oraz przejścia między misjami.

## Wyniki z 29 grudnia 2026

Końcowa próba z przesunięciem profili o 5 obejmuje 40 misji w 2 seriach. Dwie liczebności zespołu przeszły pełną kampanię 1–15 i 17–21. Serwer porównał 22154 różnych potwierdzonych stanów klientów. Nie było rozbieżności, brakujących nagród ani podwójnych przyznań. Każdy z 100 uczestników otrzymał jedną nagrodę za misję. Wszystkie 80 powroty nastąpiły w terminie. Po wznowieniu obsługi gry mediana oczekiwania na aktualny stan wynosiła 200 ms, P95 wynosiło 300 ms, a najdłuższe oczekiwanie 476 ms. Najdłuższa przerwa łącznie z czasem celowego wyłączenia transportu trwała 1875 ms.

Na 22896 próbek ciągłego ruchu przypadło 1719 korekt powyżej centymetra, w tym 0 powyżej metra. Największa różnica wyniosła 91,93 cm. Maksymalne P95 dla pojedynczego gracza to 39,25 cm. Odnotowano 1290 strat celowo zasymulowanych na 70384 oferowanych datagramów, 140 odrzuconych datagramów z kolejki przy zmianie transportu oraz 25 odrzuconych starszych stanów na klientach. W 480 dodatkowych odtworzeniach przesyłania stanu serwera do klientów uzyskano zgodność końcową bez dodatkowych ponowień.

Seria na wcześniejszej wersji, przed dopracowaniem klasyfikacji windy, objęła oddzielnie 30 przejść map 1–15, 75 nagród, 60 udanych powrotów i 16 337 zgodnych porównań stanów. Nie wliczono jej do pomiarów ruchu, ponieważ przy ostatnim pasażerze znacznik windy znikał w tej samej klatce, w której rozpoczynała się walka z bossem. Ruch windy był błędnie liczony jako duża korekta. Końcowa seria rozpoznaje tę zmianę po przejściu do fazy bossa i obejmuje inny rozkład profili opóźnień.

### Porównanie bazowych profili połączenia

Wiersz przedstawia grupę misji z zadanym profilem bazowym. Podczas symulowanego przejścia na LTE drugi klient ma dodatkowe zakłócenia. Nie należy traktować tych wyników jako pomiarów izolowanej linii o stałym parametrze. Podano największe P95 korekty i potwierdzenia wśród klientów oraz najdłuższe oczekiwanie na powrót w grupie.

| RTT ms | Straty % | Misje | Stany | Różnice | P95 cm | ACK P95 ms | Powrót ms |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | 0 | 4 | 2240 | 0 | 0,12 | 200 | 225 |
| 0 | 1 | 3 | 1670 | 0 | 0,09 | 200 | 225 |
| 0 | 5 | 3 | 1497 | 0 | 0,06 | 200 | 275 |
| 60 | 0 | 3 | 1650 | 0 | 22,32 | 200 | 250 |
| 60 | 1 | 4 | 2200 | 0 | 22,46 | 200 | 250 |
| 60 | 5 | 3 | 1528 | 0 | 13,29 | 200 | 225 |
| 120 | 0 | 3 | 1699 | 0 | 26,28 | 225 | 200 |
| 120 | 1 | 4 | 2148 | 0 | 26,49 | 225 | 250 |
| 120 | 5 | 3 | 1545 | 0 | 26,26 | 225 | 476 |
| 200 | 0 | 3 | 1834 | 0 | 39,25 | 300 | 350 |
| 200 | 1 | 4 | 2397 | 0 | 26,30 | 300 | 300 |
| 200 | 5 | 3 | 1746 | 0 | 26,53 | 300 | 400 |

### Zespół 2-osobowy

Profil wskazuje bazowe RTT w ms i stratę w procentach. Korekty to liczba przekroczeń 1 cm. P95 to najgorszy wynik klienta w cm. Łącze podaje średnią dla klienta w KiB/s. LTE i powrót po uśpieniu liczone są od wznowienia obsługi transportu w ms. RAM to najwyższa odczytana pamięć procesu oraz wzrost wobec pierwszej próbki w MiB.

| Mapa | Profil | Stany | Korekty | P95 | Maks. cm | Łącze | LTE | Powrót | RAM |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 60/1 | 514 | 30 | 11,24 | 44,94 | 7,13 | 175 | 125 | 1795 / +196 |
| 2 | 120/1 | 505 | 41 | 13,10 | 44,99 | 11,88 | 250 | 175 | 1822 / +4 |
| 3 | 200/1 | 563 | 45 | 22,48 | 39,38 | 11,90 | 225 | 300 | 1827 / +2 |
| 4 | 0/5 | 455 | 5 | 0,02 | 52,51 | 11,34 | 200 | 50 | 1828 / +1 |
| 5 | 60/5 | 480 | 36 | 13,29 | 52,50 | 11,71 | 225 | 150 | 1830 / +1 |
| 6 | 120/5 | 481 | 45 | 13,13 | 47,07 | 11,69 | 225 | 200 | 1831 / +1 |
| 7 | 200/5 | 516 | 47 | 26,31 | 45,74 | 11,43 | 250 | 275 | 1835 / +2 |
| 8 | 0/0 | 533 | 3 | 0,02 | 13,19 | 12,18 | 225 | 50 | 1837 / +1 |
| 9 | 60/0 | 504 | 36 | 13,10 | 39,36 | 12,02 | 225 | 150 | 1838 / +1 |
| 10 | 120/0 | 532 | 45 | 26,24 | 52,54 | 12,16 | 200 | 175 | 1839 / +2 |
| 11 | 200/0 | 577 | 47 | 22,41 | 45,04 | 12,21 | 275 | 275 | 1840 / +2 |
| 12 | 0/1 | 494 | 5 | 0,02 | 13,12 | 12,07 | 225 | 75 | 1839 / +2 |
| 13 | 60/1 | 500 | 33 | 11,27 | 52,53 | 11,93 | 200 | 100 | 1841 / +2 |
| 14 | 120/1 | 503 | 34 | 13,07 | 45,02 | 11,88 | 250 | 200 | 1843 / +1 |
| 15 | 200/1 | 548 | 45 | 22,45 | 52,53 | 11,89 | 250 | 300 | 1844 / +1 |
| 17 | 0/5 | 476 | 5 | 0,03 | 13,15 | 11,52 | 275 | 50 | 1845 / +1 |
| 18 | 60/5 | 488 | 33 | 11,29 | 56,31 | 11,53 | 174 | 150 | 1847 / +1 |
| 19 | 120/5 | 541 | 36 | 13,14 | 65,63 | 11,53 | 476 | 200 | 1852 / +1 |
| 20 | 200/5 | 579 | 43 | 13,15 | 91,93 | 11,68 | 400 | 300 | 1854 / +2 |
| 21 | 0/0 | 516 | 8 | 0,03 | 22,48 | 12,16 | 150 | 25 | 1856 / +1 |

### Zespół 3-osobowy

Profil wskazuje bazowe RTT w ms i stratę w procentach. Korekty to liczba przekroczeń 1 cm. P95 to najgorszy wynik klienta w cm. Łącze podaje średnią dla klienta w KiB/s. LTE i powrót po uśpieniu liczone są od wznowienia obsługi transportu w ms. RAM to najwyższa odczytana pamięć procesu oraz wzrost wobec pierwszej próbki w MiB.

| Mapa | Profil | Stany | Korekty | P95 | Maks. cm | Łącze | LTE | Powrót | RAM |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 0/0 | 598 | 11 | 0,12 | 31,86 | 8,82 | 200 | 75 | 1796 / +195 |
| 2 | 60/0 | 552 | 66 | 22,32 | 52,64 | 13,19 | 250 | 100 | 1820 / +4 |
| 3 | 120/0 | 589 | 77 | 26,28 | 52,51 | 13,69 | 175 | 175 | 1823 / +2 |
| 4 | 200/0 | 636 | 78 | 39,25 | 53,08 | 13,08 | 350 | 300 | 1825 / +1 |
| 5 | 0/1 | 598 | 16 | 0,05 | 33,70 | 13,53 | 175 | 50 | 1826 / +1 |
| 6 | 60/1 | 579 | 66 | 22,46 | 42,64 | 13,06 | 200 | 125 | 1826 / +1 |
| 7 | 120/1 | 567 | 74 | 26,49 | 53,10 | 13,10 | 150 | 125 | 1829 / +1 |
| 8 | 200/1 | 657 | 81 | 26,27 | 65,61 | 13,03 | 300 | 250 | 1829 / +2 |
| 9 | 0/5 | 566 | 6 | 0,06 | 13,06 | 12,66 | 225 | 75 | 1832 / +1 |
| 10 | 60/5 | 560 | 51 | 13,17 | 45,01 | 12,64 | 225 | 100 | 1832 / +1 |
| 11 | 120/5 | 523 | 63 | 26,26 | 56,26 | 12,40 | 175 | 275 | 1834 / +2 |
| 12 | 200/5 | 651 | 84 | 26,53 | 52,52 | 12,76 | 300 | 300 | 1837 / +2 |
| 13 | 0/0 | 593 | 9 | 0,04 | 13,13 | 13,28 | 200 | 25 | 1838 / +2 |
| 14 | 60/0 | 594 | 48 | 13,12 | 44,94 | 13,11 | 150 | 75 | 1839 / +1 |
| 15 | 120/0 | 578 | 71 | 26,26 | 52,50 | 13,19 | 175 | 200 | 1840 / +1 |
| 17 | 200/0 | 621 | 80 | 26,27 | 52,49 | 13,03 | 250 | 275 | 1841 / +1 |
| 18 | 0/1 | 578 | 14 | 0,09 | 33,75 | 13,17 | 200 | 25 | 1842 / +1 |
| 19 | 60/1 | 607 | 52 | 13,14 | 39,41 | 13,14 | 250 | 175 | 1847 / +1 |
| 20 | 120/1 | 573 | 65 | 26,26 | 45,01 | 13,04 | 150 | 175 | 1848 / +2 |
| 21 | 200/1 | 629 | 85 | 26,30 | 52,52 | 12,93 | 275 | 275 | 1849 / +1 |

### Zakres i powtarzalność

Próby są lokalne. Wyniki nie potwierdzają działania na fizycznym urządzeniu, na serwerze w internecie ani w systemie dobierania przeciwników. Tryby 1v1, 3v3 i 5v5 nie należą do tego przebiegu kooperacji. Na każdą parę mapa i liczebność przypada jeden profil bazowy w żywej misji oraz 12 profili odtworzenia. Wyniki dotyczą sprawdzonej wersji i warunków lokalnych. Nie pozwalają oszacować niezawodności publicznej usługi.

Polecenie weryfikujące lokalne katalogi końcowej serii po zakończeniu procesów UE.

```powershell
.\Tools\TestC12Results.ps1 -RequireCoverage -Suites C11_3c84e49a,C11_ec124664
```

W dodatkowej serii z trzema klientami rozpoczęto grę na mapie 17 po zmianie sposobu wyboru terminalu. Ukończono pięć kolejnych misji. Na mapie 17 serwer wybrał drogę po skosie, przesuwając punkt terminalu trzeciego etapu o 1,87 m w każdej osi od środka strefy. Wszyscy trzej gracze dotarli do windy. Wynik poprawki potwierdziły także pełna kampania i próba długich przerw.

~~~powershell
.\Tools\CheckC11.ps1 -Map 17 -Through 21 -Party 3 -Quality -ProfileOffset 5
.\Tools\TestC12Results.ps1 -Suites C11_2c3a2419
~~~

## Próba długich przerw na pięciu nowych mapach

W oddzielnej serii 5 misji zastosowano jednocześnie 200 ms RTT, 5% strat oraz jitter ±50 ms w każdym kierunku. Wymuszono 4,5 s utraty transportu i 24 s przerwy w obsłudze sesji. Sprawdzono zgodność z wynikami serwera oraz przyznanie łupów. Najdłuższe oczekiwanie na stan po otwarciu nowego gniazda wyniosło 350 ms. Całkowity czas najdłuższej przerwy to 24351 ms. W żadnym z 10 powrotów nie upłynęło 30 s. Wszystkie 5080 porównań stanów zakończyły się zgodnością, a gracze otrzymali 15 osobistych nagród. Zarejestrowano 0 korekt powyżej jednego metra na 6090 próbek. Największa różnica wyniosła 78,79 cm.

| Mapa | Porównania | P95 cm | Maks. cm | Oczekiwanie po zmianie łącza w ms | Oczekiwanie po wznowieniu w ms | P95 potwierdzenia w ms |
|---:|---:|---:|---:|---:|---:|---:|
| 17 | 1115 | 11,31 | 78,79 | 275 | 300 | 325 |
| 18 | 1074 | 13,08 | 65,61 | 275 | 350 | 325 |
| 19 | 895 | 26,30 | 67,49 | 250 | 300 | 325 |
| 20 | 928 | 26,26 | 63,84 | 325 | 250 | 325 |
| 21 | 1068 | 21,28 | 78,76 | 275 | 250 | 325 |

```powershell
.\Tools\CheckC11.ps1 -Map 17 -Through 21 -Party 3 -Quality -Rtt 200 -Loss 5 -Jitter 50 -OutageMs 4500 -SuspendMs 24000
.\Tools\TestC12Results.ps1 -Suites C11_99ea3d0c
```
