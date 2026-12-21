# Project Frontier — plan wydania na Androida

> **Aktualizacja kampanii.** Dodano mapę 16, Czerwony Arsenał. [Symulacja map 1–15](Symulacja.md) obejmuje nowy balans pięciu klas, obniżenie HP bossów i 80% szansy na skrzynię. Poniższe szacunki pochodzą z wcześniejszego etapu.

**21 grudnia 2026 · Ocena po testach Stacji Polarnej · Praca jednej osoby**

| Cel | Szacowana gotowość | Pozostała praca | Termin przy 20 h tygodniowo |
|---|---:|---:|---|
| Grywalna wersja solo do zamkniętego testu na telefonach (MVP) | **65%** (52–74%) | 320–560 h | 12 kwietnia – 5 lipca 2027 |
| Wersja gotowa do premiery z kampanią solo i kooperacją online | **41%** (32–48%) | 1 340–2 400 h łącznie | 3 kwietnia 2028 – 9 kwietnia 2029 |

**Rekomendacja.** Po Stacji Polarnej wstrzymać dodawanie map do czasu sprawdzenia na telefonie, czy nowy gracz potrafi ukończyć misję, odebrać nagrodę, ulepszyć sprzęt i wrócić po restarcie do tej samej postaci. Największą niewiadomą w wersji solo jest jakość całej rozgrywki na Androidzie. W wersji online najwięcej pracy pochłonie synchronizacja walki i nagród.

## Zakres przyjęty do wyceny

MVP obejmuje 15 map, pięć klas, misje z bossami, łupy, rozwój, bazę, lokalny zapis i interfejs po polsku i angielsku. Celem jest samodzielna gra od pierwszego uruchomienia do końca kampanii na telefonie. Zamknięty test można przeprowadzić bez publicznego wydania.

W prognozie premiery zakładam kooperację dwóch graczy na tych samych mapach, konta, serwerowy zapis wyników i ekwipunku, ranking, czat globalny, wiadomości prywatne oraz obsługę zgłoszeń. Liczba graczy w drużynie jest założeniem roboczym. Gildie internetowe wraz z czatem gildii, PvP, reklamy i zakupy pozostawiam poza wyceną. Włączenie tych funkcji wymaga ponownego oszacowania.

Przed dodaniem stacji, zmian walki i testów ocena wynosiła 63,1% dla MVP i 40,1% dla premiery (wersja `19f9f07`). Po weryfikacji podniosłem oceny kampanii, menu oraz powtarzalnych testów o 5 punktów w każdej kategorii. To daje odpowiednio 1,9 i 1,1 punktu procentowego po uwzględnieniu wag. Zachowałem wcześniejszą ocenę walki ze względu na ryzyko nierównych szans pięciu klas opisane w [audycie balansu](Balans.md).

## Co potwierdzają pliki i testy

| Obszar | Dowód i jego ograniczenia |
|---|---|
| Start gry | W `ProjectSettings/EditorBuildSettings.asset` włączono kolejno `Mapa_2_Hangar`, `Mapa_1`, `SampleScene`. Kampania zmienia światy przez ponowne ładowanie aktywnej sceny w `MissionTravel.cs`. Dodatkowe sceny należy sprawdzić pod kątem zależności przed wyłączeniem z wydania. |
| Kampania | Oba przebiegi `MissionTravel.Survey` objęły 15 map × 3 warianty. Edytor zweryfikował rozmieszczenie, cele, zagrożenia i obiekty przy zatrzymanym czasie gry. Testy katalogu objęły 15 bossów, 26 gatunków i 136 ataków. Do sprawdzenia pozostaje ukończenie wszystkich 45 wariantów w rozgrywce. |
| Klasy i baza | Testy menu i wyposażenia potwierdzają pięć ścieżek XP, 30 węzłów talentów, trzy zestawy na klasę, filtry, obsługę strzelnicy i przykłady migracji. `ColonyPage.cs`, `ResearchTree.cs` i `AresRaid.cs` obsługują rozbudowę, badania i obronę. Potrzebne są pomiary czasu rozwoju od nowej postaci. |
| Zapis | `Campaign/Scripts/PlayerProgression.cs` korzysta z lokalnego `PlayerPrefs`, zabezpiecza część poprzednich danych i rozlicza misję. Trzeba sprawdzić przerwanie zapisu, aktualizację aplikacji i ponowne odebranie nagrody. |
| Android | `FrontierQuality.cs` oferuje cztery profile z celami 30 lub 60 FPS. `FrontierAndroidBuild.cs` buduje testowe APK z licznikiem `FRONTIER_FPS`. Znalezione APK z 17 grudnia poprzedzają ten etap. Brakuje pomiarów obecnej walki na telefonie. |
| Sieć | `GuildLink.cs` i `GuildLedger.cs` obsługują zaproszenia w sieci lokalnej i lokalny skład gildii. `GuildChecks.cs` testuje je bez otwierania połączenia. W repozytorium nie znalazłem działającej synchronizacji walki, kont serwerowych, rankingu ani internetowego czatu. |
| Obsługa gracza | `FrontierLobby.cs` pokazuje zapowiedź sklepu. W `Campaign/Scripts/SoloMenu.cs` skrzynka zawiera przykłady, łączenie kont jest zapowiedziane, a ekran prywatności czeka na treść. Formularz zgłoszeń ma pusty `supportEndpoint` w scenie startowej. Lokalny `SupportRelay` poza repozytorium nie potwierdza wdrożenia usługi. |

