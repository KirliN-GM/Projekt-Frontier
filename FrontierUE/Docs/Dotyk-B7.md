# B7 — dotyk w mobilnym interfejsie Frontier

## Diagnoza i zmiana

Gra porównywała położenie palca w całym oknie z położeniem przycisku na obszarze HUD. Przy asymetrycznym wcięciu ekranu oba układy mają inne początki i wymiary. Dodatkowo odczyt stanu palca raz na klatkę gubił szybkie dotknięcia i mógł pobrać położenie zwolnienia zamiast naciśnięcia.

`FrontierSurface.cpp` odczytuje wymiary i przesunięcie rysowanego Canvas, przelicza kontakt na lokalne współrzędne i zapamiętuje początek dotyku oddzielnie dla dziesięciu palców. Ta sama powierzchnia obsługuje menu, edycję sterowania, misje, strzelnicę, konsole i panele drużyny.

## Testy UE 5.9 Development, kompilacja win16

Użyłem pakietu Windows z mobilną ścieżką gry `-FrontierMobileQA`. Zdarzenia dotykowe Slate przechodziły przez rzeczywisty interfejs i viewport UE. Bez klawiatury, myszy, przypisanych skrótów, podłączonego telefonu i budowy APK. Test nie obejmuje natywnego sterownika Androida, systemowej klawiatury, transmisji online ani wydajności telefonu. Każdy przebieg używał osobnego katalogu danych testowych.

| Przebieg | Wynik | Dotknięcia | Próby geometrii | Katalog logu |
|---|---|---:|---:|---|
| 1200×900, nowa kariera | PASS | 287 | 52 485 | 1200x900-57a56642 |
| 2340×1080, wcięcie, rozwinięta kariera B7 | PASS | 316 | 58 239 | 2340x1080-da2e17de |
| 1800×810, wcięcie, misja solo | PASS | 1 + 19 | osobna trasa | 1800x810-51799dc0 |
| 1280×720, lokalna kooperacja | PASS | 11 + 11 | osobna trasa | 1280x720-08132e0c |
| 1800×810, wcięcie, prywatny PIN i wyjście | PASS | 30 | 3141 | 1800x810-d22a5a9e |
| 800×360, wcięcie, profil B7 | PASS | 316 | 58 239 | 800x360-f4d0a5c9 |
| 1920×1200, profil B7 | PASS | 316 | 58 239 | 1920x1200-9c589c7b |
| 2520×1080, wcięcie, profil B7 | PASS | 316 | 58 239 | 2520x1080-4975fc1d |

Łącznie 1623 dotknięcia i 288 582 próby geometrii. W misji solo i kooperacji licznik zeruje się po przejściu z lobby do misji. Pierwsza liczba pochodzi z trasy uruchomienia, druga z logu po załadowaniu mapy. Logi i zrzuty pozostają w `Saved/WindowsQA/B7` na maszynie testowej.

## Zakres

Na 20 ekranach rozwiniętego profilu sprawdziłem geometrię 122 rodzajów akcji menu, uruchomiłem 120 z nich oraz start kooperacji w osobnej trasie. Badanie prostokątów obejmuje środek, narożniki i środki krawędzi tuż wewnątrz przycisku. Próby powtarzają się po zmianie stanu i obejmują wszystkie 47 wpisów bestiariusza. Jedna próbka obszaru tła leżała pod aktywną kontrolką na pierwszym planie, która prawidłowo przejęła dotyk. Liczba prób geometrii nie jest liczbą unikalnych przycisków.

Trasy obejmują ustawienia, edytor joysticków, profil, ekwipunek, warsztat, magazyn, rajd, strzelnicę, lobby, walkę w obu trybach celowania, równoczesny ruch i drugi palec, pauzę, kamerę, lądowanie, dwa panele zagadek, ponowienie po porażce, odsłonięcie skrzyni, lokalną utratę połączenia i powrót, trzy zgony oraz zmianę widoku obserwatora. Test ustawia izolowane stany misji przy konsolach, śmierci i nagrodzie. Sprawdza przyjęcie dotyku apteczki, a bilans leczenia pozostawia symulacjom.

W dodatkowej trasie dotykiem sprawdzono 10 cyfr, kasowanie, wejście do izolowanego prywatnego lobby drugiego pilota oraz opuszczenie go. Identyfikator użytkownika pozostał bez zmian. Po dotknięciu potwierdzenia wyjścia aplikacja zakończyła proces przez UGameEngine::HandleExitCommand z kodem 0. Łącznie aktywowano 123 typy akcji menu, w tym start drużyny, potwierdzenie i dołączenie przez PIN. W misji sprawdzono wywołanie okna wyjścia i anulowanie. W trzech oknach tekstowych sprawdziłem walidację pustego pola i anulowanie. Poza zakresem są niedostępne przejęcie miejsca gracza, cztery opcje sieciowe wersji komputerowej i dwa stare polecenia zmiany rzadkości zastąpione aktywnym wyborem rzadkości.

## Powtórzenie z katalogu projektu

W razie innego położenia pakietu należy dodać parametr `-Package` wskazujący katalog Windows z kompilacją Development.

```powershell
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 1200 -Height 900
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 2340 -Height 1080 -Inset -Career
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 1800 -Height 810 -Inset -Scenario Ship
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 1280 -Height 720 -Scenario Crew
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 1800 -Height 810 -Inset -Scenario Private
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 800 -Height 360 -Inset -Career
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 1920 -Height 1200 -Career
& .\Tools\CheckTouchAudit.ps1 -Slate -Width 2520 -Height 1080 -Inset -Career
```
