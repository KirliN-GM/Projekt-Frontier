# B8 • Wydajność scen walki i lądowania

Porównano 6 par przebiegów. Dla 8 z 10 kombinacji mapy, sceny i częstotliwości czas klatki P95 spadł, dla 2 wzrósł. W pozostałych pomiarach pozostał bez zmian.

- **30 Hz** — powyżej progu 33,33 ms dla P95 było 0 → 0 z 5 wyników. Najwyższe P95 po zmianie wyniosło 14,13 ms na mapie 15 w scenie Boss.
- **60 Hz** — powyżej progu 16,67 ms dla P95 było 1 → 0 z 5 wyników. Najwyższe P95 po zmianie wyniosło 9,08 ms na mapie 15 w scenie Boss.

Test renderował obraz poza ekranem na Windows, w DX11 z mobilną ścieżką gry, w rozdzielczości 1280 × 720, bez dźwięku. Symulacja działała ze stałym krokiem w trybie benchmark. Progi 33,33 i 16,67 ms odpowiadają 30 i 60 klatkom na sekundę. Wyniki nie potwierdzają płynności, temperatury ani zużycia energii na Androidzie.

## Co wymaga uwagi

- 30 / 15 / Lądowanie — P95 wzrósł z 3,136 do 3,226 ms (+2,9%). Wzrost w 3 z 3 par.
- 60 / 15 / Lądowanie — P95 wzrósł z 2,895 do 3,009 ms (+4,0%). Wzrost w 3 z 3 par.
- Dłuższy czas klatki P99 odnotowano dla 1 z 10 wyników. Największy wzrost wystąpił w 30 / 15 / Lądowanie (5,050 → 5,650 ms).
- Liczba klatek, trafień, użyć apteczki lub klatek upadku różniła się przynajmniej w jednej parze dla 3 wyników. Oznaczono je gwiazdką. Porównanie może obejmować różne obciążenie.
- Małe różnice mogą wynikać z bieżącego obciążenia komputera. Liczba par ze wzrostem P95 pokazuje kierunek zmian w poszczególnych powtórzeniach.

## Czasy klatek

Strzałka oznacza wariant bazowy → B8. Każda liczba jest medianą wyników z powtórzeń dla danej mapy, częstotliwości i sceny. P95 i P99 opisują czasy, których nie przekroczyło odpowiednio 95% i 99% klatek pojedynczego przebiegu. Zmiana procentowa dotyczy median P95. Dodatnia oznacza dłuższą klatkę.

| Hz / mapa / scena | Pary | Mediana ms | P95 ms | Zmiana P95 | P99 ms | Maks. ms |
|---|---:|---:|---:|---:|---:|---:|
| 30 / 15 / Lądowanie | 3 | 2,47 → 2,28 | 3,14 → 3,23 | +2,9% | 5,05 → 5,65 | 5,75 → 6,51 |
| 30 / 15 / Tłum | 3 | 10,24 → 7,63 | 11,84 → 9,20 | −22,3% | 13,33 → 10,04 | 49,87 → 50,75 |
| 30 / 15 / Trafienia | 3 | 10,23 → 8,32 | 12,00 → 10,20 | −15,0% | 17,75 → 17,27 | 19,95 → 34,70 |
| 30 / 15 / Upadki | 3 | 7,16 → 5,77 | 11,14 → 9,34 | −16,2% | 12,44 → 10,19 | 12,44 → 10,19 |
| 30 / 15 / Boss ∗ | 3 | 13,35 → 9,28 | 17,82 → 14,13 | −20,7% | 19,62 → 16,09 | 20,28 → 16,57 |
| 60 / 15 / Lądowanie | 3 | 2,26 → 2,27 | 2,89 → 3,01 | +4,0% | 5,64 → 5,48 | 6,44 → 6,92 |
| 60 / 15 / Tłum | 3 | 9,86 → 5,07 | 11,24 → 6,50 | −42,2% | 12,21 → 7,72 | 49,86 → 49,67 |
| 60 / 15 / Trafienia | 3 | 10,03 → 5,61 | 11,74 → 8,59 | −26,8% | 17,40 → 16,32 | 28,06 → 17,77 |
| 60 / 15 / Upadki ∗ | 3 | 6,55 → 4,31 | 10,32 → 6,31 | −38,9% | 11,29 → 8,29 | 11,62 → 9,28 |
| 60 / 15 / Boss ∗ | 3 | 9,43 → 4,71 | 16,91 → 9,08 | −46,3% | 17,92 → 10,32 | 18,15 → 13,04 |

