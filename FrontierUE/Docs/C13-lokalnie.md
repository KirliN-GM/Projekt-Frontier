# C13 · lokalne lobby, misja i rozliczenia

Pierwszy etap obejmuje katalog przed misją. Lokalna usługa uruchamia się pod adresem 127.0.0.1 z własną bazą SQLite w pamięci. Skrypt nie otwiera portu na interfejsie sieci lokalnej. Używa profili utworzonych na czas próby. Instalator na Androida nie zawiera usługi ani klienta diagnostycznego.

## Powtórzenie prób

Uruchom w PowerShell 7 z katalogu FrontierUE po kompilacji modułu FrontierEditor. [Opis protokołu, ograniczenia i procedura migracji](../Tools/C13/README.md).

~~~powershell
$python = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
& $python -B -m unittest discover -s Tools/C13 -v
.\Tools\CheckC13.ps1
~~~

Procedura uruchamia osobny serwer dla testu UE i zamyka go po próbie. Pusty profil testu automatycznego bez portu nie wystarcza do zaliczenia integracji. Skrypt wymaga potwierdzenia faktycznego wykonania operacji.

| Obszar | Kryterium |
|---|---|
| Konta | Fikcyjne profile, unikalny nick bez względu na wielkość liter, zgodna wersja, wygaszanie po 30 minutach, ponowne logowanie, wylogowanie i usunięcie. |
| Prywatność | W pokoju widać imiona i klasy. Na publicznej liście widać mapę, gospodarza, obsadę i kłódkę. Brak kodu i danych dostępowych w wynikach wyszukiwania. |
| Zaproszenia | Zaproszenie wygasa po 120 sekundach. Gospodarz może zaprosić po nazwie, z grona znajomych albo gildii. Odbiorca może wejść bez PIN. |
| PIN | Trzy cyfry z zachowaniem zer na początku. Po trzech błędach konta lub dziesięciu błędach w pokoju w ostatnich 60 sekundach usługa ogranicza kolejne próby. |
| Współbieżność | Osiem klientów próbuje zająć jedno miejsce. Osobno pięć próbuje zarejestrować ten sam nick. W każdej próbie dokładnie jeden wygrywa. |
| UE | Cztery konta, trzech uczestników na mapie 15, zgodność kolejności, ról, limitu miejsc, zmiany składu, zaproszenia i praw gospodarza z regułami FFrontierSquad. |

Pierwszy test UE porównuje model drużyny z katalogiem. Druga grupa prób uruchamia również osobny serwer misji i klientów, zgodnie z opisem na końcu raportu.

## Decyzje przed pierwszą próbą z zewnątrz

1. **Środowisko**. Testy lokalne nie wymagają abonamentu. Do prób zamkniętych najpierw wydzielić osobną pulę kont i bazę danych. Proponowany pierwszy region to Europa Środkowa ze względu na polską grupę testową. Drugi region dobrać dopiero po pomiarach opóźnień.
2. **Tożsamość**. Ocenić logowanie platformowe Androida i usługę sesji współpracującą z serwerem autorytatywnym. Wybrać po teście odnowienia uprawnień, usunięcia konta, przeniesienia zapisu i wymuszonej aktualizacji klienta. Klucze powrotu z laboratorium nie służą do logowania graczy w internecie.
3. **Zapis**. Przypisać zapis v8 do konta po okazaniu dowodu własności. Import poprzedzić walidacją i próbą odtworzenia migawki. Konflikt rewizji kierować do rozstrzygnięcia zamiast sumować ekwipunek. Powtórna wysyłka tego samego wyniku misji musi zwracać dotychczasowe rozliczenie.
4. **Wycofanie**. Wstrzymać nowe sesje, pozwolić aktywnym dokończyć mecz, zamknąć zapisy, zachować migawkę i zweryfikować próbne odtworzenie w izolacji. Przywracać aplikację i schemat jako zgodną parę. Przed ponownym otwarciem porównać liczbę kont, rewizje, zaksięgowane nagrody i listę usuniętych kont. Test powrotu SQLite dotyczy wyłącznie fikcyjnych danych katalogu.
5. **Obserwacja i obsługa**. Liczyć błędy wejścia według kategorii, aktywne sesje, czas przydziału meczu i przerwane misje. W zgłoszeniu wystarczy identyfikator zdarzenia, wersja, przybliżony czas i opis. Nie dołączać kodów, kluczy, tokenów ani całego profilu. Oddzielić zgłoszenia nadużyć od pomocy w odzyskiwaniu konta. Ustalić retencję i ponawiać usuwanie po przywróceniu kopii.
6. **Koszty**. Do wyceny zebrać szczytową liczbę jednoczesnych graczy, średnie wypełnienie drużyn, liczbę misji na proces, minuty aktywności, transfer i miejsce na dane. Przy 90 osobach i średnio 2,5 gracza w lobby trzeba obsłużyć 36 misji. Z rezerwą 25% to 45 miejsc na misje. Przy trzech misjach na proces daje to 15 procesów. To przykładowy wariant obciążenia. Pomiar gęstości misji i ceny dostawcy pozostają otwarte. Do porównania ofert doliczyć bazę, logi, kopie, transfer wychodzący oraz tożsamość. Nie zamówiono żadnej usługi.
7. **Zakres społecznościowy**. Przed publikacją gildii dodać zgłaszanie, blokowanie i moderację, a także reguły przekazania własności. Handel i płatności pozostają poza tym prototypem.


