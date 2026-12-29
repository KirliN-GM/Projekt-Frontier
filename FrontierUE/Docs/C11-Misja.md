# C11 · Misja kooperacyjna i odzyskiwanie sesji

Testy pracują w Unreal Engine na adresie 127.0.0.1. Oddzielny proces UE prowadzi symulację, a dwa lub trzy kolejne obsługują graczy z niezależnymi profilami. Narzędzie nie instaluje aplikacji. Lokalne sesje testowe wymagają edytora. Publiczne lobby i połączenia między telefonami wymagają usługi sesji i uwierzytelniania z etapu 13.

## Przebieg

1. W lokalnym lobby PvE wybierz mapę, kanał, rozmiar i klasę. Każdy pilot zatwierdza gotowość. Dwie osoby mogą mieć tę samą klasę. Przed startem serwer sprawdza aktualny kontakt ze wszystkimi.
2. Po lądowaniu odeprzyj trzy grupy z dowódcą i dwiema eskortami. Obowiązują statystyki starcia z C10 i mnożniki drużyny 1,4 oraz 1,7. Serwer prowadzi AI, trafienia, śmierć, umiejętności i zużycie małego zestawu ratunkowego. W zakresie C11 każdy pilot ma na starcie dwa takie zestawy. Nie obciążają ekwipunku kariery.
3. Po walce jedna żywa osoba utrzymuje połączenie z terminalem przez 1,75 s w promieniu 1,55 m i w linii widzenia panelu. Kolejni gracze podchodzą do oznaczonego punktu. Winda przenosi ich pojedynczo do następnego sektora. Serwer przelicza miejsce docelowe na podstawie geometrii trasy i blokad, z uwzględnieniem górnego pokładu na mapach 12–15. Do odrodzenia każdego gracza służy ostatni osiągnięty punkt kontrolny.
4. Po trzecim terminalu jest walka z bossem i odlot. Serwer wystawia wyniki imienne. Klient najpierw księguje własny wynik, potem potwierdza odbiór. Dwa wywołania tego samego wyniku nie mogą ponownie zmienić rewizji kariery.
5. Utrata połączenia pozostawia nieruchomą postać na 30 s. Powrót na tym samym profilu, kanale, klasie i mapie wymaga zapisanej wartości biletu miejsca. Sam identyfikator profilu nie wystarczy. Wyjście gospodarza w trakcie misji nie zamyka procesu prowadzącego rozgrywkę. Otrzymuje karę 180 s i traci prawo do nagrody, jeśli pozostały mu życia.
6. Stan serwera jest zapisywany w jego katalogu Saved/FrontierLink przy zmianach faz i co pół sekundy. Plik obejmuje identyfikator rozgrywki, pozycje, zastosowane efekty, cele, etapy, uszkodzenia postaci, stan zniszczonych obiektów i timery AI. Ponowne uruchomienie tej samej wersji serwera z tym samym katalogiem i parametrem ?Restore=1 odczytuje stan. Plik podlega sprawdzeniu rozmiaru, sumy kontrolnej i czasu. To lokalne dane procesu, które nie stanowią wiarygodnego poświadczenia dla usługi online.

## Uruchamianie

Po kompilacji FrontierEditor użyj PowerShell w katalogu FrontierUE. Parametr -Engine przyjmuje pełną ścieżkę do katalogu Engine.

```powershell
foreach ($Party in 2,3) {
    .\Tools\CheckC11.ps1 -Map 1 -Through 15 -Party $Party
}
.\Tools\CheckC11.ps1 -Map 1 -Party 2 -Full -Render
.\Tools\CheckC11.ps1 -Map 1 -Party 3 -Full
.\Tools\CheckC11.ps1 -Map 2 -Party 2 -Scenario Chest
.\Tools\CheckC11.ps1 -Map 1 -Party 3 -Scenario Chest
.\Tools\CheckC11.ps1 -Map 13 -Party 2 -Scenario Restart
.\Tools\CheckC11.ps1 -Map 15 -Party 3 -Scenario Restart
.\Tools\CheckC11.ps1 -Map 4 -Party 2 -Scenario Client
.\Tools\CheckC11.ps1 -Map 12 -Party 3 -Scenario Client
.\Tools\CheckC11.ps1 -Map 14 -Party 2 -Scenario Host
.\Tools\CheckC11.ps1 -Map 12 -Party 3 -Scenario Host
```

Skrypt tworzy katalog Saved/C11_* z logami procesów i tabelą proofs.csv po sprawdzeniu zgodności. Każdy wiersz reprezentuje wynik procesu na mapie. Skrypt wymaga identycznego skrótu stanu u serwera i każdego gracza pozostającego w misji. Zapisane bilety i prywatne pliki kariery nie trafiają do repozytorium.

Domyślny test skraca lot i czas terminala, obniża początkowe HP i pancerz przeciwników i wymusza śmierć ostatniego pilota w drugim sektorze. Strzały przechodzą przez ten sam kod obliczeń co w sesji ręcznej. Parametr -Full przywraca pełne statystyki i czasy oraz wyłącza wymuszoną śmierć. Parametr -Render włącza obraz i mobilny układ sterowania u pierwszego klienta. Sterowanie automatów nadal pochodzi z pakietów intencji, bez dotyku ekranu.

