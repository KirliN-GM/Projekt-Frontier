# Frontier UE • Przeżywalność, skrzynie i zestawy

Porównanie etapu 7 i etapu 8 w modelu offline. Dla każdej wersji odtworzono 1 000 kampanii, po 200 profili na klasę, z ziarnem 20261223. Każdy profil rozpoczyna na pierwszej mapie i rozwija się aż do ewakuacji lub wyczerpania limitu prób. To prognoza zachowania reguł gry. Rzeczywiste próby w UE i wyniki graczy wymagają odrębnej interpretacji.

## Wynik

| Wariant | Kampanie ukończone | Rozpoczęte mapy | Ewakuacje | Zgony | Zgony na rozpoczętą mapę | Zgony na arenie | Mediana zwycięskiej areny |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Przed | 1000 | 16 000 | 16 000 | 6 579 | 0,41 | 3 464 | 157,1 s |
| Po | 1000 | 16 000 | 16 000 | 3 753 | 0,23 | 1 787 | 119,3 s |

Bez śmierci zakończyło się 12 609 z 16 000 rozpoczętych map (78,81%). Całą kampanię bez zgonu ukończyło 359 profili. Licznik zwycięstw obejmuje ponowienia. Limit modelu wynosi 12 śmierci na jednym bossie. Po osiągnięciu limitu próba kończy się bez nagrody. Gra nie ma takiego limitu.

W obu wersjach boss zachowuje uszkodzenia przy ponowieniu tej samej misji. Mediany obejmują całą walkę do zwycięstwa, także wcześniejsze próby na danej mapie, bez czasu dojścia i ładowania. Przerwane walki nie wchodzą do median.

## Klasy i długość walk

| Klasa | DPS przed → po¹ | Ukończone przed → po | Zgony po | Na arenie po | Zgony na kampanię po | Bez śmierci na mapie po | Mediana walki po | Dopasowane przedmioty po |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Zwiadowca | 171,2 → 171,2 | 200 → 200 | 673 | 266 | 3,37 | 80,7% | 102,5 s | 81,2% |
| Szturmowiec | 170,0 → 170,0 | 200 → 200 | 881 | 429 | 4,41 | 75,4% | 117,0 s | 81,8% |
| Medyk | 162,5 → 162,5 | 200 → 200 | 636 | 273 | 3,18 | 83,4% | 139,8 s | 80,7% |
| Technik | 174,3 → 161,9 | 200 → 200 | 832 | 435 | 4,16 | 76,0% | 129,2 s | 79,9% |
| Tytan | 166,3 → 173,8 | 200 → 200 | 731 | 384 | 3,65 | 78,6% | 116,1 s | 78,9% |

¹ Teoretyczny DPS ciągły na pierwszej mapie bez aktywnej mocy. Cykl obejmuje przeładowanie i odstępy między strzałami w magazynku. Każda klasa korzysta z jednego rodzaju broni. Zwiadowca używa karabinów snajperskich, Szturmowiec karabinów, Medyk pistoletów maszynowych, Technik laserów, a Tytan broni ciężkiej. Technik zaczyna ze Spectrą zamiast Atlasa. Tytan używa na początku własnego Cyclone.

Aktywny kamuflaż zwiększa siłę strzału o 20%, adrenalina o 15%. Tytan z aktywną mocą strzela o 50% szybciej. Profil Medyka odzyskuje 3% maksymalnych HP na sekundę w polu leczenia. Dron Technika pochłania połowę obrażeń właściciela. Wyniki dotyczą gry solo. Mechanika leczenia pilotów z tej samej wyprawy w promieniu 3,5 m oraz ochrony dronem w promieniu 6 m wymaga innych pilotów w tym samym świecie. Symulacja nie dolicza bonusów od sojuszników.

| Grupa modelu | Kampanie | Zgony na kampanię | Mapy bez zgonu | Celność łączna |
| --- | --- | --- | --- | --- |
| Początkujący | 335 | 9,28 | 48,60% | 62,36% |
| Średniozaawansowani | 335 | 1,73 | 89,35% | 69,85% |
| Zaawansowani | 330 | 0,20 | 98,77% | 77,36% |

