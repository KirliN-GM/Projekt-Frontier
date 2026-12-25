# Skoki i kolizje w kampanii

Zachowaliśmy skok o wysokości 3 m i czasie lotu 0,7 s. O tym, gdzie pilot może wylądować, decyduje rodzaj obiektu. Grunt, rampy, pokłady, niskie skrzynie i osłony pozostają dostępne. Stałe maszyny, poręcze statku, stanowiska aparatury i ściany blokują pilota również podczas skoku. Dodatkowa kolizja ignoruje kamerę i strzały.

Na zboczach gra sprawdza wysokość terenu co 50 cm w zasięgu 6 m od obrysu ściany. Uwzględnia też obrót bryły. Na Stratos ochronę dostało 60 dodatkowych fragmentów ścian przy zmianach wysokości. Przejścia pod nadprożami i po 22 górnych pomostach pozostały otwarte.

## Audyt plików map 1–15

| Mapa | Bryły | Niskie stałe | Niskie dostępne | Osłony taktyczne | Zabezpieczenia łącznie | W tym przy zboczach |
|---|---:|---:|---:|---:|---:|---:|
| 1 · Statek | 154 | 5 | 0 | 1 | 94 | 0 |
| 2 · Khepri | 645 | 3 | 0 | 3 | 120 | 85 |
| 3 · Nereida | 852 | 0 | 0 | 8 | 142 | 100 |
| 4 · Stratos | 515 | 0 | 0 | 5 | 87 | 60 |
| 5 · Eden | 481 | 0 | 0 | 5 | 87 | 60 |
| 6 · Borealis | 666 | 0 | 0 | 6 | 143 | 103 |
| 7 · Vulcan | 714 | 0 | 0 | 7 | 148 | 106 |
| 8 · Helix | 772 | 0 | 0 | 9 | 153 | 105 |
| 9 · Lumen | 835 | 0 | 0 | 10 | 145 | 94 |
| 10 · Nexus | 983 | 0 | 0 | 10 | 191 | 132 |
| 11 · Rusthaven | 1057 | 25 | 76 | 11 | 340 | 0 |
| 12 · Helios | 1265 | 100 | 104 | 11 | 450 | 0 |
| 13 · Ferrum | 974 | 3 | 0 | 11 | 312 | 0 |
| 14 · Night Arcade | 801 | 19 | 12 | 11 | 113 | 0 |
| 15 · Polar Station | 767 | 50 | 12 | 11 | 86 | 0 |
| **Razem** | **11 481** | **205** | **204** | **119** | **2611** | **845** |

Kolumny „niskie” dotyczą brył o wysokości do 150 cm ponad lokalnym terenem. Osłony taktyczne są odrębnymi obiektami. Tabela pomija ruchome obiekty i pojemniki tworzone przez moduł środowiska. Zabezpieczenia przy zboczach są zapobiegawcze. Liczba 845 nie oznacza tylu potwierdzonych przypadków wyjścia poza mapę.

## Odtworzenie testów

W konsoli deweloperskiej Visual Studio, z katalogu projektu, uruchom poniższe polecenia. Test odtworzenia statku korzysta z oryginalnego projektu Unity. Przy innym położeniu ustaw zmienną FRONTIER_UNITY_ASSETS na jego katalog Assets.

```powershell
New-Item -ItemType Directory -Force Saved/WindowsQA/Traversal | Out-Null
cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 /Fo:Saved/WindowsQA/Traversal/FrontierTraversal.obj /Fe:Saved/WindowsQA/Traversal/FrontierTraversal.exe Tools/FrontierTraversal.test.cpp
& .\Saved\WindowsQA\Traversal\FrontierTraversal.exe
node Tools/FrontierTraversal.audit.cjs
node --test Tools/Colony.test.cjs Tools/MapOne.test.cjs Tools/Habitat.test.cjs
node Tools/HabitatLayout.cjs
```

Wyniki offline obejmują 9000 próbek trajektorii i 714 obliczeń przeskoku przez osłonę z pełnym rozbiegiem dla sześciu klas. Przeszło 21 testów danych i tras. Obliczenia nie uwzględniają improwizowanego rozbiegu, opóźnień sterowania ani ruchu wrogów.

Raport obejmuje wyłącznie testy poza silnikiem. Statyczna dostępność bryły nie gwarantuje swobodnego lądowania w każdym miejscu przy sąsiednich obiektach, wąskim przejściu albo pod niskim stropem.

Format FCO5 zachowuje znacznik gruntu, ale pomija nazwy pozostałych obiektów Unity. Dlatego kod rozpoznaje dostępne niskie przeszkody po numerze mapy i trzech wymiarach kolizji z dokładnością do centymetra. Nowa, nierozpoznana konstrukcja domyślnie blokuje skok. Przy kolejnej zmianie geometrii należy sprawdzić wymiary albo dodać jawny typ obiektu do eksportera.