## Pierwszy pomiar katalogu w wersji 0.1.12

30.12.2026 w Pythonie 3.13 przeszło 19 z 19 testów. Oddzielnie uruchomiono 50 razy trzy próby protokołu, razem 150 z 150. W pierwszej serii obciążeniowej system Windows nie zdążył przyjąć ośmiu jednoczesnych połączeń przy domyślnej kolejce pięciu. Po zwiększeniu kolejki do 32 i obsłużeniu końca niepoprawnego żądania wszystkie powtórzenia przeszły. Zestaw 19 testów uruchomiono ponownie z katalogu projektu.

UE 5.9 zwrócił powodzenie próby `Frontier.C13.LocalDirectory`. Wykonał 21 żądań w jednym procesie UE przy czterech lokalnych profilach. Osobny proces obsługiwał katalog. Sprawdzono odrzucenie starej wersji, przyjęcie trzech graczy tej samej klasy, odmowę dla czwartego, brak dostępu gościa do wyrzucania, usunięcie gracza przez gospodarza, odmowę ponownego wejścia usuniętego gracza, dwustronne potwierdzenie znajomości, przyjęcie zaproszenia, zmianę klasy oraz prawo do gry po lokalnym starcie. Skrypt potwierdził brak kluczy i tokenów w sprawdzanych polach logu UE.

## Przejście z lobby do misji i powrót

Po osiągnięciu 97/100 w B8 uruchomiono katalog, serwer gry i dwa albo trzy osobne procesy klientów UE na jednym komputerze. Skrypt tworzy drużynę, sprawdza uprawnienia, pobiera indywidualne bilety i uruchamia procesy. Serwer wiąże kolejność, mapę i klasy ze składem zatwierdzonym przez katalog. Ponowne przejęcie składu jest odrzucane. Klient nie otrzymuje klucza serwera. Po zakończeniu serwer zgłasza wynik dwukrotnie. Drugie zgłoszenie musi zwrócić istniejące rozliczenie. Gracze odczytują osobno uprawnienie do nagrody. Osoba spoza składu nie ma do niego dostępu.

~~~powershell
.\Tools\CheckC13Mission.ps1 -Map 17 -Party 3 -Scenario Observer -SameClass
.\Tools\CheckC13Mission.ps1 -Map 2 -Party 2 -Scenario Host -SameClass
.\Tools\CheckC13Mission.ps1 -Map 21 -Party 3 -Scenario Chest
.\Tools\CheckC13Mission.ps1 -Map 1 -Party 3 -Full
.\Tools\CheckC13Mission.ps1 -Map 1 -Party 2 -Full
.\Tools\CheckC13Mission.ps1 -Map 1 -Party 2 -Full -SameClass
.\Tools\CheckC13Mission.ps1 -Map 1 -Party 2 -Full -TeamRoles 2,4
.\Tools\CheckC13Mission.ps1 -Map 1 -Party 2 -Full -TeamRoles 1,4
~~~

