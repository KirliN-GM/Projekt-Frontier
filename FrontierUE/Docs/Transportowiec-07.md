# Transportowiec 07 na Khepri

Ta zmiana jest oparta na publicznej wersji z 30 grudnia 2026 r. W tej wersji transportowiec składał się z brył, a wszystkie koła dostawały ten sam obrót zależny od odległości w osi X. Przed zastosowaniem na komputerze z nowszym modelem trzeba porównać obie wersje. Nie należy dodawać dwóch pojazdów w to samo miejsce.

## Zachowanie w grze

- Wyświetlanie pojazdu działa w misji eskorty na mapie 2. Pozostawiono istniejącą trasę, pięć etapów, prędkość, warunek naprawy, zasadzkę, zatrzymywanie przed pilotem i zapis postępów.
- Model ma kabinę, wycieraczki, moduł ładunkowy z oznaczeniem 07, kratki, osłony, oświetlenie, sześć kół z bieżnikiem oraz sześć ruchomych półosi. Na kompletny pojazd przypada 66 836 trójkątów. Współdzielone siatki kół i półosi są budowane jednokrotnie przy tworzeniu widoku.
- Każde koło ma własny kąt skrętu, wysokość i przebieg po łuku. Nadwozie dopasowuje pochylenie do sześciu punktów podparcia. Obroty nie narastają przy postoju. Przywrócenie zapisanej pozycji wyznacza tę samą fazę obrotu koła.
- Sygnał na dachu zmienia kolor w trakcie naprawy oraz zasadzki. Położenie skrzynki naprawczej dopasowano do pokrywy. Przy braku materiału, błędzie budowy lub utracie elementu widok wraca do uproszczonego pojazdu.
- Oznaczenia na zjeździe i pasy wjazdowe leżą bliżej nawierzchni. Korekta dotyczy wierzchołków podczas wczytywania widocznej geometrii Khepri. Pozostawiono oryginalne pliki danych i bryły kolizji.

## Budowa i zakres

`FrontierFreighterDrive.h` wyznacza pozę z parametru `Depth`. Używa osi drogi z `FrontierArena::Road` i profilu fizycznego z `Colony02.bin`. Zestawienie pięciu odcinków drogi zachowuje zakładki płyt. Tablica przebiegu jest liczona co 5 cm w osi X. Pozycja pionowa kół jest wyliczana także pomiędzy próbkami. Po zmianie geometrii mapy lub wymiarów opon trzeba ponownie sprawdzić profil.

`FrontierFreighterView.h` instaluje ruchome elementy, korzystając z istniejących materiałów gry. Geometrię tworzą nagłówki `Body`, `Wheel`, `Axle` i `Mesh` z przedrostkiem `FrontierFreighter`. Zmiany w `FrontierField` i `FrontierColony` dotyczą prezentacji. To kinematyka do animacji. Nie dodano fizyki zderzeń transportowca ani zmian sieciowych.

## Testy przenośne

Z katalogu FrontierUE w systemie Windows w konsoli programisty Visual Studio z Pythonem 3.9 lub nowszym można wykonać poniższe polecenie.

```powershell
python Tools/CheckKhepriEscort.py --ground --cxx cl
```

W systemie Linux z GCC i Pythonem 3.9 lub nowszym wystarczy uruchomić poniższy test.

```sh
python3 Tools/CheckKhepriEscort.py --ground
```

Skrypt kompiluje funkcje eskorty oraz generatory modelu, sprawdza etapy i mierzy środkowy obwód kół względem kolizji w 60 001 pozycjach. Pliki pośrednie powstają w katalogu tymczasowym.

| Próba | Wynik dla bazy 1a13d98 z poprawkami |
| --- | --- |
| Logika eskorty przy zmiennym tempie aktualizacji i postojach | 22 z 22 przejazdów, po 5 etapów |
| Styk idealnego okręgu z bryłami gruntu w FCO5 | 360 006 z 360 006 w granicach ±0,001 cm |
| Skok półosi względem nadwozia | od −5,74 do +5,60 cm |
| Zewnętrzne wierzchołki bieżnika względem profilu gruntu | od −4,95 do +1,09 mm dla 7068 ustawień opon |
| Odstęp między sąsiednimi tylnymi oponami | minimum 3,65 cm w próbie przejazdu |
| Przecięcie środkowego okręgu z oznaczeniami drogi | maksymalnie 0,81 cm po korekcie i 10,13 cm przed nią w 36 006 próbach |

Dodatkowe pomiary siatek i warstw dekoracyjnych są wynikami analizy konkretnego przejazdu. Nie wykonuje ich podstawowy skrypt. Ujemna odległość oznacza wniknięcie w powierzchnię, dodatnia oznacza prześwit. Wizualne nakładki i bieżnik mierzone są osobno.

## Weryfikacja pozostająca w Unreal Engine

Wykonać kompilację na Windows. Po uzyskaniu zgody na uruchomienie silnika sprawdzić widok rzeczywistych materiałów, światła i cienie, znaczniki podczas naprawy, przejście od postoju do ruchu i powrót z punktu kontrolnego. Oddzielnie ocenić widok współgracza, działanie fizyki oraz wydajność i zużycie pamięci na Androidzie. Przenośne testy nie rozstrzygają tych kwestii.
