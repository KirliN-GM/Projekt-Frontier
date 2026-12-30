# C10 – wyposażenie i apteczki w kooperacji UE

## Zakres

Lokalne próby korzystają z odrębnych procesów UE dla serwera i każdego gracza. Włączają reguły walki C10 na trasie C11, opcjonalnie z rejestrem lobby C13. Dotyczy to wyłącznie izolowanych profili testowych w edytorze. Nie podłączono produkcyjnej usługi przechowującej wyposażenie graczy ani prywatnych zapisów z telefonu.

Parametr `-GearTier` w `Tools/CheckC11.ps1` i `Tools/CheckC13Mission.ps1` przyjmuje następujące wartości.

| Wartość | Zestaw |
|---|---|
| -1 | Dotychczasowy test kontrolny z klasą bazową i uproszczonym leczeniem |
| 0 | Profil B7 na poziomie 1, broń startowa i dwie części pancerza |
| 1 | Profil B7 na poziomie 15, broń klasy, sześć części pancerza, dwa moduły i talenty |
| 2 | Naprzemienne zestawy 0 i 1 według miejsca przydzielonego na serwerze |

Skrypty ustawiają `-FrontierGear` oraz `-FrontierGearTier=N` dla wszystkich procesów w danej misji, również po restarcie. `-Full` zachowuje pełne HP i pancerz przeciwników, wyłącza próbną śmierć i skróty stosowane w szybkim przebiegu.

## Reguły i odzyskiwanie

Serwer tworzy osobny obiekt `UFrontierCareer` w pamięci, przypisuje go do właściciela miejsca, zakłada przedmioty z katalogu i sprawdza poprawność zestawu. Oblicza parametry za pomocą `ApplyLoadout`. W walce wykorzystuje m.in. HP, pancerz, obrażenia, zasięg, szybkostrzelność, magazynek, przeładowanie, szybkość ruchu oraz czas działania i odnowienia umiejętności. Dwie osoby tej samej klasy mają oddzielne zapasy. Identyczność wyliczonych statystyk na klientach i serwerze sprawdza suma kontrolna. Autoryzacja nadal wymaga przypisanego miejsca i dowodu powrotu.

Na każdą misję gracz otrzymuje 2 + 2 małe apteczki i 1 dużą. Automatyczny klient w walce próbuje się leczyć poniżej 53% HP, oszczędzając dużą apteczkę do 25% HP bądź wyczerpania małych. Zgłasza numer kieszeni oraz ostatni widoczny stan zapasu. Serwer sprawdza stan gracza, dostępność, aktualność żądania i dwusekundową przerwę. Wywołuje `SpendKit` z kolejnym numerem akcji, sprawdza rzeczywiste leczenie 50% lub 80% i odmowę ponownego rozliczenia. Nie zmieniano bazowych obrażeń ani przeżywalności klas.

Punkt kontrolny obejmuje rodzaj zestawu, jego sumę kontrolną, trzy salda, HP, amunicję i czas oczekiwania na następne leczenie. Wydatek wymusza zapis przy najbliższym kroku misji. Odtworzenie odbudowuje liczniki na osobnej zmiennej HP, bez ponownego leczenia postaci. Odtwarzane są salda i numer ostatniego wydatku. Historia kolejności użycia kieszeni nie jest utrwalana.

## Sprawdzenie

Test automatyczny `Frontier.Data.LinkedGear` obejmuje po dwa zestawy dla każdej z sześciu klas. Sprawdza wyposażenie w profilu testowym, martwą i zdrową postać, nieprawidłową kieszeń, stary stan i powtórzenie wejścia, leczenie, limit HP, wyczerpanie, izolację trzech kont, odzyskanie stanu, rozbieżności sum i zapasów oraz kolejny wydatek po restarcie.

Przykładowe wywołania w PowerShell 7.4 z katalogu projektu UE.

```powershell
./Tools/CheckC11.ps1 -Map 1 -Party 3 -GearTier 1 -Full
./Tools/CheckC13Mission.ps1 -Map 1 -Party 2 -TeamRoles 2,4 -GearTier 1 -Full
./Tools/CheckC13Mission.ps1 -Map 1 -Party 3 -SameClass -GearTier 2 -Scenario Restart -PersistDirectory
```

W logach `FRONTIER_GEAR EQUIP` podaje parametry użyte w walce, `SPEND` oznacza faktyczne użycie, zaś `PASS` zamyka audyt sald i powtórzeń. Suma zużycia i zapasu musi wynosić pięć na każde miejsce. `spent=0` potwierdza tylko zachowanie zapasów. Do potwierdzenia leczenia w konkretnej misji konieczny jest dodatni licznik. Wyniki pojedynczych misji nie są miarą balansu klas ani testem internetowym.

## Wyniki z 30 grudnia 2026

W przebiegu zapisanym w `Saved/WindowsQA/Frontier13/secondAuto/test.log` wszystkie 57 testów zakończyło się pomyślnie, w tym `Frontier.Data.LinkedGear`. W tym jednym teście potwierdzono 40 użyć apteczek w czterech składach po trzy osoby. Po dziewięciu wydatkach każdego składu odtworzono stany kont i sprawdzono kolejny wydatek. Był to test w pamięci, bez restartu procesu UE.

W pełnej misji na mapie 1 z trwałym rejestrem lobby serwer zatrzymał się na etapie drugim i przywrócił oba miejsca. Medyk używał Volta, Tytan Ramparta. Po ponownym połączeniu Tytan zużył małą apteczkę, odzyskując HP z 96,3 do limitu 184,8. Serwer odrzucił powtórzenie akcji. Oba procesy klientów i serwer zakończyły misję z sumą `51FF7B4B`, jednym wydatkiem i dziewięcioma pozostałymi apteczkami. Wypłacono dwie nagrody. Nie potwierdza to odtworzenia wydatku sprzed tej awarii, ponieważ przed restartem nie zużyto apteczek.

Logi tego przebiegu znajdują się w `Saved/C11_77fadc69` oraz `Saved/WindowsQA/Frontier13/mA.txt`.

### Powtórzenie przy faktycznym zużyciu apteczki

W dwóch kolejnych pełnych próbach na mapie 1 z Technikiem i Tytanem zatrzymano proces serwera po wydaniu małej apteczki. W drugiej próbie zatrzymano również katalog. Przed awarią Tytan miał 88,2 HP i odzyskał 92,4 HP. Po powrocie w trzecim etapie serwer odtworzył jeden wydatek. Druga apteczka wyleczyła go z 96,3 do 184,8 HP. Z dziesięciu pozycji zostało osiem. Każda próba zakończyła się dwiema nagrodami. Sumy stanu to odpowiednio `76A3E54D` i `76190B34`.

Na mapie 3 w pełnej misji zagrali Medyk, Technik i Tytan. W próbie kontrolnej nie wydali apteczek, a cztery procesy zgłosiły sumę `6325E665`. W krótszych próbach na mapie 21 obsłużono pozostałe trzy klasy z naprzemiennymi zestawami. Szczegóły znajdują się w [raporcie](QA-0113.md).
