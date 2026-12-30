# Kontynuacja misji PvE

Po ewakuacji pierwszy dotyk przycisku „Pokaż nagrody” skraca animację. Dopiero na ekranie raportu gracz wybiera dalszą drogę. Zatwierdzenie podróży blokuje kolejne dotknięcia. Brak zapisu nagrody nie odblokowuje kolejnej mapy.

| Tryb | Dostępne działania |
| --- | --- |
| Kampania | „Kontynuuj” uruchamia następną odblokowaną misję wybraną klasą. Po 15 następuje 17. Po 21 można powtórzyć finał. „Menu” zapamiętuje kolejną mapę. |
| Kooperacja lokalna po wygranej | „Powtórz” uruchamia tę samą mapę. „Zmień mapę” otwiera 20 kafelków, dotknięcie wybranego uruchamia nową instancję. „Kontynuuj” prowadzi na następną mapę, z 21 wraca na 1. |
| Kooperacja lokalna po porażce drużyny | „Kontynuuj · Powtórz” rozpoczyna nową próbę od początku. Można także wybrać inną mapę lub wrócić do menu. |
| Survival | Po każdej trzeciej fali gra przyznaje nagrodę i automatycznie prowadzi do następnego etapu. Po śmierci „Kontynuuj · Od nowa” uruchamia nową próbę. |

Po zakończeniu kooperacji przycisk „Menu” zachowuje założyciela, pozostałych członków, klasy, wybraną mapę oraz prywatność lobby. Licznik składu jest widoczny na karcie PvE. W menu wybierz PvE, kooperację, mapę i start, aby wrócić do swojego lobby. Wyjście z lobby wymaga osobnego działania. Odejście z trwającej misji, zakończenie obserwacji i utrata połączenia nadal mają odrębne zasady.

Skład lokalny i profile SI pozostają w pamięci bieżącej sesji gry. Każda kolejna wyprawa dostaje nowy identyfikator, początkowy punkt odrodzenia i po trzy życia. Ponowne ukończenie tej samej mapy przyznaje każdemu uprawnionemu kolejną skrzynię. Drugie rozliczenie tej samej instancji jest odrzucane. Kampania, survival i PvP nie uruchamiają składu PvE bez jawnej dyspozycji.

## Sprawdzenie w UE

- Test automatyczny `Frontier.Data.Continuation` obejmuje kolejność map, obszary dotyku wszystkich przycisków i kafelków, PIN, uprawnienia gospodarza, zmianę mapy, powtórkę, reset żyć po porażce oraz obsługę graczy, którzy opuścili drużynę.
- Scenariusz `-FrontierLobbyTest -FrontierCrewTravel -FrontierCrewPay -FrontierCrewContinue` wymaga renderowania, 30 klatek na sekundę i pustego katalogu testowego wskazanego przez `-UserDir`. Uruchomienie zaczyna się na `/Game/Maps/RedArsenal`. Scenariusz używa przycisków lobby i bezpośrednio przekazuje współrzędne do obsługi raportu. Przygotowuje kontrolowany stan końca walki, następuje rzeczywiste rozliczenie i wczytanie poziomu. Nie mierzy skuteczności walki ani jakości połączenia sieciowego.
- Oczekiwany znacznik to `FRONTIER_CONTINUE PASS maps=4,4,17 chests=9 party=3 home=1`. Oznacza zachowanie trzech tożsamości i klas, trzy oddzielne wyprawy, dziewięć skrzyń łącznie, sprawdzenie anulowania wyboru mapy i powrót do menu ze składem.

## Wyniki z 30 grudnia 2026

| Próba | Wynik w UE | Log w Saved/WindowsQA/Frontier14 |
| --- | --- | --- |
| Reguły kontynuacji i kooperacji | `Frontier.Data.Continuation` oraz `Frontier.Data.CoopPolicy` zakończone sukcesem | `auto4/test.log` |
| 4 → 4 → 17 → menu | 3 rozliczenia, 9 skrzyń, 3 odrębne profile, zachowany prywatny skład | `crew2/test.log` |
| Sterowanie survivalem | Symulowany dotyk przy 1800 × 810. Nowa próba i powrót do menu zaliczone | `testModes1.txt` |

Odrębne sprawdzenie współrzędnych 30 przycisków i kafelków w ośmiu rozmiarach ekranu dało 6000 poprawnych trafień na 6000 prób. To kontrola matematyczna układu, bez pomiarów telefonu. Po pierwszej próbie przejścia między poziomami zmieniono moment zapisywania zrzutów i utrzymano widoczność przycisków w ostatniej klatce przed ładowaniem.
