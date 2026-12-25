# Project Frontier · upadek po śmiertelnym trafieniu · 25 grudnia 2026

## Co zmienia się w grze

Wszystkie sześć klas korzysta z pozy ciała w chwili trafienia, kierunku i siły uderzenia, ostatniej prędkości oraz bezwładności danej klasy. Przez 0,18 s animacja przechodzi płynnie do symulacji. Postać puszcza broń. Magazynek i elementy lufy podążają za nią. Ręce, stopy i głowa reagują niezależnie. W widoku z oczu kamera szuka wolnego miejsca poza hełmem. Widok zza ramienia śledzi upadek, a widok z góry zachowuje dotychczasowe ustawienie.

W dowolnym momencie można ponowić misję. Gra przywraca kamerę, widoczność sprzętu oraz normalne sterowanie szkieletem. Kapsuła rozgrywki pozostaje nieruchoma podczas upadku. Efekt nie zmienia obrażeń, nagród ani zasad punktu kontrolnego.

## Jak działa symulacja

- `FrontierRagdoll.h` integruje 17 punktów z 38 ograniczeniami odległości. Stały krok wynosi 10 ms. W każdym kroku solver wykonuje osiem przebiegów, uwzględnia grawitację, tarcie, odbicie i wygaszenie ruchu. Po 2,4 s zatrzymuje obliczenia.
- `FrontierWorld.cpp` zapamiętuje trafienie oraz wysokość i normalną podłoża. `FrontierRigDeath.cpp` przy pierwszej klatce śmierci sonduje otoczenie w ośmiu kierunkach, następnie odtwarza rotacje kości i ustawia kamerę. W trakcie ruchu postaci po mapie solver jest wyłączony.
- `FrontierDeathMotion.h` oblicza poślizg z wyhamowaniem, lot balistyczny oraz jedno odbicie przeciwnika. Gatunki zachowują własne animacje upadku. Widoczne modele stworzeń wykonują pojedynczy test przestrzeni w kierunku odrzutu. Stary mechaniczny dowódca ma odrębną animację i ten sam model odrzutu.

## Testy samodzielne

Wyniki poniżej dotyczą obliczeń i danych modeli. Ocena gotowego obrazu w silniku wymaga osobnego testu.

| Sprawdzenie | Wynik |
| --- | --- |
| `Tools/Ragdoll.test.cpp` kompilowany w MSVC z `/std:c++20 /O2 /W4 /WX /EHsc` | 1152 trajektorie graczy i 672 przypadki odrzutu przeciwników przeszły test |
| Gracze | 6 klas × 12 kierunków × 4 scenariusze × 4 częstotliwości. Każdy punkt końcowy był identyczny przy 15, 30, 60 i 144 kl./s |
| Scenariusze | Płaskie podłoże, upadek z 530 cm z prędkością początkową, pochylnia, narożnik dwóch ścian |
| Dokładność | Największe odchylenie długości sztywnych połączeń po pierwszych 8 krokach wyniosło 2,720 cm. Maksymalne końcowe przesunięcie wyniosło 0,132 cm na krok |
| Przeciwnicy | 42 identyfikatory × 4 siły trafienia × 4 częstotliwości. Kontrola wysokości, wyhamowania i zakończenia odbicia |
| `node Tools/Creature.test.cjs` | 42 osobne siatki, 758 kości, 2142 pozy i 42 obrazy atlasu przeszły kontrolę |
| Regresja | Przeszły testy `FrontierRig`, `Locomotion`, `OperatorAction` i asercje kompilacyjne `Motion` |

## Kontrola w Unreal Engine

W konfiguracji Development można uruchomić testy `Frontier.Data.Ragdoll`, `Frontier.Data.EnemyBudget` i `Frontier.Data.PilotRig`. Pierwszy test sprawdza poprawność transformacji oraz zgodność wylotu broni z osią symulacji dla sześciu klas i ośmiu kierunków.

Przykładowe uruchomienie z katalogu projektu po przebudowaniu Win64 Development

```powershell
& ".\Builds\Windows\Frontier.exe" "/Game/Maps/RedArsenal?Mission=8?Pilot=5?Launch" -FrontierVerify -FrontierDeathAudit -FrontierDeathView=2 -benchmark -fps=30 -seconds=7 -NoVSync
```

Wybierz `Pilot=0` do `Pilot=5`. Parametr `-FrontierDeathView` ustawia widok z góry (0), zza ramienia (1) lub z oczu (2). Test działa bez równoległych prób lotu, walki i trasy. Wprowadza śmiertelne trafienie w 37. klatce, zamawia cztery ujęcia i ponawia misję. Sprawdź w logu `FRONTIER_DEATH PASS` oraz cztery świeże, poprawnie wyrenderowane pliki od `Map8-Death-5-2-0.png` do `Map8-Death-5-2-3.png` w katalogu zrzutów UE. Licznik w logu mierzy zgłoszone żądania zrzutu. Przy ocenie obrazów zwróć uwagę na osadzenie stóp, rękawic, broni, pozycję kamery i ewentualne przenikanie osłon.

## Ograniczenia

To lokalna symulacja wizualna. Solver gracza przybliża otoczenie płaszczyzną podłoża i ścianami z chwili trafienia. Na krawędzi schodów, między poziomami lub przy bardzo niskich przeszkodach fragment pancerza lub broni może przeciąć geometrię. Złożone ciała przeciwników korzystają z animacji gatunkowej i fizyki odrzutu całego modelu. Pełna symulacja kości dotyczy sześciu klas graczy. Przed multiplayerem trzeba uzgodnić źródło śmiertelnego trafienia oraz sposób przekazania impulsu i zdarzenia odrodzenia klientom.