Wariant Chest zatrzymuje proces po zatwierdzeniu nagrody, przed potwierdzeniem jej na serwerze. Wariant Restart przerywa proces serwera w trakcie transferu po drugim terminalu. Wariant Client wznawia jeden proces gracza w tym samym profilu. Wariant Host wybiera rzeczywiste miejsce 0 według kolejności połączeń. Gospodarz wychodzi z pozostałymi życiami. Pozostali kończą misję. Obowiązuje rzeczywiste okno 30 s. Zimny start edytora przy równoległej kompilacji może je przekroczyć.

## Raport UE z 29 grudnia 2026

Wszystkie poniższe przebiegi korzystają z jednej końcowej kompilacji modułu edytora. W dwóch sesjach pełnej walki na mapie 1 użyto domyślnych parametrów wrogów i rzeczywistych czasów lądowania (6,24 s) oraz odlotu (8,84 s). W każdej z pozostałych 38 prób wymuszono jedną śmierć i skrócono starcie.

| Scenariusz | Dwie osoby | Trzy osoby | Wypłaty |
| --- | --- | --- | ---: |
| Przejście map 1–15 | 15/15, 45 zgodnych zapisów | 15/15, 60 zgodnych zapisów | 75 |
| Pełna walka na mapie 1 | 1/1, jeden klient z obrazem | 1/1 | 5 |
| Ponowne połączenie gracza na drugim etapie | 1/1, mapa 4 | 1/1, mapa 12 | 5 |
| Wznowienie serwera po drugim terminalu | 1/1, mapa 13 | 1/1, mapa 15 | 5 |
| Wznowienie odbioru po zapisie nagrody | 1/1, mapa 2 | 1/1, mapa 1 | 5 |
| Wyjście gospodarza z zapasem żyć | 1/1, mapa 14 | 1/1, mapa 12 | 3 |

Zakończono 40/40 sesji na 100 miejscach graczy. Zanotowano 98 osobnych wypłat, a obaj gospodarze wychodzący przedwcześnie stracili nagrodę i otrzymali karę 180 s. Dwaj gracze wracający po przerwaniu odbioru skrzyni zobaczyli wynik oznaczony jako uprzednio przyznany. Nie doszło do powtórnego księgowania. W każdej misji serwer zaakceptował skoki wszystkich graczy. Na mapach 12–15 potwierdzono rozdzielenie między pokładami.

W obu misjach z pełnymi statystykami zarejestrowano po pięć śmierci, cztery odrodzenia i jedno wyczerpanie żyć. Po uwzględnieniu prób przyspieszonych łącznie wystąpiło 48 śmierci, 46 odrodzeń i dwa wyczerpania żyć. Źródłem liczby śmierci jest zdarzenie FRONTIER_LINK DEATH w procesie serwera oraz zapis każdego wyniku. Pole deaths w linii FRONTIER_C11 PASS z tej kompilacji oznacza liczbę odrodzeń, zgodnie z nazwą Respawns w proofs.csv.

Audyt 12 zestawów sprawdził 1085/1085 warunków. To powtarzane dla kolejnych profili sprawdzenia wyników, w tym sum kontrolnych, klas, tożsamości sesji, praw do nagród, powtórnego odbioru i spójności odrodzeń. Wynik dotyczy lokalnej macierzy testów UE.

Jedna wcześniejsza próba restartu serwera na mapie 13 zakończyła się prawidłowym odrzuceniem po przekroczeniu 30 s łącznie z czasem zamknięcia procesu i uruchomienia UE podczas równoległej kompilacji. Po ograniczeniu zbierania zależności edytora i przydzieleniu czterech rdzeni procesowi zastępczemu inicjalizacja trwała 11,65 s. Okna powrotu nie wydłużono. Dwa wcześniejsze uruchomienia procesu UE zostały wstrzymane przez automatyczną kontrolę ze względu na połączenia techniczne. Nie zaliczono ich do ukończonych prób.

Do odtworzenia audytu przy zachowanych logach lokalnych w Saved służy polecenie

```powershell
.\Tools\TestC11Results.ps1 -Suites C11_f1842764,C11_9e79709d,C11_87722ede,C11_d981b056,C11_d3b67936,C11_6940ddad,C11_410b7685,C11_017b2e41,C11_5ec3b164,C11_2c48fda6,C11_71410d1d,C11_c2e35254
```

## Ograniczenia testu

- Scenariusze automatyczne przekazują klasę i parametry sesji w URL i zgłaszają gotowość. Nie sprawdzają ręcznego przeklikania całego lobby i powrotu do menu. Jeden klient na mapie 1 używał renderowania z mobilnym układem interfejsu. Reszta działała bez renderowania.
- Tryb C11 to trzy bronione terminale i walka z bossem na geometrii każdej misji. Obejmuje różne piętra tam, gdzie występują. Nie obejmuje osobnych fabularnych zadań pobocznych ani każdego obiektu występującego w trybie jednoosobowym. System korzysta z podstawowych statystyk klas. Nie jest to pomiar balansu ze sprzętem.
- Test przerwania otwierania sprawdza granicę pomiędzy zapisem nagrody i potwierdzeniem odbioru. Odtwarzanie efektów obrazu i dźwięku po zimnym starcie oraz działanie na fizycznym telefonie nie były do niego wliczane.
- Czas wznowienia zależy od czasu startu UE. Test nie symuluje jeszcze zmiany operatora, utraty pakietów lub opóźnień sieci mobilnej. Proces zastępczy uruchamiał skrypt testu. Nie ma automatycznego zarządzania serwerami.
