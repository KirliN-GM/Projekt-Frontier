# Frontier UE • Baza Ares i kampania

W głównym folderze gry uruchom **Frontier.cmd**. W edytorze wybierz **Play**. Do zarządzania bazą i przedmiotami wróć z misji do menu głównego.

## Co sprawdzić w grze

| Miejsce | Działanie | Spodziewany efekt |
|---|---|---|
| Baza → Rozbudowa | Zacznij od magazynu i centrali, następnie zbuduj zbrojownię. | Koszt zależy od poziomu i klas materiałów. Dostępne są też radar gildii, technologia i fortyfikacje. |
| Baza → Badania | Wybierz klasę, odblokowany talent i poziom badań. | Laboratorium wzmacnia wyszkolony talent. Każda klasa ma 6 kierunków po 3 rangi. |
| Baza → Obrona | Przy centrali na poziomie 5 i fortyfikacjach na poziomie 1 rozpocznij obronę. | Wybierz jeden z trzech kierunków ostrzału, używaj osłony, przeciążenia i naprawy. Po trzech falach odbierz nagrodę. |
| Ekwipunek → Warsztat | Wskaż przedmiot w plecaku. Wybierz czynność i potwierdź wycenę. | Zmianę zobaczysz w parametrach sprzętu. Uzbrojenie i pancerze obsługują 20 rang, trzy osprzęty i pięć kolorów oprócz standardowego. |
| Magazyn | Obejrzyj oczekujące dostawy. Wskaż otrzymywany i odkładany przedmiot lub stos. | Wyposażenie nie ginie, gdy brakuje miejsca. Materiały z kolejki są dostępne do budowy. |
| Bestiariusz | Wybierz gatunek i numer mapy lub bossa. | Zobaczysz kartę modelu, poziom obrony, ataki i liczbę pokonań. Cztery gatunki bossów mają odsyłacze do poszczególnych misji. |
| Misja | Stań na skanerze ukrytego pomieszczenia na sekundę. Po otwarciu drzwi podejdź do skrzyni. | Schowek dodaje od 10 do 40 materiałów przy udanej ewakuacji. |
| Ewakuacja | Obejrzyj animację lub naciśnij **R**, aby odsłonić nagrody. | Kolejne **R** po odsłonięciu wraca do menu. Przedmioty są rozliczane tylko raz. |

## Zasady i zgodność

- Łączenie wymaga co najmniej epickiej rzadkości i dwóch identycznych egzemplarzy z 1–4 gwiazdkami. Drugi musi być wolny, bez modyfikacji i poza ulubionymi. Pancerze muszą mieć ten sam ciężar. Wzmocniony egzemplarz zachowuje tożsamość.
- Recykling chroni ulubione, wszystkie przypisania klas, drugą broń i ostatnią podstawową sztukę broni startowej. Zwraca materiały o rzadkości przedmiotu.
- Plecak ma 10 miejsc, magazyn rozbudowuje się do 600. Stos mieści 50 jednostek. UE grupuje materiały według sześciu rzadkości. Unity prowadziło też odrębne warianty wewnątrz rzadkości. Starszy sprzęt ponad limitem pozostaje dostępny.
- Import Unity przenosi poziomy budynków, badania, wygrane obrony i 26 liczników gatunków. Zapis z poprzedniego etapu może odtworzyć te pola z zachowanego dokumentu Unity. Liczniki 16 konkretnych bossów zbierane są od tego etapu. Radar gildii wyświetla rozwój lokalny, usługa gildii pozostaje poza tym zakresem.
- Modele przeciwników korzystają z odtworzonej geometrii i ruchu Unity. Komendant na mapie 16 zachował wcześniejszy osobny model w walce. Plansza poniżej pochodzi z atlasu bestiariusza renderowanego na CPU. Oświetlenie gry może wyglądać inaczej.
- Na mapach działa pięć typów warunków środowiskowych, w tym awarie filtracji, śnieg, deszcz, zarodniki i piasek. Występują czasowe leczenie, tarcza oraz zlecenie pokonania trzech wrogów w 30 sekund za 6 materiałów. Rozmieszczenie 563 zniszczalnych obiektów i 16 skrytek uwzględnia geometrię UE. Na mapach 6–10 są też pola naciskowe.

![Karty bossów](Bossowie.png)

## Dowody i ograniczenia

| Sprawdzenie | Wynik |
|---|---|
| UnrealBuildTool, FrontierEditor, Win64 Development | Moduł skompilowany i połączony. Kompilator MSVC 14.52 jest nowszy niż preferowany przez silnik. |
| Regresja kampanii poza silnikiem | 80/80 wariantów, 5 klas × 16 map, 685 fal, 4095 przeciwników, 535 celów głównych, 225 paneli, 80 bossów. Cztery uszkodzone przypadki kontrolne prawidłowo odrzucone. |
| C++17 i C++20 | 13 zestawów sprawdzonych w obu standardach. Warsztat obejmuje 2424 przypadki macierzy oraz dodatkowe testy ochrony sprzętu, kolejki i animacji. |
| Baza i zdarzenia | 119 ulepszeń budynków, 90 rang badań, 1200 prób obrony i 1024 przebiegi zegara zdarzeń. |
| Zasoby | 42 unikalne modele, 758 kości, 2142 pozy, zgodność 42 kart z geometrią i 140 ataków z danymi kampanii. |

Test kampanii zakłada idealne celowanie i uniki. Obejmuje reguły postępu, panele, amunicję, fazy bossów i ewakuację. Nie mierzy liczby śmierci, nawigacji, fizyki, zadań pobocznych, jakości obrazu ani wydajności na urządzeniu.

Do powtórzenia poza silnikiem służą `node Tools/Sortie.test.cjs`, `node Tools/WorldSites.cjs`, `node Tools/Creature.test.cjs` i `node Tools/Guide.cjs --check`. Pełny zestaw korzysta też z plików źródłowych Unity.

Pełne przejścia w UE po zmianach pozostają do sprawdzenia. Przygotowano testy silnikowe w `Tools/CheckNative.ps1 -DataOnly`, `Tools/CheckMenu.ps1` i `Tools/CheckCampaign.ps1`. Wariant `-Traversal` przyspiesza przejście między celami, zalicza panele i zadaje kontrolowane obrażenia bossom. Wymaga osobnego sprawdzenia ręcznej trasy oraz zwykłej walki. Skrypty silnikowe uruchamiają UE i mogą spowodować połączenie z usługami Epic.
