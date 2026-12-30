# C13. Lokalny katalog testowy

Serwis służy wyłącznie do prób z fikcyjnymi profilami na jednym komputerze. Używa Pythona 3.13 dostarczanego z UE, modułów biblioteki standardowej i SQLite. Nie wymaga usług zewnętrznych. Działa poza grą. Nie dołączaj skryptów, danych ani kluczy do APK.

## Uruchomienie

Z folderu Tools/C13 uruchom polecenia w PowerShell. Dostosuj ścieżkę do lokalizacji UE. Testy automatyczne same otwierają i zamykają własne serwery.

~~~powershell
$py = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
& $py -B -m unittest -v
& $py -B server.py --port 0
~~~

Serwer wypisuje PORT i numer tymczasowego portu. Nasłuch wyłącznie na 127.0.0.1. Wyłączenie przez Ctrl+C kończy sesje. Domyślnie wszystkie dane znikają. Do testu restartu podaj parametr --database ze ścieżką do osobnego pliku SQLite w prywatnym katalogu tymczasowym poza repozytorium. Tylko jeden proces serwisu może obsługiwać dany plik. Nie wskazuj zapisu gry. Serwis nie czyta danych gracza z telefonu ani z gry.

## Protokół

GET /health zwraca wersję, numer schematu, liczby sesji i lobby oraz liczniki wyników operacji katalogu. Liczniki dotyczą jednego procesu. Nie obejmują błędów protokołu HTTP. Nie używają nazwy gracza, kluczy, tokenów ani kodów PIN. Serwer odrzuca nagłówek Origin, obcy Host i ciała JSON powyżej 4096 bajtów. Wymaga Content-Length i application/json. Nie rejestruje ścieżek, treści ani nagłówków. Nie służy do obsługi ruchu z przeglądarki.

Pozostałe żądania korzystają z POST /v1/ oraz nazwy operacji z tabeli. Dla pustego ciała wyślij {}. Po rejestracji lub zalogowaniu nagłówek Authorization musi zawierać Bearer oraz token. O działającym koncie rozstrzyga sesja. Identyfikator liczbowy i nick nie są poświadczeniami. Nie zapisuj odpowiedzi rejestracji ani logowania w logach QA.

| Operacja | Dane wejściowe | Reguła |
| --- | --- | --- |
| register | name, version | Wersja 0.1.12. Nazwa 3–20 liter lub cyfr, do 20 jednostek UTF-16. Zachowuje pisownię. Zwraca id, token i jednorazowo pokazany klucz powrotu key. |
| login | key, version | Nowy token natychmiast zastępuje poprzedni. Klucz służy tylko do testów. |
| logout, delete | {} albo key przy usunięciu | Wylogowanie usuwa sesję. Usunięcie wymaga potwierdzenia kluczem bieżącego konta. |
| friend, unfriend | name | Każdy wysyła własną prośbę. Znajomość powstaje po akceptacji z obu stron. Usunięcie działa jednostronnie. |
| contacts | {} | Znajomi, prośby przychodzące, gildia, jej skład i zaproszenia. |
| guild, guild-offer | name | Założenie gildii albo zaproszenie gracza przez właściciela. |
| guild-accept, guild-leave | guild albo {} | Jedna gildia na konto. Przy wyjściu właściciela zarządzanie przechodzi na pozostałego członka o najniższym id. |
| create | opcjonalne map, role i pin | Domyślnie mapa 1 i klasa 0. Dozwolone mapy 1–15 i 17–21. Klasy 0–5, w tym powtórzenia. PIN prywatnego lobby ma trzy cyfry ASCII jako tekst. |
| list, room | {} | Wszystkie pokoje z liczbą osób i flagą prywatności albo skład własnego lobby w kolejności dołączenia. |
| invite | name oraz opcjonalnie via | Wartość name, friend albo guild wybiera źródło zaproszenia. Wymagany gospodarz i odpowiedni wpis w katalogu. |
| join | lobby oraz opcjonalne pin, role | Maksymalnie trzech graczy PvE. Zaproszenie zastępuje PIN dla wskazanego konta. Przyjęcie do dowolnego pokoju wygasza wszystkie własne zaproszenia do lobby. |
| kick, leave, choose | odpowiednio name, {} albo role | Tylko gospodarz może wykluczyć. Powrót po wykluczeniu wymaga nowego zaproszenia. Po zmianie gospodarza stare zaproszenia wygasają. |
| ready | lobby, ready | Każdy potwierdza własną gotowość wartością logiczną. Zmiana składu lub klasy zeruje gotowość wszystkich osób. |
| start | lobby | Tylko gospodarz, 2–3 gotowych graczy. Zwraca mission oraz lobby. Zamyka pokój i unieważnia zaproszenia. |
| current | {} | Zwraca mission, lobby i map dla własnej aktywnej misji. Brak przydziału daje 404. |
| ticket | mission | Zwraca id, role i osobisty ticket z zamrożonego składu. Nigdy nie pokazuj go innym graczom. |
| result | mission | Zwraca mission, map, won i reward tylko dla własnego konta. Trwająca misja daje 409, brak uczestnictwa 403. Odczyt nie przyznaje przedmiotów. |

