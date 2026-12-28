# Project Frontier · gotowość do kooperacji

Stan z 26 grudnia 2026 r. Zakres obejmuje kampanię 1–15. [Plan kooperacji](Plan-kooperacji.md) zawiera bieżące oceny i decyzje oraz opis lokalnego wariantu PvE. Poniżej są kryteria odbioru kolejnych prac.

**Kolejny krok sieciowy to C10.** Przenieść do wspólnej symulacji walkę z kampanii i umiejętności sześciu klas. W B7 [zmierzono przeżywalność](B7-Balance.md), ukończono [90 pełnych tras w UE](B7-Przejscia.md) i [18 powtórzeń z zaburzeniami celowania](B7-Pozne-mapy.md). Pozostają testy z ludźmi i pomiary B8 na urządzeniach.

## Co już mamy

- Sześć klas, ruch, trzy kamery, celowanie ręczne i wspomagane, zestawy uzbrojenia, postęp klas i wspólne zasoby. Model obrażeń rozróżnia życie i pancerz.
- Dwie ścieżki misji. Na statku za sektory i strażników odpowiada `FFrontierPatrol`. Na powierzchni działają `FFrontierField` i `FFrontierDuel`. Są cele, terminale, boss, ekstrakcja, dwa poziomy i ewakuacja.
- `FrontierPowers.cpp` zawiera reguły wsparcia i lokalne sprawdzenia uprawnień dla Medyka i Technika. Nie ma jeszcze pełnego przesyłania stanu drużyny między procesami.
- W A5 tryb gry sprawdza właściciela, klasę i kolejność poleceń, a symulacja wyznacza trafienie z kierunku, sprawdza osłony i oblicza skutek. Test bez kontrolera działa w jednym procesie UE. Dla niezależnych klientów pozostaje powiązanie połączenia z miejscem w drużynie, transport poleceń oraz replikacja.
- `Tools/CheckAuthority.ps1` sprawdza klasy i mapy. Parametr `-Mode Suite` uruchamia testy automatyczne, a `-Mode Audio` sprawdza mikser na Windows. Dane wystrzałów są w `Content/FrontierData/Gunshots.bin`. Parametry odtworzenia prób zawiera plan kooperacji.
- W A6 `FrontierLedger.cpp` przypisuje nagrodę do właściciela i misji. Numer użycia apteczki obejmuje wszystkie trzy sloty jednego gracza. `FrontierCareer.cpp` sprawdza właściciela, rewizję i sumę kontrolną oraz odzyskuje zatwierdzony stan z dziennika. `Tools/CheckCareer.ps1` sprawdza odczyt po restartach na oddzielnych profilach. Postęp online wymaga uwierzytelnienia na serwerze. Lokalnego identyfikatora nie wolno używać jako poświadczenia.
- Sterowanie zawsze należy do własnej postaci. Po trzeciej śmierci kamera obserwuje sojusznika. Gracz nie może wydawać mu poleceń, zmieniać jego klasy, używać jego przedmiotów ani odzyskać w ten sposób życia. Przy dołączaniu i powrocie klienta serwer musi utrzymać tę samą zasadę.
- W misji odczyt urządzeń w `FrontierInput.cpp` tworzy zamiar. Wariant testowy używa tego samego wejścia z `FrontierRoute.cpp`. `FrontierMissionTick.cpp` prowadzi przebieg klatki także bez lokalnego kontrolera. `FrontierSimulation.cpp` rozstrzyga ruch, strzał, leczenie i zdolności. Stan świata należy do `AFrontierMissionState`. Pierwszy pilot wykonuje wspólny krok symulacji. Kolejni używają tego samego stanu.
- `AFrontierMode` sprawdza wynik dla obu typów map. Tożsamość, pozostałe życia i statystyki MVP trafiają do `AFrontierMemberState`. Komponent `UFrontierPilotKit` zawiera stan ciała, broni, ruchu i kolejki poleceń. W lokalnym składzie sojusznikami nadal kieruje automat.
- Po zakończeniu misji wynik jest zamrożony. Jeden uprawniony uczestnik otrzymuje tytuł MVP. Osobne skrzynie i wielkość nagród są niezależne od wyróżnienia.
- Testy lokalne sprawdzają logikę, interfejs i przejście kampanii. Nie obejmują opóźnień sieciowych ani współbieżności dwóch klientów.

## Przed podłączeniem drugiego gracza

