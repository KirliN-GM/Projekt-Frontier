# Project Frontier · Windows i edytor UE 5.9

Uruchom grę przez `Builds\Windows\Frontier.exe` albo wybierz **Play** w projekcie Frontier. Wersja Android 0.1.4 pozostała bez zmian.

## Sterowanie i walka

**Ustawienia → Układ i czułość HUD** zawiera trzy niezależne układy A, B i C. Dotychczasowy układ trafia do A. Wybierz literę, ustaw położenie, wielkość, widoczność i czułość elementów, a potem wybierz **Zastosuj**. Możesz edytować kilka profili podczas jednej wizyty. **Anuluj** wycofuje całą sesję, a reset dotyczy tylko wybranego profilu. Zamiana stron i wybór automatycznego lub ręcznego celowania są wspólne.

**Kierunek ataku** pokazują krótkie łuki względem kamery. Działają w widoku z góry, zza ramienia i z oczu postaci. Trafienia z podobnego kierunku odświeżają jeden łuk. Naraz widać do czterech kierunków.

**Trafienie przeciwnika** daje biały znacznik. Turkus oznacza pancerz, bursztyn jego przełamanie, a czerwony znacznik pokonanie wroga. Eksplozje mają falę uderzeniową i odłamki. Gra ogranicza liczbę równocześnie widocznych efektów na urządzeniach mobilnych. Postać i przeciwnicy reagują na śmierć upadkiem.

**Po ewakuacji** raport pokazuje czas w akcji, liczbę strzałów, pokonanych przeciwników z bossem, zgony i wynik celów. Liczniki zachowują dane po odrodzeniu. W raporcie znajdziesz postęp klasy, nagrody i przedmioty z tej misji. Oznaczenie „W dostawie” wskazuje sprzęt oczekujący na odbiór. Gdy nie uda się zapisać kariery, gra wyświetli ostrzeżenie i nie pokaże nagród jako przyznanych. Możesz pominąć odsłanianie nagród i wrócić do menu.

## Wydajność

**Ustawienia → Grafika → 3D / Auto** działa w ścieżce mobilnej. Przełącznik pozwala wybrać stałą skalę. W trybie automatycznym powtarzające się opóźnienia obniżają skalę sceny o 4 punkty procentowe. Cztery stabilne okna pomiaru pozwalają odzyskać 2 punkty. Interfejs pozostaje w rozdzielczości wyjściowej. Zwykła wersja PC używa stałej skali. Aby zobaczyć mobilne ustawienia na Windows, uruchom wersję Development z parametrem `-FrontierMobileQA`.

**Przeciwnicy** wykorzystują wspólne obliczenia dla powtarzających się punktów, normalnych i kolorów siatki. Patrole raz na klatkę ustalają granice widoku, a jednostki w polu sprawdzają rozstawienie i łączność na krótszej liście sąsiadów. Widoczność w kamerze nie warunkuje zadawania obrażeń.

## Wyniki testów z 24 grudnia 2026

| Próba | Wynik |
|---|---|
| Win64 Development i FrontierEditor | Obie kompilacje udane |
| Automatyczne testy UE | 16/16, w tym zapis profili, budżet renderowania, przeciwnicy, raport i kierunki ataku |
| Interfejs PL i EN | Po 35 widoków w grze na Windows i w trybie mobilnym 1280 × 720, kolejne 35 przez UnrealEditor w trybie gry 1600 × 720 |
| Sterowanie | Automatyczne celowanie na 16/16 map, drążki na 1 i 16 |
| Trasy bojowe | Wszystkie 16 ukończone. Po jednym przejściu z odrodzeniami, klasy rotowane między mapami |
| Automatyczna skala | Przy zadanych czasach klatek konsola UE potwierdziła spadek do 55% i odzyskanie 74% |
| Siatki przeciwników | Porównano 42 modele w 6 pozach. Pozycje i normalne zgodne w granicach tolerancji, kolory identyczne. Liczba transformacji spadła z 369 266 do 186 426 |

W teście tras bot zginął 77 razy. Wyniki dla map 1–8 wyniosły kolejno 2, 2, 4, 3, 4, 3, 3 i 6. Dla map 9–16 było to 5, 6, 5, 7, 8, 4, 9 i 6. Próbka jest zbyt mała do oceny balansu klas. Przejścia testowe nie dopisują łupów do kariery. Scenariusze raportu obejmowały przykładowy zestaw trzech przedmiotów, brak sprzętu i błąd zapisu. Sześć zrzutów z gry znajduje się lokalnie w `Builds\Windows\QA-UE`.

### Czas procesora na klatkę symulacji

W osobnej próbie wykonano po dwa przejścia każdej trasy przed i po zmianach, kolejno na jednym komputerze. Zsumowano czas CPU procesu od startu do wyjścia i podzielono przez sumę klatek symulacji. Rysowanie świata było wyłączone. Tego pomiaru nie można przeliczyć na wzrost FPS telefonu.

| Mapa | Klatki przed i po | Przed | Po |
|---|---|---:|---:|
| 1 | 10 388 i 10 388 | 7,978 ms | 7,033 ms |
| 9 | 17 154 i 20 956 | 7,697 ms | 6,564 ms |
| 16 | 23 761 i 33 552 | 5,962 ms | 4,735 ms |

Najlepiej porównywalna jest mapa 1. Na obu wersjach trasa miała tę samą długość i liczbę odrodzeń, a średni koszt CPU na klatkę spadł o 11,8%. Na pozostałych mapach bot pokonał dłuższą drogę po śmierci. Na mapie 16 wzrosła liczba zgonów z 5 do 6 w każdej próbie i cały przebieg zużył więcej czasu CPU mimo niższego kosztu na klatkę.

Próby uruchamiają skrypty `Tools\CheckWindows.ps1` z opcjami `-DX11 -MobilePreview` i osobno `-PilotControls`, `-PilotAudio` lub `-Route`, a także `Tools\CheckMenu.ps1 -MobilePreview -Width 1600 -Height 720`. W tym etapie nie budowano ani nie testowano pakietu na Androida.