### Kalibracja przeżywalności

W każdej próbie porównano po 200 kampanii Medyka i Technika. Pierwsza zmienna dotyczy tylko Medyka, druga tylko Technika. Pancerz Technika wynosi 20%. Wybrany wariant pogrubiono.

| Leczenie na sekundę | HP Technika | Medyk, zgony na kampanię | Technik, zgony na kampanię |
| --- | --- | --- | --- |
| 4% | 125 | 1,895 | 5,265 |
| 3,5% | 130 | 2,430 | 4,825 |
| 3% | 135 | 3,180 | 4,465 |
| **3%** | **140** | **3,180** | **4,160** |
| 3% | 145 | 3,180 | 3,900 |
| 2,5% | 150 | 4,035 | 3,640 |
| 2% | 155 | 4,880 | 3,405 |
| 1,5% | 160 | 5,910 | 3,145 |

Kontrola z innym ziarnem 228919 dała odpowiednio 3,095 zgonu Medyka i 4,335 zgonu Technika na kampanię. Medyk jest szczególnie wrażliwy na czas przebywania w strefie leczenia. Przy 3% odzyskuje w niej maksymalnie 24% życia w podstawowych ośmiu sekundach. Technik otrzymuje 140 HP. Takie ustawienie zbliża jego przeżywalność do pozostałych postaci, przy zachowaniu defensywnej roli drona.

## Ostatnie areny

| Mapa | Zgony ogółem przed → po | Zgony na arenie przed → po | Przeżycie bez zgonu przed → po | Mediana walki przed → po |
| --- | --- | --- | --- | --- |
| 13. Odlewnia Ferrum | 547 → 341 | 189 → 100 | 56,8% → 69,6% | 194,3 → 139,3 s |
| 14. Nocny Pasaż | 554 → 341 | 174 → 105 | 57,0% → 69,4% | 203,0 → 143,8 s |
| 15. Stacja Polarna | 529 → 328 | 166 → 92 | 59,0% → 70,1% | 210,1 → 147,9 s |
| 16. Czerwony Arsenał | 1952 → 784 | 1494 → 489 | 8,1% → 39,3% | 229,1 → 160,7 s |

Limit sumy HP i pancerza bossa solo rośnie od 12 700 na pierwszej mapie do 27 700 na ostatniej, o 1000 na kolejny etap. Dotychczas rósł o 1540, do 35 800. Zachowano proporcje pancerza i zdrowia z Unity, z zaokrągleniem do punktu. Na mapach 13–15 czas ostrzeżenia wydłużono o 0,10 s i zmniejszono obrażenia bossów o 5%. Komendant zadaje 60% wcześniejszych obrażeń. Zachował sekwencje ataków, powtórki ostrzału i eskalację w kolejnych fazach.

Ostatnia arena korzysta z osobnego modelu ruchu. Gracz krąży wokół środka placu i czasami zatrzymuje się przed strzałem. Na pozostałych mapach pozycjonowanie i reakcje na ostrzeżenia są przybliżone. Przebieg walki z Komendantem zależy od wybranej trasy, dlatego szczególnie ważna jest niezależna weryfikacja w silniku.

## Wszystkie mapy po zmianach