| Nr | Zadanie | Gotowe, kiedy… |
|---|---|---|
| 1 | PvE dla maksymalnie trzech osób, otwarte lub prywatne lobby z kodem, osobisty łup i trzy życia na osobę. | Reguły rozpoczęcia i zamknięcia sesji, pauzy, dołączenia, opuszczenia, porażki i wypłat dają powtarzalny wynik w teście lokalnym. Zdolności drużynowe i obrażenia pośrednie od obiektów wymagają testu dwóch klientów w punkcie 10. |
| 2 | Oddzielić wejście, HUD, kamerę, animacje i audio od logiki. Klient zgłasza zamiar ruchu, strzału lub użycia slotu. | Misja działa bez lokalnego kontrolera, ekranu i dźwięku. Wysłanie tego samego polecenia drugi raz nie zwiększa efektu. |
| 3 | Utworzyć jeden stan misji. Reguły wygranej trzyma GameMode, wspólny postęp GameState, dane gracza PlayerState, a rzeczy postaci jej komponenty. | Drugi pilot nie tworzy nowego świata. Cele, bramy, zegar, boss, terminal, pogoda i odlot są pojedyncze na misję. Działa też wariant statku. |
| 4 | Nadać trwałe identyfikatory przeciwnikom, kontenerom i interakcjom. Zastąpić rozpoznawanie niskich brył po wymiarach jawnym typem przy eksporcie. | Dwie instancje tej samej wersji danych tworzą ten sam spis obiektów. Odtworzenie zapisanego stanu nie przywraca wysadzonych beczek ani niewidzialnych kolizji. |
| 5 | Ujednolicić rozstrzyganie walki. Walidować klasę, broń, zasięg, szybkostrzelność, amunicję, osłony, skok, unik, zdolności, leczenie i eksplozje. | Ten sam scenariusz działa przy różnych FPS. Serwer będzie mógł zweryfikować trafienie z kierunku strzału. Efekt ragdoll nie zmienia pozycji kapsuły, wyniku ani listy trafień. |
| 6 | Zaprojektować rozliczenie ekwipunku i kont. Oddzielić profil treningowy i lokalny od przyszłego postępu online. | Identyfikator misji i gracza pozwala powtórzyć zapis po zerwaniu połączenia. Nagroda, XP i waluta trafiają do profilu raz. Zużyta apteczka znika raz. Konflikt rewizji lub błąd zapisu nie duplikuje nagród. |
| 7 | Zmierzyć skuteczność sześciu klas zgodnie z rolą oraz wpływ apteczek. Wykonano po 1000 par prób na każdą kombinację klasy i mapy przy identycznych zestawach map, poziomów, ekwipunku i zachowaniach. | Osobno są wyniki świeżego profilu i rozwiniętej kariery, śmierci na próbę, ukończenia, czas zabijania, wykorzystane i zmarnowane leczenie oraz zużycie przy bossie. Oceniamy także metody celowania, skuteczne leczenie i wkład w cele drużyny. Celowo utrzymujemy niższe obrażenia Medyka od Tytana i Szturmowca oraz przewagę Medyka nad Tytanem w przeżywalności. Równe DPS i liczby śmierci nie są celem. |
| 8 | Ustalić budżet mobilny pomiarem na urządzeniach. Obciążyć najcięższy widok, bossa, wiele jednoczesnych trafień, transport, zapis apteczki i upadek. | Są czasy CPU i GPU, 95. i 99. percentyl czasu klatki, pamięć, zużycie baterii oraz termika po 20 minutach. Punkt wyjścia to 30 FPS na słabszym telefonie i 60 na mocniejszym. Podgląd mobilny na PC tego nie potwierdza. |

Punkty 1–6 blokują miarodajny prototyp ze wspólnym stanem. Pomiary 7–8 warto zacząć od razu i powtarzać po podłączeniu drugiego gracza. Brak wersji sklepowej ani kompletu dodatków kosmetycznych nie blokuje prototypu.

## Pierwszy etap sieciowy i warunki rozszerzenia testów

9. **Oddzielne procesy na mapach 1–15.** Sprawdzić lokalnego gospodarza z klientem oraz oddzielny proces serwera bez renderowania z 3, 6 i 10 klientami. Mierzyć ruch, obroty, korektę pozycji i pomijanie aktualizacji odległych przeciwników. Po trzech śmierciach pozwolić wyłącznie na obserwowanie żywych sojuszników. Wyjście zwalnia gracza do następnej sesji. Przyznawać jego nagrodę po wyniku, dokładnie raz. Na tej samej mapie w tym samym trybie powtarzać pierwszą zawartość. Zapis online będzie wymagał autorytatywnego serwera kont.
10. **Wspólna walka.** Dwie osoby strzelają jednocześnie do tej samej beczki i bossa. Wszyscy widzą ten sam wynik, eksplozja występuje raz. Medyk i Technik wspierają właściwych sojuszników. Pauza jednego gracza otwiera jego menu, bez zatrzymania pozostałych.
11. **Pełna misja i odzyskiwanie sesji.** Połączyć lobby, wybór klasy, gotowość, lądowanie, rozdzielenie drużyny między piętrami, terminale, śmierć, ponowne dołączenie, nagrody i powrót. Przerwać sesję przy otwieraniu skrzyni. Sprawdzić odtworzenie stanu po wznowieniu i po wyjściu gospodarza.
12. **Próby z opóźnieniami.** Porównać 0, 60, 120 i 200 ms RTT oraz 0, 1 i 5% strat pakietów, zmienne opóźnienia, przejście Wi-Fi–LTE i uśpienie aplikacji. Mierzyć korekty pozycji, liczbę rozbieżności, użycie łącza, czas wznowienia i piki pamięci. Powtórzyć scenariusz na wszystkich 15 mapach.
13. **Przed udostępnieniem testów zewnętrznych.** Wybrać usługę sesji i uwierzytelniania, środowisko testowe, sposób wygaszania sesji, migrację zapisów i procedurę powrotu do wcześniejszej wersji. Ustalić koszty, regiony serwera, zakres logów bez sekretów, procedurę usunięcia konta, obsługę zgłoszeń i zgodność wersji klientów. Osobno ocenić obsługę gildii, handlu i płatności.

**Kryterium przejścia do szerszych testów.** Po pełnym cyklu misji, ponownym połączeniu i powtórzeniu ostatniego żądania wszyscy gracze muszą widzieć te same cele i stan świata, a każdy profil dokładnie jeden wynik. Powtórzyć test z dwiema i trzema osobami. Utrata lub powielenie przedmiotu, drugie przyznanie nagrody, samoczynny obrót przy celowaniu i możliwość ominięcia bramy skokiem blokują rozszerzenie testów.
