# Nagrody po misji · 0.1.8

## Co zmienia się dla gracza

Po każdej udanej ewakuacji gracz otrzymuje własną skrzynię. Na wszystkich piętnastu aktywnych mapach PvE, od pierwszej misji i pierwszego poziomu postaci, może wylosować każdą z sześciu rzadkości. Moduły także mogą wypaść od początku. Wymogi klasy i poziomu przy **zakładaniu** sprzętu pozostają w mocy. Przedmiot wymagający wyższego poziomu można zachować na później.

Szansa na daną rzadkość nadal zależy od sumy zagrożenia pokonanych przeciwników. Zachowano oryginalne wagi i przyrosty z „FrontierLoadoutRules.h”. Usunięcie progów zmienia rzeczywisty rozkład na mapach, gdzie wcześniej najwyższe stopnie były niedostępne. Poniższe wartości odpowiadają zagrożeniu 8, czyli samemu bossowi. Pełne przejście z patrolami daje inne wartości.

| Stopień | Rzadkość | Wyników na 10 000 | Szansa | Dodatkowe bonusy broni i pancerzy | Poziom do założenia |
|---|---|---:|---:|---:|---:|
| I | Zwykła | 1 900 | 19,00% | 0 | 1 |
| II | Niepospolita | 5 252 | 52,52% | 0 | 1 |
| III | Rzadka | 1 700 | 17,00% | 1 | 7 |
| IV | Epicka | 780 | 7,80% | 2 | 15 |
| V | Legendarna | 302 | 3,02% | 3 | 25 |
| VI | Mityczna | 66 | 0,66% | 4 | 35 |

Czwarty bonus przypisano stopniowi VI. W opisie zadania dwukrotnie podano IV. Rzadkość skrzyni jest wspólna dla jej przedmiotów. Osobne losowania pancerza, broni i modułu pozwalają na 0–3 sztuki. Skrzynia bez sprzętu nadal ma pozostałe nagrody. Nie zmieniono szans na apteczki, wymiany fragmentów ani liczby losowań w kooperacji. PvP zachowuje sześć własnych wariantów ze sprzętem II stopnia.

## Wartość przedmiotu

Każda kolejna mapa dodaje 2% wartości bazowej względem pierwszej. Mnożnik to 1 + 0,02 × (numer mapy − 1). Mapa 3 daje 1,04, mapa 10 daje 1,18, a mapa 15 daje 1,28. Ta sama broń epicka, w tej samej konfiguracji i z identycznymi bonusami, z mapy 10 zadaje o **13,46% więcej obrażeń na trafienie** od sztuki z mapy 3. Dwa różne zestawy bonusów mogą zmienić wynik porównania DPS.

- Broń skaluje siłę trafienia. Szybkostrzelność nie jest drugi raz mnożona przez poziom mapy.
- Pancerz skaluje wkład danego elementu w redukcję obrażeń. Przykładowe +18% dotyczy wkładu jednej sztuki, więc 2,5 p.p. rośnie do 2,95 p.p.
- Moduł skaluje siłę swojego efektu. Pojemność magazynka zaokrąglana jest w górę do pełnego naboju, więc na sąsiednich mapach może być taka sama.
- Warsztat przy łączeniu zachowuje bonusy i źródło wybranego przedmiotu. Automatyczny wybór duplikatu pomija sztuki pochodzące z wyższej mapy. Gracz nadal może zabezpieczyć wybrany przedmiot jako ulubiony.

## 22 efekty

Każda rodzina efektów może pojawić się na danym przedmiocie tylko raz. Przykładowo bonus zasięgu będzie podany w metrach albo w procentach. Wartości procentowe dla tego samego parametru sumują się. Następnie dodawane są wartości stałe. Spadek otrzymywanych obrażeń działa na obrażenia pozostałe po uwzględnieniu pancerza i zestawów.