Ścieżki dotyczą projektu Unity w katalogu `Project Frontier`. Ścieżki skryptów podano względem `Assets`. Główna logika kampanii jest w `Assets/Campaign/Hangar`. Punkty wejścia testów można znaleźć w `DeckChecks.cs` i `EquipmentChecks.cs`.

## Jak obliczono gotowość

Wagi odzwierciedlają znaczenie obszarów dla danego wydania. W każdym wierszu oceniam zakres funkcji i jakość dowodów. Poziom 0 oznacza brak działającej ścieżki, 25 oznacza prototyp, 50 oznacza integrację podstawowej ścieżki, 75 oznacza powtarzalny test w Unity, a 100 wymaga potwierdzenia kryteriów docelowych. Wartości pośrednie to oceny inżynierskie. Granice pokazują ostrożny i optymistyczny scenariusz przy tej samej wiedzy.

| Obszar | Waga MVP | Waga premiery | Ocena / 100 | Zakres |
|---|---:|---:|---:|---:|
| Sterowanie i walka | 21 | 13 | 85 | 75–90 |
| Mapy, cele, przeciwnicy i bossowie | 18 | 11 | 85 | 75–90 |
| Klasy, wyposażenie, łupy i balans | 14 | 9 | 70 | 55–80 |
| Baza, rozwój i zapis lokalny | 12 | 7 | 65 | 50–75 |
| Pierwsza sesja, menu, języki i czytelność | 10 | 6 | 60 | 45–70 |
| Wydajność, sterowanie dotykowe i stabilność Androida | 15 | 9 | 35 | 20–50 |
| Testy całej kampanii i odtwarzalne wydanie testowe | 10 | 5 | 30 | 20–40 |
| Konta, usługi i zapis serwerowy | 0 | 10 | 5 | 0–10 |
| Wspólna walka online i odtwarzanie sesji | 0 | 13 | 0 | 0–5 |
| Ranking, komunikacja i moderacja | 0 | 7 | 10 | 5–15 |
| Niezawodność usług, monitoring i odzyskiwanie danych | 0 | 6 | 5 | 0–10 |
| Obsługa gracza i przygotowanie publikacji | 0 | 4 | 5 | 0–10 |
| **Suma wag** | **100** | **100** | | |

Wynik to suma iloczynów wagi i oceny podzielona przez 100. Daje to **65,0% dla MVP** i **41,2% dla premiery**. Aby wyznaczyć granice oszacowania, obliczenie powtórzono dla wszystkich dolnych, a następnie wszystkich górnych wartości z kolumny „Zakres”. Nie są to przedziały ufności. Godziny oszacowano oddzielnie dla pozostałych zadań.

