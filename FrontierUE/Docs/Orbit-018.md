# Project Frontier 0.1.8 · sterowanie, radio i widok orbitalny

29 grudnia 2026. Dołączony kod i konfiguracja Androida mają wersję 0.1.8 (9). Sam etap sterowania nie obejmował pakowania. Instalator 0.1.8 przygotowano po dodaniu skrzyń. Zobacz [raport 0.1.8](QA-018.md).

## Jak sprawdzić zmiany

1. Otwórz główne menu. Na górze po lewej jest statek kolonizacyjny nad planetą między dwoma obcymi pazurami. Kafelki trybów są opisane tylko jako PvP i PvE. Zasoby ikony Androida używają tego samego znaku.
2. W ustawieniach sterowania zamień joysticki. Po powrocie do misji na ekranie walki nie ma przycisku zamiany. Profil zachowuje położenie pozostałych przycisków. Wysokość widoku z góry zmienia się płynnie od 9 do 14 m. Przyciski regulują ją o 25 cm. Ustawienie domyślne wynosi 12 m. W profilu mobilnym opisy ruchu i celowania reagują na zamianę joysticków.
3. Przy pierwszym wyborze nicku wpisz np. 7Łódź9 lub 007. Wymagane są 3–20 liter lub cyfr. Spacja na początku lub końcu też blokuje zapis. Wyszukiwanie w lobby pomija wielkość liter. Zachowano zasadę jednokrotnego wyboru i możliwość poprawienia wcześniejszej nieprawidłowej nazwy.
4. Sprawdź strzelnicę, bliski cel, odległy cel i przeszkodę. Celownik korzysta z punktu trafienia. W widoku z góry dla dalekich strzałów zostaje na widocznym odcinku toru. Czerwony krzyżyk ostrzega o bliskiej przeszkodzie. Kąt pionowy w TPP i FPS mieści się między −25° i +30°. Prędkość wynosi 36°/s, martwa strefa osi pionowej joysticka 20%.
5. W hangarze pierwszej mapy spójrz na trzy ekrany w widoku z oczu. NAV pokazuje ruch orbitalny, SCAN przemiata radar, LINK pokazuje statek i telemetrię. Pauza zatrzymuje ruch tła. Po wznowieniu powinien ruszyć bez skoku czasu. Ze starych zdarzeń nie powinny odezwać się głosy. Po wznowieniu działa 3-sekundowa blokada automatycznych wypowiedzi.

## Dowody i ograniczenia

| Próba | Wynik |
|---|---|
| Unreal 5.9 | Kompilacje Windows Development, modułu edytora i natywnego kodu Android ARM64 przeszły. |
| Automaty UE | 44 testy Frontier.Data. SightLine obejmuje 96 kombinacji ustawienia lufy i kontrolę pionu przy 30, 60 i 120 Hz. |
| CheckWindows z PilotControls, MobilePreview i DX11 | 15/15 map w próbie AutoAim, w tym testy przeszkód i przedmiotów. Osobne próby joysticków na mapach 1 i 15. |
| CheckAuthority | Po 46 kontroli dla dwóch klas na mapach 1 i 2, po 3 miejsca. Lokalna symulacja reguł. |
| CheckTouchAudit z marginesami | 1800×810 z obsługą okien Slate i karierą, 342 dotknięcia i 63 402 próbki. 1280×720, 296 dotknięć i 55 749 próbek. Po 20 widoków. Test suwaka sprawdza 9, 14 i 11,5 m oraz reset. Nie wszystkie akcje warunkowe są dostępne w jednej ścieżce. |
| Menu | Scenariusz DeckFlow przeszedł, 41 ujęć. Sprawdzono zmianę 12 → 11,75 → 12 m, zapis wartości ułamkowej oraz walidację nicków. |
| CheckDialogue | 8 symulowanych cykli utraty i odzyskania aktywności, 84 scenariusze miksera i 588 odtworzeń. Bez zaległych odpowiedzi. Sześć zestawów automatycznych przeszło. |
| CheckSkies z Flights | 137 ujęć na 15 mapach. Zmiany próbek między klatkami NAV 85, SCAN 482, LINK 454, kometa 786, mgławica 36. Sprawdzono przywrócenie ręcznie ukrytych warstw. |
| Android | AAPT2 skompilował i połączył osiem wariantów drawable/icon. AndroidRelease.ps1 wylicza Builds/Android/ProjectFrontier-0.1.8.apk z konfiguracji. Kontrola statyczna dotychczasowego APK 0.1.7 potwierdziła podpis i zawartość. |

Próby gry wykonano w Windows, w tym z profilem mobilnym, bez użycia telefonu. Nie sprawdzono na Androidzie launchera, powrotu po rzeczywistym wstrzymaniu aplikacji ani wydajności urządzenia. Testy celowania sprawdzają logikę i przebieg strzałów. Nie dowodzą idealnej zgodności każdego piksela na wszystkich proporcjach ekranu. Nie wykonywano nowych prób online.