| Mapa | Zgony | Na arenie | Bez śmierci | Mediana areny | Skrzynie | Zbroja | Broń | Moduły | Epickie | Legendarne |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1. Frontier | 18 | 18 | 98,2% | 93,8 s | 1000 | 494 | 373 | 0 | 0 | 0 |
| 2. Khepri | 116 | 62 | 88,7% | 96,9 s | 1000 | 536 | 399 | 145 | 0 | 0 |
| 3. Nereida | 117 | 72 | 88,4% | 100,5 s | 1000 | 528 | 419 | 141 | 0 | 0 |
| 4. Stratos | 36 | 33 | 96,4% | 103,5 s | 1000 | 512 | 406 | 134 | 0 | 0 |
| 5. Eden-0 | 38 | 33 | 96,2% | 107,7 s | 1000 | 469 | 421 | 144 | 0 | 0 |
| 6. Borealis | 119 | 106 | 88,2% | 112,8 s | 1000 | 534 | 442 | 139 | 0 | 0 |
| 7. Vulcan | 152 | 98 | 85,0% | 116,3 s | 1000 | 510 | 411 | 147 | 0 | 0 |
| 8. Helix | 191 | 130 | 81,0% | 121,1 s | 1000 | 526 | 434 | 137 | 0 | 0 |
| 9. Lumen | 268 | 107 | 73,8% | 123,2 s | 1000 | 512 | 446 | 135 | 0 | 0 |
| 10. Nexus | 280 | 107 | 73,9% | 129,2 s | 1000 | 522 | 423 | 145 | 147 | 0 |
| 11. Rdzawy Azyl | 341 | 122 | 69,1% | 130,6 s | 1000 | 513 | 417 | 135 | 95 | 0 |
| 12. Bastion Helios | 283 | 113 | 73,6% | 134,9 s | 1000 | 527 | 438 | 135 | 103 | 0 |
| 13. Odlewnia Ferrum | 341 | 100 | 69,6% | 139,3 s | 1000 | 527 | 424 | 139 | 143 | 47 |
| 14. Nocny Pasaż | 341 | 105 | 69,4% | 143,8 s | 1000 | 520 | 425 | 134 | 94 | 40 |
| 15. Stacja Polarna | 328 | 92 | 70,1% | 147,9 s | 1000 | 539 | 431 | 139 | 108 | 60 |
| 16. Czerwony Arsenał | 784 | 489 | 39,3% | 160,7 s | 1000 | 533 | 413 | 140 | 120 | 52 |

## Nagrody po ewakuacji

Każde ukończenie gwarantuje skrzynię. Łącznie przyznano 16 000 skrzyń na 16 000 ewakuacji (100,00%). Przed zmianami było ich 12 923 na 16 000 ewakuacji (80,77%).

Sprzęt pojawił się po 12 052 ewakuacjach (75,33%). W 3 948 skrzyniach (24,68%) były nagrody bez wyposażenia. Skrzynia może zawierać do trzech przedmiotów. Średnio na ewakuację przypada 1,07 sztuki.

W 70% losowań wagi pancerza i rodzaju broni pula ogranicza się do wyposażenia zgodnego z klasą. W pozostałych 30% wciąż można trafić pasujący przedmiot. Moduły są wspólne dla wszystkich klas. Dopasowanie wzrosło z 37,29% do 80,51% (13 778 z 17 113). Mierzona jest zgodność typu i wagi bez wymogu wolnego miejsca w magazynie.

| Rzadkość | Zbroja | Broń | Moduły | Razem | Udział w sprzęcie |
| --- | --- | --- | --- | --- | --- |
| Zwykła | 843 | 666 | 240 | 1749 | 10,22% |
| Niepospolita | 5872 | 4778 | 1425 | 12075 | 70,56% |
| Rzadka | 1124 | 882 | 274 | 2280 | 13,32% |
| Epicka | 373 | 315 | 122 | 810 | 4,73% |
| Legendarna | 90 | 81 | 28 | 199 | 1,16% |
| Mityczna | 0 | 0 | 0 | 0 | 0,00% |
| Razem | 8302 | 6722 | 2089 | 17113 | 100,00% |

Wspólna rzadkość jest losowana raz na skrzynię. Sprzęt mityczny wymaga mapy 18 i poziomu 35, więc na mapach 1–16 liczba takich dropów musi wynosić zero. Moduły są dostępne od drugiej mapy. Materiały z bossów, przeciwników i fragmentów wyszczególniono w pliku Przezywalnosc.csv. Wyniki nie obejmują premii z sekretów.

## Premie pancerza