**Droga do 80% MVP.** Jeśli po testach pierwsze siedem ocen wyniesie kolejno 90, 85, 80, 80, 75, 80 i 75, suma osiągnie 82%. Podniesienie oceny Androida do 80 i testów kampanii do 75 odpowiada za 11,25 punktu procentowego z tego wzrostu. Utrata zapisu, blokada misji lub powtarzalna awaria wciąż wstrzymują wydanie niezależnie od wyniku.

## Harmonogram jednej osoby

Początek 21 grudnia 2026. Przyjmuję średnio 20 godzin rzeczywistej pracy tygodniowo, łącznie z poprawkami i testami. Etapy następują po sobie. Widełki obejmują powtórki po błędach. Nie doliczam oczekiwania na dostęp do usług, decyzje wydawnicze ani ocenę sklepu. Daty oznaczają gotowość techniczną. Przy 10 h tygodniowo czas kalendarzowy wzrośnie do 32–56 tygodni dla MVP i 134–240 tygodni dla całości.

| Etap | Praca | Termin zakończenia | Warunek przejścia dalej |
|---|---:|---|---|
| 1. Wersja odniesienia na Androida | 20–40 h | 28.12.2026 – 04.01.2027 | Czysta kompilacja, wynik 15 × 3, instalacja, pierwsza misja i zapis po restarcie. Zanotowany identyfikator commita, urządzenie i profil. |
| 2. Przejście kampanii | 80–140 h | 25.01 – 22.02.2027 | Każdy z 45 wariantów ukończony co najmniej raz. Dla każdego bossa udokumentowana reakcja na każdą fazę. Powtórzone testy po poprawkach. |
| 3. Płynność i trwałość postępów | 100–180 h | 01.03 – 26.04.2027 | Trzy klasy telefonów, 20 minut gry na każdym. Na profilu niskim 95% klatek walki do 40 ms. Dziesięć cykli uśpienia i wznowienia oraz aktualizacja bez utraty postępów i duplikacji nagród. |
| 4. Pierwsza godzina i balans | 60–100 h | 22.03 – 31.05.2027 | Pięć klas sprawdzonych na początku, w środku i pod koniec gry. Skorygowane odchylenia z audytu. Co najmniej 4 z 5 nowych testerów kończy pierwszą misję i zakłada nagrodę bez podpowiedzi prowadzącego. |
| 5. Zamknięty test MVP | 60–100 h | 12.04 – 05.07.2027 | Minimum 30 pełnych sesji na ustalonej wersji, brak znanych blokad i utraty danych, spisana lista pozostałych usterek. Zweryfikowany powrót do poprzedniej wersji na kopii testowej. |
| 6. Konta i stan postaci | 140–240 h | 31.05 – 27.09.2027 | Konto testowe, odzyskanie postaci, reguła migracji zapisu lokalnego. Serwer przyznaje każdą nagrodę raz przy ponowieniu żądania. |
| 7. Kooperacja na jednej mapie | 240–420 h | 23.08.2027 – 21.02.2028 | Dwie instancje klienta kończą jedną misję ze wspólnym stanem bossa. Po rozłączeniu i powrocie wynik oraz łupy pozostają spójne. |
| 8. Kooperacja w kampanii | 260–480 h | 22.11.2027 – 07.08.2028 | Test wszystkich map, pięciu klas i wariantów celów. Uzgodnione wyniki także po śmierci, wyjściu gracza i wznowieniu. |
| 9. Ranking i komunikacja | 160–280 h | 17.01 – 13.11.2028 | Ranking przyjmuje zweryfikowane wyniki. Działają wiadomości prywatne, czat globalny, wyciszanie, blokowanie i zgłoszenia. |
| 10. Utrzymanie usług | 140–260 h | 06.03.2028 – 12.02.2029 | Zmierzony koszt sesji, test obciążenia dla uzgodnionej liczby graczy, alarm po awarii i skuteczne odtworzenie kopii danych. |
| 11. Wersja do publikacji | 80–160 h | 03.04.2028 – 09.04.2029 | Zweryfikowane prawa do materiałów, dane aplikacji i opis prywatności, sprawne wsparcie, próbna aktualizacja podpisanej wersji bez skrótów testowych. Publikacja po osobnej decyzji. |