## Wątki, grafika i pamięć

Czasy wątków i GPU mogą się nakładać. Kreska oznacza brak pełnej serii danych. Szczyt RAM dotyczy całego procesu Windows, więc ta sama wartość pojawia się przy każdej scenie z danego przebiegu.

| Hz / mapa / scena | Gra P95 ms | Render P95 ms | GPU P95 ms | RAM maks. MiB | VRAM P95 MiB | Wywołania rysowania P95 |
|---|---:|---:|---:|---:|---:|---:|
| 30 / 15 / Lądowanie | 1,54 → 1,52 | 3,02 → 2,74 | 3,32 → 3,04 | 797,7 → 771,5 | 278,0 → 278,0 | 105,0 → 105,0 |
| 30 / 15 / Tłum | 6,16 → 5,16 | 11,59 → 9,23 | 12,11 → 9,47 | 797,7 → 771,5 | 280,6 → 280,6 | 221,0 → 221,0 |
| 30 / 15 / Trafienia | 6,43 → 5,46 | 11,55 → 10,02 | 12,03 → 11,82 | 797,7 → 771,5 | 280,6 → 280,6 | 222,0 → 222,0 |
| 30 / 15 / Upadki | 5,94 → 4,71 | 11,23 → 9,10 | 11,21 → 9,30 | 797,7 → 771,5 | 280,6 → 280,6 | 226,0 → 226,0 |
| 30 / 15 / Boss | 9,78 → 7,40 | 17,79 → 14,09 | 17,87 → 14,01 | 797,7 → 771,5 | 290,4 → 288,2 | 186,0 → 186,0 |
| 60 / 15 / Lądowanie | 1,48 → 1,53 | 2,69 → 2,77 | 2,81 → 3,00 | 790,8 → 746,8 | 277,9 → 277,9 | 105,0 → 105,0 |
| 60 / 15 / Tłum | 5,86 → 4,04 | 11,10 → 6,38 | 11,70 → 6,71 | 790,8 → 746,8 | 280,5 → 280,5 | 222,0 → 222,0 |
| 60 / 15 / Trafienia | 6,11 → 4,75 | 11,72 → 8,57 | 12,18 → 8,84 | 790,8 → 746,8 | 280,5 → 280,5 | 222,0 → 222,0 |
| 60 / 15 / Upadki | 4,92 → 3,69 | 10,25 → 6,32 | 10,08 → 6,52 | 790,8 → 746,8 | 280,6 → 280,6 | 224,0 → 224,0 |
| 60 / 15 / Boss | 7,95 → 4,99 | 16,99 → 9,59 | 17,30 → 8,85 | 790,8 → 746,8 | 290,4 → 286,0 | 186,0 → 186,0 |

## Animacja przeciwników

Gra rysuje 24 dodatkowe modele przeciwników, efekty trafień i odrzutu, 12 animacji upadku oraz bossa z bliska w LOD0. Modele testowe pozostają poza logiką walki. Pomiary deformacji siatek rozpoczynają się po lądowaniu.

