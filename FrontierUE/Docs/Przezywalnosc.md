# Frontier UE • Przeżywalność i łupy

Porównanie offline dwóch wariantów walki dla 1 000 kampanii każdy. Każda klasa ma 200 profili. Seed 20261223. Model wykorzystuje dane projektu i wybrane reguły C++ gry. Nie mierzy skuteczności graczy w uruchomionym Unreal Engine.

## Wynik

| Wariant | Kampanie ukończone | Rozpoczęte mapy | Ewakuacje | Zgony | Zgony na rozpoczętą mapę | Zgony na arenie | Mediana zwycięskiej areny |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Przed | 24 | 14 446 | 13 470 | 23 651 | 1,64 | 19 810 | 504,9 s |
| Po | 1000 | 16 000 | 16 000 | 6 579 | 0,41 | 3 464 | 157,1 s |

W nowym wariancie bez śmierci zakończyło się 11 125 z 16 000 rozpoczętych map (69,53%). Całą kampanię bez zgonu ukończyło 77 profili. Licznik zwycięstw obejmuje ponowienia. Limit modelu to 12 śmierci na jednym bossie. Po osiągnięciu limitu próba kończy się bez nagrody, a kolejne mapy pozostają nieodwiedzone. Gra nie ma takiego limitu.

Przed korektą do Komendanta dotarło 788 profili. Rekonstrukcja poprzedniego wariantu zeruje obrażenia po śmierci na arenach 2–16. Po zmianie boss zachowuje uszkodzenia przy ponowieniu tej samej misji. Różnica w ukończeniach silnie zależy od tego założenia, liczby ponowień i ruchu na ostatniej arenie. Mediany obejmują całą walkę do zwycięstwa, także wcześniejsze próby na danej mapie, bez czasu dojścia i ładowania. Przerwane walki nie wchodzą do median.

## Klasy i długość walk

| Klasa | DPS przed → po¹ | Ukończone przed → po | Zgony po | Na arenie po | Zgony na kampanię po | Bez śmierci na mapie po | Mediana walki po | Dopasowane przedmioty po |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Zwiadowca | 55,2 → 171,2 | 0 → 200 | 1218 | 529 | 6,09 | 70,0% | 145,9 s | 34,8% |
| Szturmowiec | 170,0 → 170,0 | 0 → 200 | 1450 | 784 | 7,25 | 67,5% | 153,8 s | 40,3% |
| Medyk | 178,5 → 162,5 | 24 → 200 | 1055 | 569 | 5,28 | 77,1% | 177,7 s | 38,6% |
| Technik | 163,7 → 174,3 | 0 → 200 | 1474 | 806 | 7,37 | 65,7% | 153,4 s | 33,4% |
| Tytan | 109,4 → 166,3 | 0 → 200 | 1382 | 776 | 6,91 | 67,5% | 157,7 s | 39,4% |

### Kalibracja przeżywalności

Medyk odzyskuje 3% maksymalnych HP na sekundę, kiedy pozostaje w polu leczenia. W ciągu podstawowych ośmiu sekund może odzyskać 24% HP. Technik otrzymuje 125 HP na starcie i zachowuje 20% pancerza. Względem pierwszego wariantu z wyrównanym DPS rozrzut średniej liczby zgonów wyraźnie zmalał. Poniższe porównanie izoluje te dwie korekty przy tych samych broniach, przeciwnikach i zasadach ponawiania walki.

| Leczenie na sekundę | HP Technika | Medyk, zgony na kampanię | Technik, zgony na kampanię |
| --- | --- | --- | --- |
| 6% | 110 | 1,670 | 9,145 |
| 4% | 120 | 3,695 | 7,870 |
| 3,5% | 122 | 4,430 | 7,670 |
| **3%** | **125** | **5,275** | **7,370** |
| 2,5% | 128 | 6,345 | 7,115 |

Próby kalibracyjne obejmowały po 200 kampanii każdej z dwóch klas, seed 20261223. W dodatkowej próbie z seedem 228919 wybrany wariant dał odpowiednio 5,125 i 7,320 zgonu na kampanię. Medyk zachowuje najlepszą średnią przeżywalność oraz istotną przewagę w liczbie kampanii bez zgonów. Jego wynik jest szczególnie wrażliwy na czas przebywania w polu leczenia.