Odrzucenie wersji, zajęta nazwa i pełny skład zwracają HTTP 409. Brak sesji daje 401. Nieprawidłowy PIN daje 403. Po trzech pomyłkach jednego konta lub dziesięciu w pokoju w ostatnich 60 sekundach serwer odrzuca kolejne próby ze statusem 429. Zaproszenie nie wymaga sprawdzenia PIN. Sesja wygasa po 30 minutach, zaproszenie po dwóch minutach. Serwer sprawdza upływ czasu przed każdą operacją przy użyciu zegara monotonicznego. Blokada w procesie serwera zapewnia, że w danym momencie tylko jedno żądanie może zmienić skład pokoju. Obowiązuje jedna aktywna sesja na profil.

## Przekazanie do serwera misji

Test uruchamia katalog i serwer UE z tym samym losowym kluczem próby w zmiennej środowiskowej `FRONTIER_C13_SERVER_KEY`. To 32 losowe bajty zapisane jako 64 znaki szesnastkowe. Klucz należy przekazać wyłącznie procesom serwerowym. Nie podawaj go w wierszu poleceń, logach ani konfiguracji gry. Podstawowe uruchomienie katalogu bez klucza nadal obsługuje pokoje, lecz odrzuca start kodem 503. Nieprawidłowy format klucza zatrzymuje uruchomienie katalogu.

Po starcie katalog zapisuje w pamięci identyfikator misji i osobne bilety złożone z 32 małych znaków szesnastkowych. Gracz uzyskuje własny bilet przez `current` i `ticket`. Ponowny odczyt zwraca ten sam bilet. Za jego jednorazowe wykorzystanie i późniejsze wznowienia połączenia odpowiada serwer gry. Skład zostaje zamrożony na czas przydziału. Utrata sesji w katalogu nie zmienia składu. Zalogowanie do tego samego konta umożliwia sprawdzenie bieżącej misji. Katalog sprawdza upływ czasu przy każdym żądaniu.

Operacje z tabeli wymagają nagłówka Authorization z Bearer i kluczem procesu serwerowego. Zwykła sesja gracza otrzyma 403.

| Operacja | Dane wejściowe | Reguła |
| --- | --- | --- |
| handoff | mission, lobby | Jednorazowe przejęcie w ciągu 30 s. Zwraca mission, lobby, map, host i members. W składzie gospodarz jest pierwszy, pozostali w kolejności dołączenia. Każdy wpis zawiera id, name, role i ticket. Ponowienie podczas misji daje 409. |
| release | mission, lobby, id | Gdy serwer potwierdzi wyczerpanie żyć i wyjście obserwatora, może zwolnić miejsce. Konto może rozpocząć nową misję, zachowując prawo do wyniku poprzedniej. Wycofany bilet przestaje być dostępny w katalogu. |
| forfeit | mission, lobby, id | Tylko serwer po wyjściu z pozostałymi życiami. Unieważnia bilet, odbiera prawo do nagrody za tę misję i na 180 s blokuje utworzenie lobby lub dołączenie do niego. |
| finish | mission, lobby, won, eligible | Serwer przesyła logiczny wynik i listę unikalnych numerów uprawnionych kont z tego składu. Porażka wymaga pustej listy. Zwracane pola to mission, duplicate i rewards. |

Po przekazaniu termin na zamknięcie próby wynosi dwie godziny. Po przekroczeniu terminu katalog zwalnia miejsca bez wydawania nagród. Po zakończeniu ponowienie tej samej decyzji zwraca `duplicate=true` i pierwotną liczbę uprawnień, niezależnie od kolejności osób. Odmienny werdykt dla tej samej misji daje 409. Każde kolejne ukończenie tej samej mapy ma osobny numer misji i własne wyniki. Zapis wyniku, uprawnień i zwolnienie składu należą do jednej transakcji. Wycofanie zmian przy błędzie zapisu umożliwia ponowienie operacji.

