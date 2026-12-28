# B7 · Powtarzalność pod presją

W każdej komórce pierwsza wartość dotyczy ziarna 20261228, druga 28122026. Przy każdym ziarnie 15 000 prób z apteczkami na klasę oraz tyle samo sparowanych kontroli bez leczenia z przedmiotów. Mierzymy wynik modelu spotkań. Nie badamy wydajności urządzenia ani zręczności człowieka.

| Klasa | DPS | Zgony na mapę | Mediana walki z bossem [s] | Zgony na mapie 15 |
|---|---:|---:|---:|---:|
| Zwiadowca | 133,4 / 133,1 | 1,737 / 1,746 | 101,6 / 102,0 | 4,150 / 4,224 |
| Szturmowiec | 121,6 / 121,3 | 1,294 / 1,308 | 112,7 / 112,8 | 3,092 / 3,173 |
| Medyk | 99,4 / 99,2 | 0,136 / 0,134 | 145,3 / 145,9 | 0,432 / 0,453 |
| Technik | 99,9 / 99,7 | 1,116 / 1,130 | 146,5 / 147,4 | 2,801 / 2,876 |
| Tytan | 121,6 / 121,3 | 0,815 / 0,815 | 118,5 / 118,7 | 2,108 / 2,155 |
| Taran | 151,8 / 151,8 | 0,447 / 0,448 | 117,7 / 117,7 | 1,192 / 1,201 |

W obu próbach Medyk i Technik ustępują obrażeniami Tytanowi i Szturmowcowi, a Medyk ginie rzadziej niż Tytan. Taran wymaga podejścia w zasięg strzelby. [Osobna próba zasięgu](B7-Zasieg.md) pokazuje koszt tej przewagi w zwarciu.

Ukończenia solo przy najwyżej dwóch zgonach z apteczkami wyniosły 86,95 / 86,84%, bez apteczek 63,61 / 63,31%. To próg analityczny. Solo pozwala na kolejne podejścia.

W 6000 trójkach na serię zarejestrowano 10 / 24 zgonów przy aktywnym wsparciu i 597 / 708 po wyłączeniu pomocy innym. Zużycie apteczek wyniosło odpowiednio 3058 / 3305 i 20788 / 20877. Porównanie dotyczy tych samych składów, nie drużyn bez Medyka i Technika.

Do odtworzenia uruchom dla obu ziaren `node Tools/B7.cjs ZIARNO 1000 100 --exposed`, następnie `node Tools/B7Compare.cjs A/metrics.json B/metrics.json wynik.md`. A i B to katalogi wyników pod Saved/B7.