| Hz / mapa / scena | Śr. ms | P95 ms | P99 ms | Śr. transfer KiB | Śr. aktualizacje | Maks. LOD0 | Szczyt danych siatek MiB | Maks. trójkąty aktualizacji |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 30 / 15 / Tłum | 3,743 → 2,559 | 4,133 → 3,116 | 4,399 → 3,371 | 10573,2 → 6933,8 | 26,8 → 17,5 | 0,0 → 0,0 | 0,0 → 0,0 | 132028,0 → 132028,0 |
| 30 / 15 / Trafienia | 3,704 → 2,828 | 4,285 → 3,356 | 4,517 → 3,626 | 10436,0 → 8087,7 | 26,5 → 20,6 | 0,0 → 0,0 | 0,0 → 0,0 | 132028,0 → 114932,0 |
| 30 / 15 / Upadki | 2,374 → 1,640 | 3,977 → 2,958 | 4,191 → 3,358 | 7069,3 → 4778,3 | 18,4 → 12,4 | 0,0 → 0,0 | 0,0 → 0,0 | 127876,0 → 116420,0 |
| 30 / 15 / Boss | 4,223 → 2,932 | 6,903 → 5,072 | 8,227 → 5,927 | 15449,6 → 11200,1 | 3,0 → 2,6 | 3,0 → 2,0 | 10,1 → 7,1 | 303164,0 → 218664,0 |
| 60 / 15 / Tłum | 3,542 → 1,361 | 3,886 → 2,059 | 4,426 → 2,479 | 10065,1 → 3479,6 | 25,4 → 8,8 | 0,0 → 0,0 | 0,0 → 0,0 | 132028,0 → 132028,0 |
| 60 / 15 / Trafienia | 3,519 → 1,635 | 3,916 → 2,723 | 4,430 → 3,296 | 9999,1 → 4338,9 | 25,2 → 11,1 | 0,0 → 0,0 | 0,0 → 0,0 | 132028,0 → 107228,0 |
| 60 / 15 / Upadki | 1,905 → 0,913 | 3,000 → 1,856 | 3,294 → 2,343 | 5782,5 → 2391,9 | 15,1 → 6,2 | 0,0 → 0,0 | 0,0 → 0,0 | 115068,0 → 107600,0 |
| 60 / 15 / Boss | 3,053 → 1,140 | 5,955 → 3,068 | 7,060 → 3,752 | 12506,8 → 4213,6 | 2,0 → 1,3 | 3,0 → 1,0 | 10,1 → 4,2 | 299012,0 → 142202,0 |

## Kontrola obciążenia i zapisów

Użycie apteczki wywołuje zapis gry w odizolowanym profilu. Wartości maksymalne w tabelach są medianami maksimów z przebiegów. Podczas lądowania pominięto pierwszą sekundę oraz liczniki walki.

| Hz / mapa / scena | Klatki | Klatki upadku | Trafienia | Apteczki | Zapis maks. ms | Dekodowanie maks. ms |
|---|---:|---:|---:|---:|---:|---:|
| 30 / 15 / Lądowanie | 157,0 → 157,0 | — | — | — | — | — |
| 30 / 15 / Tłum | 121,0 → 121,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,000 → 0,000 | 0,000 → 0,000 |
| 30 / 15 / Trafienia | 120,0 → 120,0 | 0,0 → 0,0 | 256,0 → 256,0 | 4,0 → 4,0 | 13,239 → 29,291 | 0,000 → 0,000 |
| 30 / 15 / Upadki | 89,0 → 89,0 | 37,0 → 37,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,000 → 0,000 | 0,000 → 0,000 |
| 30 / 15 / Boss | 120,0 → 120,0 | 24,0 → 15,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,000 → 0,000 | 9,469 → 9,068 |
| 60 / 15 / Lądowanie | 314,0 → 314,0 | — | — | — | — | — |
| 60 / 15 / Tłum | 241,0 → 241,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,000 → 0,000 | 0,000 → 0,000 |
| 60 / 15 / Trafienia | 239,0 → 239,0 | 0,0 → 0,0 | 256,0 → 256,0 | 4,0 → 4,0 | 22,733 → 13,206 | 0,000 → 0,000 |
| 60 / 15 / Upadki | 180,0 → 180,0 | 36,0 → 62,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,000 → 0,000 | 0,000 → 0,000 |
| 60 / 15 / Boss | 241,0 → 241,0 | 24,0 → 15,0 | 0,0 → 0,0 | 0,0 → 0,0 | 0,000 → 0,000 | 8,878 → 8,409 |