Wcześniejsza data w każdym wierszu zakłada krótszy czas wszystkich poprzednich etapów. Późniejsza zakłada dłuższy czas każdego z nich. Po pierwszych czterech tygodniach należy podstawić faktycznie przepracowane godziny i zmierzony czas przejścia oraz poprawiania map. Ponowna wycena kooperacji jest konieczna po pierwszej wspólnej misji.

## Wyniki kontroli w Unity 6.3 LTS

W scenie `Mapa_2_Hangar` uruchom Play, poczekaj na menu i wybierz poniższe polecenia z menu `Frontier`. Przed kolejnym testem zaczekaj na zakończenie poprzedniego w konsoli.

| Polecenie | Wynik z 21 grudnia 2026 |
|---|---|
| Test menu i klas | Przeszły powroty z 15 map, 14 przejść na następną mapę, ponowny wybór po finale, 15 celów głównych i 45 historii pobocznych. Sprawdzono starsze zapisy, wypłaty, strzelnicę, 10 000 losowań materiałów i 25 150 PD z walk. |
| Test animacji postaci | Przeszło 7 140 próbek chwytu i 3 240 próbek reakcji podczas walki pięciu klas. |
| Test porównań i efektów | Przeszła kontrola m.in. 32 alternatywnych mocowań broni, 425 klatek pokazów zdolności i czterech rodzajów eksplozji. |
| Test bestiariusza | Przeszły manewry, osłony, progi faz, wzory stref i próba czterech walczących jednostek. Potwierdzono powrót na stanowiska i odtworzenie 25 powiązań przeciwników w scenie. Test nie symuluje pełnych walk ze wszystkimi bossami. |
| Test 15 map | W końcowym przebiegu potwierdzono po jednym wyniku dla każdej z 45 par mapa–wariant. Na stacji w każdym wariancie sprawdzono 13 celów głównych i cztery etapy poboczne, 40 stanowisk, cztery kładki z przejściem dołem i 134 przeciwników. |

W pierwszej próbie test nagrody mylnie zakładał, że 100 PD pozostaje na liczniku pierwszego poziomu. Po poprawce sprawdza również punkty zużyte na awans i oba zapisy klas. Nagroda w grze pozostała taka sama. Usunięto też błąd kompilacji materiału lodu. Cztery konfiguracje C# przeszły bez diagnostyki. W końcowym przebiegu konsola gry pokazywała zero ostrzeżeń i błędów. Przy przeładowaniu skryptów osobny dodatek Unity zgłaszał brak identyfikatora użytkownika.

Na Stacji Polarnej średni czas klatki w próbie 45 klatek zatrzymanej sceny w edytorze wyniósł 4,7 ms. Unity raportowało 590 MiB przydzielonej pamięci. Wynik dotyczy całego środowiska edytora. Nie pozwala przewidzieć płynności walki na telefonie.

## Pierwsze 20 godzin

1. **4 h** — odtworzyć poniższe testy na wersji przeznaczonej na telefon. Ograniczyć skrót `H` zadający obrażenia w `Campaign/Scripts/PlayerHealth.cs` do wersji testowych i sprawdzić, czy wersja dla graczy go ignoruje.
2. **4 h** — zbudować APK z licznikiem klatek. Zweryfikować nowy profil na odizolowanych danych testowych oraz aktualizację na kopii wcześniejszego zapisu.
3. **6 h** — przejść mapy 1, 14 i 15, nagrać walkę z bossem i sprawdzić sterowanie dwoma palcami. Zapisać czasy klatek w walce, pamięć, temperaturę, zgony i trudne do odczytania ostrzeżenia.
4. **4 h** — powtórzyć śmierć, przerwanie misji, uśpienie aplikacji, restart po wypłacie oraz powrót do bazy. Porównać XP, przedmioty i stan surowców.
5. **2 h** — uszeregować błędy według skutków dla gracza. Najpierw usunąć przypadki utraty postępów, zawieszenia, niemożności ukończenia misji lub odebrania nagrody.

Do każdego pomiaru zapisać wersję, model telefonu, profil grafiki, mapę, wariant, klasę, poziom, broń i czas sesji. To pozwoli porównać poprawki z wynikiem odniesienia. Wydatki na usługi, publikacja oraz uruchomienie monetyzacji wymagają osobnej decyzji.