¹ Teoretyczny DPS ciągły na pierwszej mapie, bez mocy. Czas cyklu to przeładowanie plus liczba odstępów między strzałami w magazynku podzielona przez szybkostrzelność. Profil porównuje dostępne bronie. Tytan może już na starcie używać Atlasa z tej samej zbrojowni. Własny Cyclone daje po korekcie 161,1 DPS. Zwiadowca zachowuje krótki, silny ostrzał i długą przerwę. Medyk ma przewagę w przeżywalności dzięki leczeniu. Technik wymaga najwięcej uwagi podczas prób z graczami.

Krzywa wytrzymałości przeciwnika na arenie ogranicza sumę HP i pancerza od 12 700 na pierwszej mapie do 35 800 na ostatniej. Proporcje pozostają takie jak w Unity, z zaokrągleniem do punktu. Komendant korzysta z siły ataków z karty i wzrostu o 4% na każdą kolejną fazę. W poprzednim wariancie dodatkowy mnożnik wynosił 1,825.

| Grupa modelu | Kampanie | Zgony na kampanię | Mapy bez zgonu | Celność łączna |
| --- | --- | --- | --- | --- |
| Początkujący | 335 | 14,33 | 35,54% | 63,11% |
| Średniozaawansowani | 335 | 4,25 | 78,73% | 70,63% |
| Zaawansowani | 330 | 1,07 | 94,70% | 78,13% |

## Mapy po zmianach

| Mapa | Zgony | Na arenie | Bez śmierci | Mediana areny | Skrzynie | Zbroja | Broń | Moduły | Epickie | Legendarne |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1. Frontier | 19 | 18 | 98,1% | 94,5 s | 791 | 395 | 297 | 0 | 0 | 0 |
| 2. Khepri | 131 | 77 | 87,4% | 102,5 s | 779 | 415 | 322 | 121 | 0 | 0 |
| 3. Nereida | 188 | 128 | 81,5% | 112,3 s | 812 | 424 | 348 | 115 | 0 | 0 |
| 4. Stratos | 65 | 59 | 93,6% | 120,6 s | 797 | 412 | 313 | 112 | 0 | 0 |
| 5. Eden-0 | 67 | 59 | 93,3% | 129,3 s | 793 | 384 | 334 | 108 | 0 | 0 |
| 6. Borealis | 186 | 151 | 81,9% | 137,3 s | 817 | 431 | 359 | 109 | 0 | 0 |
| 7. Vulcan | 244 | 125 | 76,1% | 146,2 s | 831 | 415 | 360 | 124 | 0 | 0 |
| 8. Helix | 300 | 170 | 72,0% | 155,7 s | 799 | 429 | 347 | 104 | 0 | 0 |
| 9. Lumen | 401 | 141 | 63,8% | 162,7 s | 821 | 428 | 375 | 113 | 0 | 0 |
| 10. Nexus | 457 | 197 | 61,6% | 171,3 s | 795 | 420 | 337 | 108 | 109 | 0 |
| 11. Rdzawy Azyl | 495 | 145 | 59,2% | 177,8 s | 818 | 423 | 348 | 114 | 85 | 0 |
| 12. Bastion Helios | 444 | 171 | 63,1% | 186,3 s | 821 | 431 | 368 | 113 | 75 | 0 |
| 13. Odlewnia Ferrum | 547 | 189 | 56,8% | 194,3 s | 798 | 429 | 335 | 113 | 111 | 36 |
| 14. Nocny Pasaż | 554 | 174 | 57,0% | 203,0 s | 824 | 417 | 352 | 107 | 75 | 32 |
| 15. Stacja Polarna | 529 | 166 | 59,0% | 210,1 s | 823 | 443 | 356 | 118 | 96 | 48 |
| 16. Czerwony Arsenał | 1952 | 1494 | 8,1% | 229,1 s | 804 | 431 | 332 | 106 | 94 | 39 |

Na ostatniej arenie wykorzystano osobny silnik pojedynku i ruch po okręgu. Na pozostałych mapach pozycjonowanie i uniki przed ostrzeżeniami są przybliżone. Skok liczby zgonów przy Komendancie należy sprawdzić w grze, zanim ponownie zmniejszy się jego siłę.

## Nagrody po ewakuacji

Po zmianach wypadło 12 923 skrzyń na 16 000 ewakuacji (80,77%, reguła 80%). Przed korektą było ich 10 855 na 13 470 ewakuacji (80,59%). Porównywanie samych sum byłoby mylące, bo różni się liczba ukończonych map.

