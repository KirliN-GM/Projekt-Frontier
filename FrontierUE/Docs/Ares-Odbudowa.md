# Odbudowa kolonii Ares

## Początek

Wybierz **Baza → Rozbudowa → Centrala → Odbuduj**. Po pierwszych 15 sekundach możesz postawić magazyn. Jego pierwszy poziom kosztuje 80 kredytów i 10 sztuk złomu. Następnie rozwiń centralę do poziomu 2, aby odblokować zbrojownię.

Wszystkie sześć obiektów zaczyna na poziomie 0. Pierwsza naprawa przywraca działanie obiektu, druga usuwa pozostałe zniszczenia. Kolejne poziomy rozwijają jego możliwości. Maksymalny poziom każdego obiektu wynosi 20. Poziom pozostałych budynków nie może przekroczyć poziomu centrali.

| Obiekt | Co jest potrzebne do pierwszej budowy | Czas pierwszej budowy |
|---|---|---|
| Centrala | Bez opłat | 15 s |
| Magazyn | Centrala 1 | 20 s |
| Zbrojownia | Centrala 2 i magazyn 1 | 25 s |
| Radar orbitalny | Centrala 3 i zbrojownia 1 | 30 s |
| Laboratorium | Centrala 4 i radar 1 | 35 s |
| Fortyfikacje | Centrala 5 i laboratorium 1 | 40 s |

Przed dalszą rozbudową centrali postaw po jednym poziomie każdego odblokowanego budynku. Do czasu pierwszej budowy dolicz 10 sekund za każdy już ukończony poziom wybranego obiektu oraz 5 sekund razy kwadrat tego poziomu. Najdłużej trwa ostatnia rozbudowa fortyfikacji, 33 minuty i 55 sekund.

## Zapisy i czas

Jedna ekipa pracuje przy jednym obiekcie. Materiały i kredyty są rozliczane przy rozpoczęciu. Postęp jest widoczny na dolnym przycisku budynku, w prawym panelu i oknie szczegółów. Opuszczenie bazy i zamknięcie aplikacji nie wstrzymuje prac. Podczas odbudowy centrali lub murów trzeba poczekać z rozpoczęciem obrony.

Przy pierwszym odczycie starszej kariery gra sprowadza poziomy obiektów do zera. Zachowuje przedmioty, wyposażenie, zasoby, historię misji, obron i odkryte badania. Premie z badań wracają w miarę odbudowy laboratorium. Do odzyskania premii potrzebny jest też właściwy talent klasy. Magazyn wraca do pojemności plecaka, czyli 10 miejsc. Wcześniejszy sprzęt pozostaje w ekwipunku, nawet gdy zajmuje więcej miejsc. Surowce oczekujące na półkę można wykorzystać do odbudowy.

Zapis kariery w wersji 8 zawiera znacznik migracji `SiteEpoch`, numer obiektu `WorkSite` i termin w sekundach UTC `WorkDueUtc`. Przy wczytywaniu gra oblicza stan bez zapisywania do plików. Kolejna udana transakcja utrwala migrację i zakończone zlecenia. W trakcie sesji gra sprawdza termin w menu głównym i w bazie. Błąd zapisu końcowego pozostawia opłacone zlecenie do ponownej próby. Zegar pochodzi z urządzenia. Ręczna zmiana daty może skrócić albo wydłużyć budowę.

## Kontrola zmian

- `Tools/Base.test.cpp` sprawdza wszystkie 120 budów, każdą sekundę oczekiwania, błędne zlecenia, badania i obronę. Plik można skompilować w C++17 bez uruchamiania UE.
- `node --test Tools/Base.test.cjs` sprawdza połączenia z kodem gry. Zmienna `FRONTIER_UNITY_ASSETS` wskazująca katalog Assets pierwotnego projektu umożliwia dodatkowe porównanie cen i mechanik.
- Test UE `Frontier.Data.Reconstruction` używa zapisu w pamięci. Obejmuje migrację, brak podwójnego pobrania opłaty, ponowne wczytanie, błędy zapisu i dostawy do odbudowanego magazynu.
- Po kompilacji modułu FrontierEditor uruchom `./Tools/CheckAres.ps1 -MobilePreview`. Skrypt uruchamia UE w trybie gry z tymczasową karierą, sprawdza etapy odbudowy i ruch w kolonii oraz zbiera 11 ujęć. Terminy zmienia wyłącznie w profilu testowym. Osobną próbę interfejsu dotykowego uruchamia `./Tools/CheckTouchAudit.ps1 -Inset -Slate -Career`.