### Wyniki końcowe

- Zestaw usługi po dodaniu rozliczeń obejmuje 33/33 zaliczone testy oraz 200/200 powtórzeń czterech prób HTTP. Obejmuje transakcje, równoległe próby zajęcia miejsca, powtórzenia wyniku i migrację do wersji 3 schematu SQLite. Symulacje usługi nie mierzą walki w UE.
- [Przebiegi A–N w UE](QA-0112-C13.csv) obejmują sześć różnych map. A–E pochodzą z wcześniejszej kompilacji edytora 0.1.12, F–N z końcowej. Zaliczono 11 z 14 prób. W zaliczonych próbach serwer i klienci obecni przy zakończeniu podali taki sam skrót stanu. Puste komórki oznaczają brak potwierdzenia lub brak zastosowania. W kolumnie Rewards liczba uprawnień jest osobna od liczby rzeczywistych przedmiotów.
- Dziewięć prób skróconych ma obniżoną wytrzymałość przeciwników i przyspieszony przebieg. Wymuszone zdarzenia obejmują wyjście gospodarza, ponowne uruchomienie klienta w trakcie misji i po odebraniu skrzyni oraz utratę trzech żyć. W próbie G potwierdzono blokadę gospodarza na 180 sekund. W B sprawdzono utratę nagrody jeszcze przed dodaniem kontroli blokady po stronie katalogu.
- W F i K wyeliminowany uczestnik wszedł do drugiego lobby, gdy pierwsza misja nadal trwała. Po jej zakończeniu zachował drugie lobby i uprawnienie do jednej nagrody za pierwszą misję. Na mapie 17 miał dwóch żywych sojuszników do przełączenia kamery. Na mapie 12 miał jednego.
- E, J, L, M i N to pełna walka na mapie 1 z automatycznym sterowaniem i bazowymi statystykami klas. Próby nie obejmują sprzętu z kariery gracza i nie służą do ustalania balansu. W E trójka wygrała, a serwer zapisał trzy uprawnienia. W J duet Medyk i Technik wykorzystał wszystkie życia po uruchomieniu trzech terminali. Serwer rozliczył przegraną bez nagród, a oba procesy klientów zgłosiły brak skrzyni. Próba wymagała zwycięstwa, więc jej nie zaliczono. W L dwaj Medycy przegrali z takim samym skutkiem. W M Medyk i Tytan również wyczerpali trzy życia. W N Szturmowiec i Tytan pokonali bossa, obaj uzyskali prawo do nagrody.
- W teście zwycięstwa komunikat UE o ruchu i kamerze obejmował także przegraną drużyny. Skrypt diagnostyczny teraz czyta wynik serwera i stan odbioru nagrody przez klienta. Potwierdzono poprawne rozróżnienie na sześciu logach porażek i dwóch logach zwycięstwa. Żadnej przegranej nie zaliczono jako udanej próby. Numeracja klas w tabeli jest zgodna z Pilots.json (1 Szturmowiec, 2 Medyk, 3 Technik, 4 Tytan).

### Ocena zakresu

**W wersji 0.1.12 C13 oceniono na 58/100.** Wstępny katalog i sesje to 10 pkt, lobby i ograniczenia 10, kontakty i gildie 10, zgodność z UE 5, liczniki i procedura migracji 5. Za przekazanie do misji i rozliczenia przyznaję 18 z 20 pkt. Do sprawdzenia pozostają utrata odpowiedzi w trakcie przekazywania składu oraz restart serwera w środku misji. To szacunek zakresu prac, niezależny od odsetka udanych prób.

Aktywne misje, bilety i kary są przechowywane w pamięci. Zapis wyniku po restarcie wymaga wskazania pliku SQLite. Usługa zapisuje uprawnienie do nagrody. Nie synchronizuje ekwipunku profilu Androida. Do wykonania są stałe konta i synchronizacja kariery (15 pkt), wdrożenie i utrzymanie (15 pkt) oraz próby zewnętrzne (10 pkt). Przebiegi używają lokalnego skryptu do obsługi lobby i automatycznych klientów UE. W APK 0.1.12 nie uruchamiają się ani katalog, ani diagnostyczny klient C13.

