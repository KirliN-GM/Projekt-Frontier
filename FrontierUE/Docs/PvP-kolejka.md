# C13 · kolejka PvP i kontynuacja spotkań

**Zakres** obejmuje lokalną usługę katalogową w `Tools/C13`. Próby odbyły się na fikcyjnych kontach przez Python 3.13 dostarczony z Unreal Engine 5.9. Usługa nasłuchuje na 127.0.0.1. Klient Androida nie jest podłączony do tej kolejki. Sam katalog nie uruchamia serwera rozgrywki, nie sprawdza trafień i nie zapisuje przedmiotów w ekwipunku UE.

## Jak działa kontynuacja

Gdy mecz się kończy, obie drużyny zachowują członków, kolejność, gospodarza, klasy i filtr trybu. Wyświetlenie menu nie wymaga operacji opuszczenia drużyny. Każdy gracz potwierdza „Kontynuuj” dla siebie. Po zebraniu potwierdzeń całego składu usługa szuka kolejnego przeciwnika. Zmiana składu, klasy, trybu lub wycofanie gotowości anuluje oczekiwanie i unieważnia dotychczasowe potwierdzenia.

- Usługa łączy dwie pełne drużyny o tym samym rozmiarze. Wybiera najdłużej czekającego zgodnego rywala z pierwszeństwem dla innej drużyny niż ostatnio.
- Przy braku innych rywali dopuszcza rewanż, gdy oba składy czekają co najmniej 8 sekund. Próg przyjęto do lokalnych testów. Klient odpytuje katalog o aktualny stan, aby wznowić dobieranie po tym czasie.
- Arena jest losowana spośród numerów 1–30 z wykluczeniem ostatniej ukończonej areny **obu** drużyn. Numer 16 jest prawidłowy w PvP. Kampania nadal wyklucza 16.
- Filtr 0 oznacza dowolny tryb. Jeżeli jeden skład wybiera konkretną regułę, drugi musi wybrać tę samą lub 0. Dwa zera dają losowanie od 1 do 4. Kolejno są to przejęcie flagi, kontrola sektora, kontrola punktów A/B/C oraz Deathmatch.

## Wywołania klienta

Stosujemy [protokół C13](../Tools/C13/README.md) z wersją klienta katalogu 0.1.13 i schematem SQLite 4. Są to wartości zgodności interfejsu używanego przez dotychczasowe testy C13. Do działania kolejki wymagany jest klucz serwera. Wszystkie operacje poniżej używają POST pod ścieżką `/v1/` i tokenu sesji w nagłówku Authorization Bearer.

| Operacja | Dane JSON | Wynik |
|---|---|---|
| `pvp-create` | `size` 1, 3 lub 5, opcjonalne `mode` 0–4 i `role` 0–5 | Prywatna drużyna, niewidoczna na liście lobby PvE. |
| `invite`, `join` | Gospodarz podaje `name`, zaproszony podaje `lobby` i swoją `role` | Dołączenie wyłącznie po zaproszeniu. Działają też `contacts`, `choose`, `kick`, `leave`. |
| `pvp-state` | `{}` | Zwraca `lobby`, `epoch`, `size`, `mode`, `members`, `host`, `last_map` i stan `party`, `queued` albo `matched`. W trakcie oczekiwania ponawia próbę dopasowania. |
| `pvp-mode` | `lobby`, `epoch`, `mode` | Gospodarz może zmienić filtr przed meczem. |
| `pvp-ready` | `lobby`, `epoch`, `ready` jako wartość logiczna | Potwierdzenie lub anulowanie gotowości. |
| `pvp-continue` | `lobby`, `epoch` | Potwierdzenie udziału w kolejnym meczu. Obie wartości należy wziąć z bieżącego stanu swojej drużyny. |
| `current` | `{}` | Dane przydziału meczu, również w polu `match` po dopasowaniu. Zawierają `mission`, `lobby`, `map`, `mode`, `size`, `team`. |
| `ticket`, `result` | `mission` | Wyłącznie własny bilet lub wynik i uprawnienie do nagrody. |

Numer `lobby` wewnątrz przydziału meczu jest wspólny dla obu stron. Własny numer drużyny z `pvp-state` pozostaje odrębny. Pole `epoch` zmienia się przy zmianach wpływających na zgodę graczy. Opóźniona wiadomość z poprzedniego meczu zostaje odrzucona. Przy odpowiedzi 409 klient powinien odczytać bieżący stan.

