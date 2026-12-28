# Ares, wsparcie i łączność · 28 grudnia 2026

## Jak sprawdzić w grze

W menu otwórz bazę Ares i zakładkę Rozbudowa. Wskaż plac ikoną lub wybierz go pod widokiem. Przeciągnij tło w poziomie, aby obrócić kamerę. Użyj + i −, by przybliżyć wybrany obiekt. Strzałki obracają kamerę co 30°, a 1× przywraca widok całej kolonii. Na PC działa też kółko myszy.

Kolonia ma własną scenę 3D. Na obwodnicy poruszają się dwie ciężarówki i dwa łaziki. Dwa drony przewożą ładunki, 14 członków załogi obchodzi oba chodniki. Wahadłowiec rozkłada rampę, zamyka ją przed startem, chowa podwozie i ląduje po okrążeniu. Cykl trwa 41 s przy aktywnym podglądzie. Te obiekty służą do prezentacji. Wznowienie widoku rozpoczyna ruch od początku. Zapis zachowuje poziomy, zasoby, badania i obronę.

| Poziom centrali | Dostępna budowa | Co udostępnia |
|---|---|---|
| 1 | Magazyn | Dostawy i 30 miejsc na pierwszym poziomie, do 600 na poziomie 20 |
| 2 | Zbrojownia | Przejście do ekwipunku, warsztat wybranego przedmiotu, stopniowe odblokowanie dodatków i malowania |
| 3 | Radar orbitalny | Typ sektora na poziomie 1, identyfikacja bossa i przejście do bestiariusza na 3, HP i pancerz solo na 6 |
| 4 | Laboratorium | Sześć projektów na klasę, trzy rangi i wymagania talentów |
| 5 | Fortyfikacje | Obrona bazy, do 12 dział, pancerz i wytrzymałość zależne od rozbudowy |

Zasady budowy z Unity wymagają również wcześniejszych budynków i zasobów. Poziom pozostałych obiektów ogranicza centrala. Zakup od razu przechodzi przez istniejący zapis kariery. Montaż trwa wizualnie 1,52 s. Ponowienie tego samego zakupu ze starym poziomem zostaje odrzucone. Widok badań i obrony można wcześniej obejrzeć, wykonywanie akcji nadal podlega wymaganiom. Skan działa lokalnie. Gildie online pozostają w planie C13.

## Umiejętności i dialogi

Pole Medyka pozostaje w miejscu aktywacji. Leczy sojusznika o 3% jego maksymalnego HP na sekundę. Dron Technika podąża za operatorem i redukuje otrzymywane przez sojusznika obrażenia o 25%. Oba promienie mają 10 m włącznie, z testem linii widzenia i różnicy wysokości do 1,45 m. Osobiste leczenie Medyka, obrażenia klas i czasy odnowienia pozostają bez zmian.

Przy zajętym kanale wcześniejszy kod potrafił odwlekać niezależne meldunki i odtworzyć odpowiedź, gdy sytuacja już się zmieniła. Teraz akcje są obserwowane również podczas zajętości. Kolejna akcja unieważnia oczekującą odpowiedź. Zwykły meldunek ma najwyżej 3,5 s na rozpoczęcie, a niezależne rozmowy oddziela 3 s przerwy. Bezpośrednia odpowiedź w tej samej rozmowie pozostaje możliwa. Pojawienie się bossa i zwycięstwo mają pierwszeństwo.

## Widoki misji

- 2, 4, 5, 6, 9, 11, 14, 15 mają animowane pole gwiazd, planety i księżyc, dwie komety i przelot statku matki. Na mapie 9 w pięciu sektorach usunięto z renderowania górną warstwę zasłaniającą niebo. Zachowano pozostałe sklepienia oraz kolizje.
- 1, 3, 7, 8, 10, 12, 13 mają przemysłowe sufity z podziałem na sekcje, belkami, przewodami, oświetleniem i wentylacją. Kolor lamp zależy od lokacji. Szczegóły wygasają z odległością, a pełne poszycie pozostaje.
- Zmień widok na TPP lub FPS i popatrz w górę. Widok z góry oraz obserwacja z góry wyłączają tę warstwę, aby nie zakrywała pola walki. Na otwartym terenie niebo jest też obecne podczas lotu.

## Próby

Windows Development, UE 5.9, DX11. Kompilacja gry i modułu edytora ukończona. Testy rozgrywki wykorzystały gotową grę Windows. Profile mobilne w Windows nie mierzą sprzętu Android. Prób z niezależnymi graczami online nie wykonywano.

| Zakres | Wynik |
|---|---|
| Budowa | 119 zakupów od poziomów 1/0/0/0/0/0 do 20/20/20/20/20/20, sześć usług, odrzucenie ponownego obciążenia i przekroczenia limitu, podgląd mobilny 1440×810 i desktop 1920×1080 |
| Dotyk Slate | 1280×720, 1800×810 i 2340×1080. 947 dotknięć, 176 703 prób trafienia na 20 ekranach. Test obejmuje również przyciski kamery i radaru, nie wszystkie możliwe gesty |
| Niebo, sufity i lot | 15 map, 15 lądowań, 120 różnych obrazów z UE. Sprawdzono cztery ujęcia i fazy lądowania |
| Kampania | 15/15 pełnych tras, jeden bot na mapę, rotacja sześciu klas z bronią, wyposażeniem i apteczkami. Trzy zgony, 59 małych i 10 dużych apteczek. Obie fazy lotu i kolejność najważniejszych meldunków sprawdzono w logach. Podczas tej próby wyłączono rysowanie świata |
| Wsparcie | 30/30 lokalnych prób trójek na mapach 1–15, w tym 10 m, 10,01 m, ściana, różne wysokości i ruch źródła. 45/45 testów zestawu reguł, pominięto opcjonalny import gracza |
| Dźwięk | 36/36 kombinacji sześciu klas, dwóch języków i trzech głosów, 108 szybkich odsłuchów. W każdej próbie po 30 klatkach akcji przez 40 symulowanych sekund nie pojawiła się zaległa odpowiedź. Świeże odpowiedzi działały 36/36. Mikser miał wyciszone wyjście. Windows zablokował monitorowanie restartu usługi audio |
| Regresja | 92/92 testy Node, w tym porównania z regułami Unity. Audyt gry z audio obejmował 41 widoków interfejsu |

**Wpływ zasięgu.** Przy zwiększonej presji w 12 000 symulowanych trójek z obiema klasami wsparcia liczba zgonów spadła z 34 do 3, a zużycie apteczek z 6363 do 2772. Model zakłada jeden poziom i brak ścian. Nie należy z niego wyciągać wniosków o przeżywalności graczy w pełnej misji sieciowej. Porównanie dwóch ziaren i wyniki solo zawiera [raport B7](B7-Powtarzalnosc.md).

## Powtórzenie z katalogu FrontierUE

```powershell
.\Tools\CheckAres.ps1 -MobilePreview -Width 1440 -Height 810
.\Tools\CheckAres.ps1 -Width 1920 -Height 1080
.\Tools\CheckTouchAudit.ps1 -Slate -Inset -Career
.\Tools\CheckSkies.ps1 -Flights
.\Tools\CheckDialogue.ps1
.\Tools\CheckDialogue.ps1 -Automation
.\Tools\CheckAuthority.ps1 -Mode Combat -Seats 3 -Pilots 2,3
.\Tools\CheckAuthority.ps1 -Mode Suite
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -PilotAudio
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -Route -KitTrial 1
```