## 0.1.13 · 30.12.2026 · odtwarzanie misji

**Ocena zakresu C13 wynosi 60/100.** W lokalnej części przyznaję teraz 20/20 za przekazanie składu, odzyskanie misji i rozliczenia. Wyniki prób są w [QA-0113](QA-0113.md). Nie zmienia to brakujących 40 punktów za trwałe konta z karierą, wdrożenie i próby z zewnątrz.

Do powtórzenia w PowerShell 7.4+ z katalogu projektu, po kompilacji edytora. Uruchamiać kolejno. Każda komenda używa nowego zestawu fikcyjnych kont.

~~~powershell
$check = '.\Tools\CheckC13Mission.ps1'
& $check -Map 1 -Party 2 -TeamRoles 3,4 -Full -GearTier 1 -Scenario Restart -RestartAt Kit -Port 29561 -PersistDirectory -RestartDirectoryWithServer
& $check -Map 21 -Party 3 -TeamRoles 0,1,5 -GearTier 2 -Scenario Restart -RestartAt Commit -Port 29560 -PersistDirectory -RestartDirectoryWithServer
& $check -Map 21 -Party 3 -TeamRoles 0,1,5 -GearTier 2 -Scenario Restart -RestartAt Receipt -Port 29563 -PersistDirectory -RestartDirectoryWithServer
& $check -Map 3 -Party 3 -TeamRoles 2,3,4 -Full -GearTier 1 -Scenario Run -Port 29566 -PersistDirectory -InterruptAuthority
~~~

- `-PersistDirectory` zapisuje katalog w tymczasowej bazie SQLite, restartuje proces po meczu i weryfikuje powtórzony oraz sprzeczny wynik. Po próbie skrypt usuwa testową bazę. Domyślny tryb działa w pamięci.
- `-RestartDirectoryWithServer` dodatkowo przerywa i odtwarza proces katalogu w trakcie misji. Odtworzenie wymaga tego samego klucza usługi, przydziału misji i plików. Nowy proces używa nowego identyfikatora przejęcia.
- `Transit` kończy serwer w kontrolowany sposób w etapie 2. `Kit` przerywa go po zapisaniu wydatku, `Commit` po zaksięgowaniu wyniku przed ogłoszeniem go klientom, a `Receipt` po zapisaniu pierwszego odbioru przed zwrotnym potwierdzeniem. Jeśli nikt nie potrzebuje apteczki, próba `Kit` nie spełnia warunku testu.
- W zwykłym `Run` nadzorca po niespodziewanym przerwaniu procesu z niezerowym kodem szuka zapisu tej instancji i podejmuje jedną próbę wznowienia. Dotyczy pojedynczej mapy w C13, bez dodatkowej symulacji sieci C12. `-InterruptAuthority` wymusza taką utratę procesu podczas etapu 2, bez trybu awaryjnego wewnątrz UE. Jeśli log wykazuje błąd krytyczny silnika, po próbie odzyskania skrypt nadal zgłasza błąd QA.

Serwer odtwarza stan świata z ostatniego ukończonego zapisu. Typowy odstęp to 0,5 s, a wydatki, decyzja o wyniku i pierwsze potwierdzenie każdego gracza są dodatkowo utrwalane. Klient, który odebrał skrzynię, może ponowić samo potwierdzenie po restarcie na podstawie identyfikatora misji i swojego klucza. Taka wiadomość nie przywraca sterowania. Zapis dotyczy jednej kompilacji, wymaga sumy kontrolnej i wieku poniżej 30 s. Nie gwarantuje zachowania każdej klatki ruchu lub obrażeń.

Nadzorca, pliki misji i klucz muszą przetrwać. Awaria całej maszyny, awaria nadzorcy, utrata dysku, migracja na inny host i rozproszona usługa internetowa pozostają poza tym zakresem. Szczegóły katalogu opisano w [instrukcji](../Tools/C13/README.md).