Sprzęt pojawił się po 9 773 ewakuacjach (61,08%). W 3 150 skrzyniach (24,38%) były nagrody bez wyposażenia. Skrzynia może zawierać do trzech przedmiotów. Średnio na ewakuację przypada 0,87 sztuki. Z klasą odbierającą łup zgodnych było 5 182 sztuk (37,29%). To zgodność typu i wagi, bez wymogu wolnego miejsca w magazynie.

| Rzadkość | Zbroja | Broń | Moduły | Razem | Udział w sprzęcie |
| --- | --- | --- | --- | --- | --- |
| Zwykła | 680 | 547 | 177 | 1404 | 10,10% |
| Niepospolita | 4751 | 3891 | 1189 | 9831 | 70,75% |
| Rzadka | 920 | 726 | 214 | 1860 | 13,39% |
| Epicka | 307 | 253 | 85 | 645 | 4,64% |
| Legendarna | 69 | 66 | 20 | 155 | 1,12% |
| Mityczna | 0 | 0 | 0 | 0 | 0,00% |
| Razem | 6727 | 5483 | 1685 | 13895 | 100,00% |

Wspólna rzadkość jest losowana raz na skrzynię. Sprzęt mityczny wymaga mapy 18 i poziomu 35, więc na mapach 1–16 liczba takich dropów musi wynosić zero. Moduły są dostępne od drugiej mapy. Materiały z bossów, przeciwników i fragmentów wyszczególniono w pliku Przezywalnosc.csv. Wyniki nie obejmują premii z sekretów.

## Założenia i odtwarzanie

- Skrypt odczytuje Campaign.json i ColonyRoutes.bin. Rozmieszczenie grup, dobór gatunków, ataki, fazy, część reguł talentów, magazyn, rzadkość i dopasowanie pochodzą ze wspólnych nagłówków C++. Pola i warunki losowań sprzętu odtwarzają logikę nagród UE.
- Dla każdej klasy stosujemy tę samą serię poziomów umiejętności od 0,12 do 0,94. Prawdopodobieństwo trafienia wynosi od około 52% do 74% dla patroli i od 71% do 93% dla bossa. Uwzględniamy zmianę celu, pauzy w ostrzale, przeładowanie, odnowienie uników i aktywację mocy. Ruch medyka ogranicza czas w polu leczenia. Model pomija dodatkowy kontakt szarży Tytana.
- Krok symulacji wynosi 50 ms. Na mapach 1–15 używamy rozkładów błędów zależnych od szybkości gracza, czasu ostrzeżenia i typu ataku. Grupy 1–3 przeciwników są zwalczane kolejno bez automatycznego leczenia między walkami. Na mapie 16 kod komendanta przelicza rzeczywiste pociski, pola trafień i fazy. Każdy profil ma tendencję do ruchu wokół środka areny i okresowo zatrzymuje się, by ponownie wycelować.
- Gracz eliminuje wszystkie patrole, zbiera XP i rozwija talenty do dwóch rang na każdy talent. Kupuje pierwszy magazyn po zebraniu zasobów, wybiera broń o najwyższym ciągłym DPS oraz zgodne pancerze i moduły. Zadania poboczne wykonuje z prawdopodobieństwem zależnym od profilu. Brak badawczych wzmocnień, kupowanych przedmiotów, zmian broni w trakcie misji i premii pogodowych. Zakładamy pomyślne wykonanie celów i ewakuację po zwycięstwie. Nie modelujemy nawigacji, przeszkód, opóźnień urządzenia ani decyzji o wyjściu z gry.
- Odrębne strumienie walki i łupów oraz uporządkowanie pokonanych przeciwników według gatunku gwarantują identyczny wynik losowania nagrody przy porównaniu tej samej ukończonej misji danego profilu. Po zmianie dłuższa kampania daje więcej szans na wyposażenie.
- Zestawienie ośmiu wariantów leczenia, HP i pancerza obu klas generuje polecenie `node Tools/Survival.cjs 20261223 200 --calibrate`. Wyniki trafiają do Saved/Survival/sensitivity-20261223.csv. Zmiana pierwszej liczby pozwala sprawdzić inny seed.
- Uruchom z katalogu projektu polecenie `node Tools/Survival.cjs 20261223 200`. Wymagane są Node.js i kompilator C++17. Plik Saved/Survival/campaign.csv zawiera każdy przebieg mapy. Kampanie.csv podsumowuje pary profili, a Przezywalnosc.csv zawiera rozkład na mapy i klasy dla obu wersji. Przełącznik `--report` odświeża dokumentację dla głównego zestawu prób.