| Części jednej rzadkości | Profile przed | Profile po | Mapy z premią po | Efekt po zmianie |
| --- | --- | --- | --- | --- |
| 2 | 424 | 949 | 9 791 | +5% HP |
| 4 | 15 | 302 | 1 705 | −5% przyjmowanych obrażeń |
| 6 | 0 | 7 | 29 | Klasy ofensywne +12% obrażeń, wsparcie +6% obrażeń i −12% czasu odnowienia |

Liczymy użycie na początku misji. Próg wyższy uwzględnia wszystkie niższe premie. Każdy profil i każdą mapę liczymy raz w danym progu. Strategia wybiera najrzadszą dostępną część dla danego miejsca. To może rozbić komplet. Zestaw składający się z sześciu części nadal pojawia się rzadko w pojedynczym przejściu bez zakupów i powtarzania map.

## Założenia i odtwarzanie

- Skrypt odczytuje Campaign.json i ColonyRoutes.bin. Rozmieszczenie grup, dobór gatunków, ataki, fazy, część reguł talentów, magazyn, rzadkość i dopasowanie pochodzą ze wspólnych nagłówków C++. Losowania sprzętu odtwarzają logikę nagród UE.
- Dla każdej klasy stosujemy tę samą serię poziomów umiejętności od 0,12 do 0,94. Prawdopodobieństwo trafienia wynosi od około 52% do 74% dla patroli i od 71% do 93% dla bossa. Uwzględniamy zmianę celu, pauzy w ostrzale, przeładowanie, odnowienie uników i aktywację mocy. Ruch medyka ogranicza czas w polu leczenia. Model pomija dodatkowy kontakt szarży Tytana.
- Krok symulacji wynosi 50 ms. Na mapach 1–15 używamy rozkładów błędów zależnych od szybkości gracza, czasu ostrzeżenia i typu ataku. Grupy 1–3 przeciwników są zwalczane kolejno bez automatycznego leczenia między walkami. Na mapie 16 kod Komendanta przelicza rzeczywiste pociski, pola trafień i fazy.
- Gracz eliminuje wszystkie patrole, zbiera XP i rozwija talenty do dwóch rang na każdy talent. Kupuje pierwszy magazyn po zebraniu zasobów, wybiera broń o najwyższym ciągłym DPS oraz zgodne pancerze i moduły. Zadania poboczne wykonuje z prawdopodobieństwem zależnym od profilu. Brak badawczych wzmocnień, kupowanych przedmiotów, zmian broni w trakcie misji i premii pogodowych. Zakładamy pomyślne wykonanie celów i ewakuację po zwycięstwie. Nie modelujemy nawigacji, przeszkód, opóźnień urządzenia ani decyzji o wyjściu z gry.
- Odrębne strumienie walki i łupów oraz uporządkowanie pokonanych przeciwników według gatunku pozwalają porównywać te same profile. Dla zgodności z poprzednim wariantem model pomija jeden wynik generatora liczb losowych przy gwarantowanej skrzyni. Sprawdzamy zgodność zdobytych poziomów, liczby zabitych przeciwników i standardowych materiałów. Wspólne skrzynie mają tę samą rzadkość. Zmiana puli celowanego łupu zmienia losowanie wyposażenia.
- Zestawienie ośmiu wariantów leczenia i HP generuje polecenie `node Tools/Survival.cjs 20261223 200 --calibrate`. Wyniki trafiają do Saved/Survival/sensitivity-20261223.csv. Zmiana pierwszej liczby pozwala sprawdzić inne ziarno.
- Uruchom z katalogu projektu polecenie `node Tools/Survival.cjs 20261223 200`. Wymagane są Node.js i kompilator C++17. Plik Saved/Survival/campaign.csv zawiera każdy przebieg mapy. Kampanie.csv podsumowuje pary profili, a Przezywalnosc.csv zawiera rozkład na mapy i klasy dla obu wersji. Przełącznik `--report` odświeża dokumentację dla głównego zestawu prób.