## Serwer i trwałość

Uprawniony serwer używa osobnego klucza C13. Pobiera skład przez `handoff` z wartościami `mission` i `lobby` z przydziału oraz własnym `claim` złożonym z 32 małych cyfr szesnastkowych. Ponowienie tego samego przejęcia zwraca te same bilety. Kolejność składu jest naprzemienna, a wpis każdego gracza zawiera stronę 0 albo 1. Serwer kończy mecz przez `pvp-finish`, przekazując te same trzy pola oraz `winner` równy 0, 1 lub 2 dla remisu.

Obie strony dostają uprawnienie do nagrody za udział. Wyjście po wyczerpaniu żyć przez `release` zachowuje uprawnienie i zwalnia miejsce. Wcześniejsze wyjście przez `forfeit` pozbawia nagrody i nakłada wspólną dla PvE i PvP karę 180 sekund. Wynik opiera się na składzie z chwili rozpoczęcia. Ponowienie identycznego rozliczenia nie mnoży nagród. Sprzeczny wynik zostaje odrzucony.

Usługa rozszerza schemat v4 o pięć tabel `pvp_*`. Do odtworzenia kolejki i meczu po restarcie potrzeba tej samej bazy i klucza serwera. Plik musi być przeznaczony do prób C13. Bez podanego pliku serwer pracuje w pamięci. Przydział oczekuje na przejęcie przez 30 sekund, a przejęta misja wygasa po dwóch godzinach. Ręczne cofnięcie schematu jest blokowane, gdy oznaczałoby utratę wyników albo trwających rozgrywek.

## Powtórzenie prób

Z katalogu FrontierUE w PowerShell można uruchomić cały zestaw.

~~~powershell
$python = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
& $python -B -E -s -m unittest discover -s Tools/C13 -v
~~~

Pełna seria zakończyła się wynikiem **64/64**, w tym **15/15 nowych testów PvP**. Obejmuje 75 kombinacji filtrów i formatów, kontrolowany przebieg wszystkich 30 aren, zmianę rywali i rewanże, test kontynuacji HTTP, równoczesne zgłoszenia i rozliczenia, odtworzenie po restarcie, wycofanie transakcji przy błędzie zapisu, ponowne logowanie, usunięcie konta, utratę uprawnień i zgodność z wcześniejszą bazą. Próby nie obejmują publicznego ruchu ani komunikacji między urządzeniami.

## Integracja z serwerem UE

Narzędzie `play_pvp_ue.py` obsługuje programowo zgłoszenia testowych drużyn, uruchamia serwer i klientów Unreal Engine 5.9 oraz sprawdza wyniki w katalogu i skrzynkach UE. Pierwszy mecz gra A z B, w drugim cały skład A potwierdza „Kontynuuj”, a katalog znajduje C. Gracze B pozostają w swoim lobby. Wersja testowa wydłuża czas oczekiwania na start procesu serwera do 120 sekund. Każdy mecz kończy się po około trzech sekundach symulacji. Serwer sprawdza przydział mapy i reguły, liczbę osób, klasy, zaproszenia do sesji, kolejność i strony. Próbuje dwukrotnie potwierdzić ten sam wynik, co pozwala wykryć podwójną wypłatę.

~~~powershell
& $python -B -E -s Tools/C13/play_pvp_ue.py --size 1 --mode 4
& $python -B -E -s Tools/C13/play_pvp_ue.py --size 3 --mode 0
& $python -B -E -s Tools/C13/play_pvp_ue.py --size 5 --mode 3
~~~

W 1v1 i 3v3 każdy klient ma swój proces. W 5v5 dziesięć klientów w dwóch procesach korzysta z osobnych połączeń UDP, profili, identyfikatorów i biletów. Serwer zawsze ma osobny proces. Testy są dostępne wyłącznie w lokalnym środowisku edytora. Nie odtwarzają jakości połączenia internetowego ani walki przez pełne trzy minuty. Nie obejmują odzyskiwania trwającej areny po utracie procesu serwera.

Oddzielny skrypt `Tools/CheckArenaQueue.ps1` sprawdza ponowne dołączenie przez przycisk wyniku do tego samego lokalnego serwera z tymi samymi stronami. W technicznym kliencie UE powrót z menu ma limit 180 sekund. W APK lokalny skład treningowy trwa do zmiany formatu lub zamknięcia sesji.