Liczbę żyć i przekroczenie czasu na powrót ocenia serwer gry. Katalog stosuje decyzję `forfeit` do aktywnego uczestnika wskazanej misji i konta. Próba ponownego nałożenia kary nie wydłuży jej. Zaproszenie, znajomość PIN, ponowne logowanie i zakończenie misji nie pozwalają ominąć blokady. Operacje `create` i `join` zwracają wtedy 403 i kod `penalty`. Po upływie 180 sekund gracz może ponownie grać, ale serwer musi nadal wykluczyć to konto z listy `eligible` poprzedniej misji. Sprzeczna lista powoduje odrzucenie rozliczenia kodem 403. Blokada istnieje w pamięci procesu katalogu i znika po jego restarcie.

W próbie lokalnej zakładamy jeden zaufany serwer gry i wspólny zegar usługi. Termin przydziału nie zmienia czasu na odzyskanie połączenia podczas walki. O decyzjach o nagrodach i karach rozstrzyga serwer gry. Katalog potwierdza członkostwo i zapisuje uprawnienia, nie symuluje misji i nie zmienia waluty ani wyposażenia. Wdrożenie dla wielu niezależnych procesów wymaga odrębnych poświadczeń powiązanych z każdą misją, obsługi utraty potwierdzenia przejęcia i przywracania trwających sesji po awarii.

## Migracja, prywatność i powrót

Wersja 1 schematu zawiera konta. Wersja 2 dodaje relacje i gildie. Wersja 3 dodaje potwierdzenia zakończenia i osobne wyniki przypisane do kont. Podanie dedykowanego pliku SQLite pozwala sprawdzić odczyt wyniku po restarcie i ochronę przed powtórnym zapisem. Aktywne misje, sesje oraz bilety są wyłącznie w pamięci procesu.

Starszy plik testowy jest migrowany transakcyjnie przy starcie. Obcy plik i nowszy schemat przerywają otwarcie. Uruchom pełny zestaw testów przed zmianami. Dla trwałej próby zatrzymaj proces i zachowaj prywatny punkt powrotu samego testowego SQLite. Przy błędzie zatrzymaj nową wersję i uruchom poprzednią na tym punkcie. Cofnięcie funkcją migrate(db, 2) wymaga braku potwierdzeń zakończenia, a migrate(db, 1) dodatkowo braku danych społecznościowych. Wykonuj te operacje po zatrzymaniu serwera. Kolejne uruchomienie przywraca wersję 3.

Usunięcie konta kasuje profil, powiązania społeczne, zaproszenia i sesję. Zmienia gospodarza lub zamyka pusty pokój. Wspólny limit prób zachowuje anonimowe wpisy do końca okna. Po testach usuń plik testowy i jego punkty powrotu zgodnie z zasadami retencji środowiska. Wystawione konto nie przywraca się po ponownym użyciu nazwy. W próbach z diakrytyką sprawdzono polskie nicki. Nie potwierdzono zgodności wszystkich alfabetów z ICU na Androidzie.

Usunięcie konta usuwa także jego indywidualne wyniki. Unieważnia oczekujące przekazanie składu do gry. Podczas trwającej misji usuwa bilet z katalogu i pozostawia numer miejsca do rozliczenia lub wygaśnięcia misji. Nowe konto o tym samym nicku nie odzyska poprzedniego wyniku. Potwierdzenie rozliczenia pozostaje w bazie bez nazw i osobistych biletów.

## Ograniczenia

To lokalna próba przekazania składu i odbioru wyników. Nie zapewnia produkcyjnego uwierzytelniania, TLS ani rozproszonej koordynacji. Czasy powrotu i kary za opuszczenie trwającej misji pozostają odpowiedzialnością systemu misji. Limity prób nie zastępują ochrony przed zakładaniem wielu kont. Brak wdrożenia w internecie, integracji z kontami sklepu, handlu, płatności i kosztów hostingu. Przed testami zewnętrznymi trzeba osobno wybrać dostawcę tożsamości i usług, ustalić regiony, zmierzyć zasoby na rzeczywistej liczbie sesji oraz przygotować obsługę zgłoszeń i usuwania danych z kopii zapasowych.