| Przedmiot | Rodzina | Możliwe wartości |
|---|---|---|
| Broń | Obrażenia na trafienie | +3–6% |
| Broń | Szybkostrzelność | +2–5% |
| Broń | Zasięg | +4–8% albo +1–2 m |
| Broń | Magazynek | +5–10% albo +1–2 naboje |
| Broń | Przeładowanie | krótsze o 4–8% albo 50–100 ms |
| Pancerz | Zdrowie | +1–3% albo +2–4 HP |
| Pancerz | Redukcja otrzymywanych obrażeń | 1–2% |
| Pancerz | Prędkość ruchu | +1–2% albo +4–8 cm/s |
| Pancerz | Czas działania umiejętności | +2–4% albo +100–200 ms |
| Pancerz | Czas odnowienia umiejętności | krótszy o 1–3% albo 150–300 ms |
| Pancerz | Szansa na sprzęt | +1–2 p.p. do każdego z trzech losowań |
| Pancerz | Szansa na materiał z przeciwnika | +2–4 p.p., do 100% |
| Pancerz | Szansa na ukierunkowanie losowania na klasę | +2–4 p.p. do bazowych 70% dla broni i pancerza |
| Pancerz | Dodatkowe kredyty ze skrzyni | +2–4% albo +10–25 kredytów |

Zmiana broni modyfikuje tylko parametry strzelania. Stan zdrowia, aktywna umiejętność, szybkość marszu oraz szczęście zależą od noszonego pancerza. Dodatkowe kredyty liczą się od losowej części 100–1000, niezależnie od wynagrodzenia za zadania. Szczęście wpływa na pierwsze losowanie zawartości PvE i nie podnosi rzadkości skrzyni.

## Powtarzanie misji i zapisy

Pierwsza zaksięgowana wypłata ustala skład, mapę i ziarno losowania oddzielnie dla właściciela, mapy i trybu. Osobne wpisy dotyczą gry solo, kooperacji oraz PvP 1v1, 3v3 i 5v5. Powtórzenie tej samej mapy i trybu przyznaje identyczną nagrodę z nowymi numerami egzemplarzy. Wymiana klasy i zakładanie lepszego sprzętu nie zmieniają już ustalonej skrzyni. Wielokrotne zgłoszenie jednego meczu nie daje kolejnej nagrody.

Format kariery v6 zapisuje „SourceMap” i „BonusSeed” w przedmiocie oraz w nagrodzie. Kolejność efektów i zakresy w „FrontierAffixes.h” stanowią część formatu v6. Przyszłe zmiany losowania wymagają zachowania odczytu poprzedniej wersji.

W starszych zapisach odtwarzamy numer mapy dla utrwalonych skrzyń z klucza mapy i trybu. Starszych luźnych egzemplarzy i importów z Unity nie da się wiarygodnie przypisać do mapy. Zachowują bazową moc bez premii mapy i dostają stałe bonusy właściwe dla swojej rzadkości, obliczane z istniejącego numeru seryjnego.

## Weryfikacja 29 grudnia 2026

- UE 5.9, „Frontier.Data.ScaledLoot”, wynik pozytywny. Pokrycie 150 000 pozycji rozkładu oraz 540 zestawień mapy, klasy i rzadkości. Test obejmuje również podgląd, założenie, serializację, ponowienie, migrację z v5 i odrzucenie nieprawidłowego numeru mapy.
- UE 5.9, „Frontier.Data.RecurringRewards”, wynik pozytywny. Sprawdzono 75 pierwszych i 75 ponownych wypłat, powtórzenie potwierdzenia, odczyt po zapisie oraz odrzucenie błędnego przypisania mapy. Cała seria „Frontier.Data” zakończyła się 46 sukcesami. Dziennik w „Saved/WindowsQA/Cargo18/data1/test.log”.
- MSVC, „Tools/Loadout.test.cpp”, wynik pozytywny. 15 mln kombinacji mapy, poziomu i progu rzadkości oraz 120 tys. losowań bonusów. Sprawdzono obecność wszystkich 22 efektów, przedziały, brak powtórzeń rodzin i wpływ na statystyki. „Tools/Forge.test.cpp” obejmuje 2 424 przypadki warsztatu oraz zabezpieczenie lepszego duplikatu. Cztery testy katalogu „Tools/Profile.test.cjs” zakończyły się powodzeniem przy wskazaniu rzeczywistej ścieżki zasobów Unity.
- „Tools/Survival.cpp” pozostaje historycznym porównaniem starszych wersji. Odtwarza dawne progi w obu wariantach. Nie służy do oceny obecnych wypłat.
- Badano ścieżkę kariery i wyposażenia UE. Oddzielny prototyp sieciowy C11 nadal posługuje się bazowymi parametrami klas w symulacji walki. Powyższe wyniki nie obejmują testów na telefonie ani pełnego balansu postaci po zdobyciu maksymalnego wyposażenia.
