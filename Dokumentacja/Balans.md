# Balans kampanii Frontier · mapy 1–15

> **Wersja archiwalna.** Ten audyt i jego skrypt dotyczą kodu z rewizji `af5df15`. [Obecny raport](Symulacja.md) zawiera porównanie 1000 kampanii po zmianach z identyczną liczbą prób kontrolnych.

**Największe ryzyko to czas walki z bossem i przewaga Tytana.** Medyk potrzebuje prawie 700 s ciągłego ostrzału, żeby pokonać Strażnika Szronu bronią startową. Tytan potrzebuje 335 s bez użycia mocy. Jednocześnie Tytan wytrzymuje o 44% więcej obrażeń i ma o 11 m większy zasięg. Najpierw warto zmierzyć te różnice w grze, zanim zwiększy się presję ze strony patroli.

## Zakres i odtworzenie

Uruchom `node Dokumentacja/Balans.cjs` z głównego katalogu repozytorium. Skrypt nie wymaga dodatkowych pakietów. Wczytuje scenę hangaru, katalog broni, bazowe obrażenia pocisku i siłę Pęknięcia lodowca. Pozostałe wzory odwzorowuje w JavaScripcie. Przy zmianach w C# trzeba je porównać ponownie. Asercje sprawdzają wybrane wyniki modelu.

Rozpatruję grę solo od nowego zapisu, jedną klasą, z każdym przeciwnikiem pokonanym i dwoma kontraktami na mapę. Przy szacowaniu łupów używam referencyjnej obsady z testów układu. Rozmieszczenie w konkretnej misji może się zmienić. Pomijam dodatkowe skrytki, wydarzenia losowe, zakupy i sprzedaż. Liczby są wynikami obliczeń, pomiar czasu w rozgrywce pozostaje do wykonania.

## Pięć klas

EHP to obrażenia przed redukcją, które wystarczą do wyczerpania pełnego zdrowia. Bez pancerza z ekwipunku i talentów wynoszą `PŻ klasy × 1,02^(poziom − 1) / (1 − redukcja klasy)`. Prędkość zakłada zwykły bieg po płaskiej powierzchni. DPS oznacza obrażenia na sekundę przeciw jednemu celowi.

| Klasa i broń startowa | PŻ | Redukcja | EHP poz. 1 → 40 | m/s | Zasięg w m | Obrażenia trafienia | Strzały/s | DPS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Zwiadowca · Horizon | 90 | 5% | 94,74 → 205,08 | 5,75 | 46 | 42,11 | 5,50 | 231,58 |
| Szturmowiec · Vektor | 120 | 15% | 141,18 → 305,61 | 5,00 | 26 | 25,00 | 8,00 | 200,00 |
| Medyk · Mica | 100 | 10% | 111,11 → 240,53 | 5,25 | 19 | 18,53 | 10,13 | 187,65 |
| Technik · Atlas | 110 | 20% | 137,50 → 297,65 | 4,50 | 30 | 23,27 | 12,25 | 285,00 |
| Tytan · Cyclone | 160 | 0% | 160,00 → 346,36 | 4,25 | 30 | 12,43 | 31,52 | 391,88 |

- **Zwiadowca** kontroluje dystans. Pocisk leci z prędkością 40 m/s, pozostałe pociski balistyczne osiągają 20 m/s. Kamuflaż działa 5 s co 20 s. Sprawdzić, czy na długich prostych strzelcy mogą na niego odpowiedzieć.
- **Szturmowiec** może przełamać ostrzał. Adrenalina przez 6 s co 24 s daje +35% prędkości i mnoży otrzymywane obrażenia przez 0,75. Po jej wygaśnięciu ma niemal tyle samo EHP co Technik i o 30% niższy DPS.
- **Medyk** może odzyskać 6% maksymalnych PŻ na sekundę w promieniu 3,5 m. Pełne 8 s co 26 s daje do 48% PŻ. Ataki obszarowe wymuszają opuszczenie pola. W grze solo najkrótszy zasięg i najniższe obrażenia szczególnie utrudniają walkę z bossem.
- **Technik** ma wysoki stały DPS. Dron przez 10 s co 30 s zmniejsza otrzymywane obrażenia o połowę. W modelu nie przypisuję mu osobnego ostrzału. Największa wada klasy to mała pula dopasowanych broni.
- **Tytan** natychmiast rozstrzyga trafienie wiązki. Nocna zmiana przez 6 s co 18 s potraja tempo, pozwala przebić cele i mnoży otrzymywane obrażenia przez 0,4. Idealna średnia z pełnych cykli wynosi **653,13 DPS**. Walec zadaje 90 obrażeń, osłania podczas szarży i przerywa strzelanie.

Pozostałe cztery klasy mogą co 8 s zadać 60 obrażeń falą i co 18 s do 350 kulą. Nawet przy pełnym trafieniu obu w jeden cel to dodatkowe 26,94 DPS w długim okresie. Trafienia wielu celów wymagają oddzielnego pomiaru.

## Czas walki

Dla broni bez ulepszeń współczynnik tempa `b = clamp(√(tempo katalogowe / 6), 0,55, 1,35)`, a mnożnik mocy `d = clamp(1 + (obrażenia katalogowe × tempo katalogowe − 132) / 760, 0,90, 1,14)`. Trafienie zadaje `25 × d / b`, tempo wynosi `10 × b`. Karabin ma mnożnik tempa 0,8, PM 0,75. Tytan mnoży obrażenia trafienia przez 0,55 i tempo przez 2,5. Magazynek i przeładowanie są przeliczane w profilu broni.

TTK to sekundy od pierwszego trafienia do eliminacji, liczone jako `(ceil((PŻ + pancerz) / trafienie) − 1) / strzały na sekundę`. Zakładam brak przerw i chybień, bez mocy, odsłonięcia celu, talentów, badań i stroju. Pomijam zaokrąglenia klatek, grupowanie impulsów i czas dolotu.

| Klasa | Boss 1 | Boss 7 | Boss 14 | Boss 15 | Boss 15, epicka +6 | Ta sama broń, 60% czasu ostrzału |
|---|---:|---:|---:|---:|---:|---:|
| Zwiadowca | 115,82 | 291,27 | 529,82 | 566,91 | 384,82 | 641,37 |
| Szturmowiec | 134,13 | 337,25 | 613,50 | 656,38 | 445,53 | 742,55 |
| Medyk | 143,01 | 359,41 | 653,93 | 699,65 | 474,89 | 791,48 |
| Technik | 94,14 | 236,62 | 430,54 | 460,67 | 312,67 | 521,11 |
| Tytan | 68,49 | 172,12 | 313,16 | 335,05 | 227,41 | 379,02 |

Wariant epicki to ten sam model broni, jedna gwiazdka, poziom warsztatu +6 oraz montaż nr 2. DPS rośnie o 47,32% dzięki mnożnikom 1,24 × 1,09 × 1,09. To scenariusz porównawczy. Skrzynia nie gwarantuje takiego wyposażenia. Ostatnia kolumna przyjmuje trafienia przez 60% starcia i dzieli TTK przez 0,60. To test wrażliwości na uniki i zmianę pozycji.

| Przykładowy przeciwnik | PŻ z pancerzem, mapy 1 → 8 → 15 | Zwiadowca 15 | Szturmowiec 15 | Medyk 15 | Technik 15 | Tytan 15 |
|---|---|---:|---:|---:|---:|---:|
| Wartownik | 64 → 102 → 140 | 0,55 | 0,63 | 0,69 | 0,49 | 0,35 |
| Egzekutor | 436,8 → 742,2 → 1 047,6 | 4,36 | 5,13 | 5,53 | 3,67 | 2,66 |
| Bastion | 2 130 → 3 844 → 5 563 | 24,00 | 27,75 | 29,63 | 19,51 | 14,18 |

To porównanie tych samych modeli na różnych poziomach skalowania, niezależnie od faktycznej obsady mapy. Pancerz pochłania obrażenia w stosunku 1 do 1. Obniżka PŻ o 20% skraca wytrzymałość elity o około 17%, epika o około 14%, ponieważ zachowali pancerz. Odsłonięty przeciwnik z aktywnym `ColonyExposed` otrzymuje ×1,65 obrażeń.

## AI, fazy i Stacja Polarna

Dla mapy o indeksie `n = numer − 1` szybkość bazowa przeciwnika rośnie o 2,4% × n, a siła techniki o 5,5% × n. Zwykli przeciwnicy i elity mają dodatkowy mnożnik od 0,82 na mapie 1 do 0,95 od mapy 10. Strzelcy po zranieniu zaczynają się cofać wcześniej. Członkowie patrolu próbują otworzyć drugą linię ostrzału przy odległości 4–14 m. Trafienie odległego o 18 m celu wymaga około 0,9 s lotu zwykłego pocisku. W tym czasie ruch w bok może mocniej obniżyć skuteczność Medyka niż Tytana.

Bossowie zmieniają fazę po osiągnięciu ⅔ i ⅓ łącznej wytrzymałości. Zmiana następuje po zakończeniu bieżącego ataku i salwy, z zapowiedzią 1,05 s. Faza II wprowadza specjalny atak, III dodaje atak z echem i zachowuje poprzednią technikę. Siła rośnie do 104% i 108%, a czas początkowej zapowiedzi spada do 91% i 82%.

**Strażnik Szronu** ma 89 200 PŻ i 42 100 pancerza. Przejścia wypadają w przybliżeniu przy 87 534 i 43 768 pozostałych punktów. Pierwsza zmiana następuje dopiero po zniszczeniu pancerza. W porównaniu z mapą 14 wytrzymałość rośnie o 7,0%.

| Technika na mapie 15 | Obrażenia przed redukcją | Znaczenie |
|---|---:|---|
| Pęknięcie lodowca | 42,48 / 44,18 / 45,88 | W III fazie na poziomie 40 do porażki wystarczy kolejno 5, 7, 6, 7 i 8 trafień w kolejności klas z tabeli, bez leczenia i mocy. |
| Kra w II fazie | 34,98 | Odejść od bossa. Początkowa zapowiedź trwa 1,61 s. |
| Zawieja w III fazie | 22,94 + 22,94 | Ruch do bossa, potem od niego. Echo następuje po 1,12 s i zachowuje pierwotny kierunek. |

Przy promieniu strefy 1,85 m zmiana strony przez środek wymaga pokonania ponad 3,70 m w 1,12 s. Tytan przy pełnej prędkości pokonuje 4,76 m. Rozpoczęcie ruchu po 0,25 s zostawia około 3,70 m. Sprawdzić krawędzie areny, przeszkody i reakcję na sygnał przy 30 FPS. To ostrzeżenie dla konkretnej drogi uniku, gracz może też wyjść poza układ stref.

## Postęp i nagrody

Pula walki wynosi `300 + 100n + 10n²`. Boss dostaje 15% puli zaokrąglone w dół. Pozostałe PD zależą od rzeczywistych stanowisk oraz wag 5, 7, 9 i 17 dla zwykłego przeciwnika, weterana, elity i epika. Oba kontrakty dodają łącznie `80 + 15n` PD i `160 + 40n` KR. Kontrakty zapisują nagrodę w momencie wykonania, zabójstwa wymagają zwycięstwa. To stwarza zachętę do powtarzania szybkiego celu i przerywania misji.

| Mapa | Obsada modelowa z bossem | Wytrzymałość bossa | PD walki | PD zadań | KR zadań | Poziom po mapie |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 25 | 26840 | 300 | 80 | 160 | 4 |
| 2 | 58 | 33180 | 410 | 95 | 200 | 7 |
| 3 | 98 | 39690 | 540 | 110 | 240 | 11 |
| 4 | 60 | 46370 | 690 | 125 | 280 | 14 |
| 5 | 58 | 53230 | 860 | 140 | 320 | 17 |
| 6 | 84 | 60260 | 1050 | 155 | 360 | 20 |
| 7 | 96 | 67460 | 1260 | 170 | 400 | 23 |
| 8 | 110 | 74840 | 1490 | 185 | 440 | 26 |
| 9 | 122 | 82390 | 1740 | 200 | 480 | 29 |
| 10 | 134 | 90110 | 2010 | 215 | 520 | 31 |
| 11 | 134 | 98000 | 2300 | 230 | 560 | 33 |
| 12 | 134 | 106070 | 2610 | 245 | 600 | 35 |
| 13 | 134 | 114310 | 2940 | 260 | 640 | 38 |
| 14 | 134 | 122720 | 3290 | 275 | 680 | 40 |
| 15 | 134 | 131300 | 3660 | 290 | 720 | 41 |

**Porównanie z Unity.** W kontroli 45 wariantów z 21 grudnia 2026 na mapie 2 pojawiło się 58, 60 i 58 przeciwników. Na mapie 10 wszystkie trzy próby dały 132 zamiast 134. Na pozostałych mapach liczby zgadzały się z tabelą. Na Stacji Polarnej odnotowano 40 robotów i 94 stworzenia, w tym łącznie ośmiu wrogów na górnym poziomie. Różnice obsady mogą zmienić szanse łupów i liczbę materiałów. Budżet PD pozostaje ten sam, bo gra rozdziela punkty między faktycznie rozmieszczonych przeciwników. Test nagród potwierdził sumę PD walk na wszystkich mapach.

Pełne przejście daje 25 150 PD z walk i 2 775 PD z zadań, razem **27 925 PD i poziom 41**. Same walki dałyby poziom 40. Próg kolejnego poziomu to zaokrąglone `100 × 1,08^(poziom − 1)`. Każda klasa ma własny licznik. Poziom 50 wymaga 53 039 PD, czyli jeszcze 7 pełnych powtórek mapy 15 po 3 950 PD. Poziom 100 wymaga 2 544 775 PD i 638 takich powtórek.

Ostatni z 12 punktów talentów wpada na poziomie 30, w modelu już podczas mapy 10. Klasa ma 18 rang w dwóch gałęziach. Sam poziom zwiększa zdrowie. Dalsze wzmocnienie ofensywy zależy od wyposażenia i badań. Ostatnia kolumna badań wymaga laboratorium na poziomach 8, 14 i 20.

## Skrzynie i dopasowanie ekwipunku

Każde zwycięstwo daje jedną skrzynię. Zagrożenie obejmuje 8 punktów za bossa i sumę wag 1 za weterana, 3 za elitę, 5 za epika. Od drugiej mapy suma bez bossa jest dzielona przez 2 z zaokrągleniem w górę. Pełna mapa 15 daje 68 punktów. W tej sytuacji szanse wynoszą 53% na element pancerza, 43% na broń i 14% na moduł. Losowania typów są niezależne, jakość wspólna.

Na mapach 1–3 jakość jest zawsze niepospolita. Zwykła dochodzi na mapie 4. Dla rzadkiej, epickiej i legendarnej wymagania mapy i poziomu wynoszą odpowiednio 7/7, 10/15 i 13/25. **Mityczny sprzęt wymaga mapy 18 i poziomu 35**, więc jest poza zasięgiem obecnych skrzyń. Materiały mityczne mają osobne losowanie.

| Klasa | Zgodne modele na poz. 41 | Szansa zgodnej broni na 15 | W tym zgodnej legendarnej na 15 | Bez zgodnej broni ze skrzyń po 15 mapach |
|---|---:|---:|---:|---:|
| Zwiadowca | 6/33 | 7,82% | 0,35% | 30,14% |
| Szturmowiec | 10/33 | 13,03% | 0,59% | 12,80% |
| Medyk | 8/33 | 10,42% | 0,47% | 19,76% |
| Technik | 4/33 | 5,21% | 0,24% | 45,44% |
| Tytan | 9/33 | 11,73% | 0,53% | 15,93% |

Ostatnia kolumna mnoży prawdopodobieństwa braku dopasowanej broni osobno dla każdej misji, z uwzględnieniem poziomu przy otwarciu skrzyni. Gracz nadal ma broń startową. Dla każdej z map 13–15 szansa jakości legendarnej wynosi 4,51%. W trzech skrzyniach szansa na przynajmniej jeden legendarny przedmiot, po uwzględnieniu pustych losowań wyposażenia, to **10,06%**.

Pancerz losuje sześć części i trzy ciężary. Przy stałym zagrożeniu 68 na konkretną legendarną część odpowiedniej wagi trzeba średnio `18 / (0,53 × 0,0451) ≈ 753` skrzyń. Zebranie sześciu różnych części tej wagi wymaga średnio 1 845 skrzyń przy samym losowaniu. Premie 2/4/6 części tej samej jakości to +5% PŻ, mnożnik obrażeń otrzymywanych 0,95 i +10% zadawanych. Działają też na niższej jakości. Awans od jednej do pięciu gwiazdek przy łączeniu par wymaga 16 zgodnych kopii. Komplet legendarny z pięcioma gwiazdkami jest złym punktem odniesienia do strojenia kampanii.

## Ekonomia bazy

Kontrakty dają **6 600 KR**. Każda skrzynia dodaje 100–1 000 KR, średnio 550 KR, co daje **14 850 KR** łącznie. Dodatkowe 5% szans na 1–5 jednostek waluty premium daje średnio 2,25 jednostki w kampanii.

Na pierwszej mapie każdy przeciwnik daje materiał. Dalej szanse wynoszą 50% / 65% / 75% / 100% / 100% w kolejności zwykły, weteran, elita, epik, boss. Uwzględniam po 5 sztuk za pomoc od mapy 4 oraz dodatkowe 20 na mapie 13. Oczekiwany wynik to 980,5 losowych materiałów i 3 gwarantowane sztuki antymaterii z fragmentów bossów.

| Źródło lub cel | KR | Złom | Stopy | Obwody | Rdzenie | Kryształy | Antymateria |
|---|---:|---:|---:|---:|---:|---:|---:|
| Średnio po 15 misjach | 14 850 | 529,47 | 245,13 | 98,05 | 68,64 | 28,43 | 13,79 |
| Wszystkie budynki 3 | 3 714 | 410 | 0 | 0 | 0 | 0 | 0 |
| Wszystkie 4 | 5 980 | 579 | 47 | 0 | 0 | 0 | 0 |
| Wszystkie 5 | 8 924 | 781 | 107 | 0 | 0 | 0 | 0 |
| Wszystkie 10 | 37 594 | 2 372 | 641 | 165 | 0 | 0 | 0 |
| Wszystkie 20 | 207 884 | 10 168 | 3 544 | 1 235 | 400 | 53 | 18 |

Koszty są narastające od dowództwa na poziomie 1 i pozostałych budynków na 0. **Pierwszym ograniczeniem jest złom.** Do całej bazy 4 brakuje średnio około 50 sztuk jeszcze przed wydaniem materiałów na badania lub broń. Jedna sztuka wyposażenia na +20 kosztuje 440 materiałów. Siedem sztuk kosztuje 3 080. Plecak ma 10 miejsc, magazyn 1 daje 30. Stosy po 50 dotyczą jednego wariantu materiału, a gra rozróżnia ich 47. Część zapasów może czekać w kolejce.

## Kolejność prób i kryteria decyzji

Poniższe wartości są propozycjami do testu. Audyt nie zmienia parametrów gry.

1. **P0 · Zmierzyć ostatnią arenę.** Wykonać po pięć prób każdą klasą na mapach 1, 7 i 15 z zapisanym stanem wyposażenia. Mierzyć medianę czasu od pierwszego trafienia, udział czasu celnego ostrzału, zgony i obrażenia na fazę. Powtórzyć na mapie 15 przy 30 i 60 FPS. Szczególnie sprawdzić wyjście Tytana z echa Zawiei.
2. **P0 · Zbliżyć tempo klas.** Przetestować zmianę PM z 0,75 do 0,90, karabinu z 0,80 do 0,90 oraz tempa Nocnej zmiany z ×3 do ×2. To daje około 225 DPS Medyka i Szturmowca oraz 522,5 DPS Tytana w pełnym cyklu. Jeśli mediana najwolniejszej klasy nadal przekracza 150% czasu najszybszej, przetestować osobno obniżenie bazowego tempa Tytana.
3. **P1 · Skrócić końcówkę po porównaniu klas.** Jeśli mediana finału przekracza 300 s, przetestować liniowe obniżenie łącznej wytrzymałości od 0% na mapie 8 do 25% na 15. Da to 98 475 punktów finału. Zachować proporcje pancerza i progi faz. Skontrolować, czy gracz widzi przynajmniej jedną pełną sekwencję nowej fazy.
4. **P1 · Zagwarantować przydatny łup.** Po pięciu zwycięstwach bez zgodnej broni dać wybór jednego modelu klasy przy kolejnym zwycięstwie. Osobno sprawdzić wymianę duplikatów pancerza. Zmierzyć udział graczy bez pasującego ulepszenia po mapach 6 i 12.
5. **P1 · Skorygować koszt wczesnej bazy.** Przetestować po 5 sztuk złomu za pierwsze zwycięstwo na mapach 4–15. Dodatkowe 60 sztuk pokryje średni niedobór do bazy 4. Zweryfikować wpływ skrytek oraz kolejki magazynu przed podniesieniem stałych nagród.
6. **P2 · Ustalić przeznaczenie poziomów 42–100.** Jeśli finał ma kończyć rozwój klasy, przenieść nagrody końcowe w okolice poziomów 40–50. Jeśli dalszy rozwój ma towarzyszyć nowym mapom, pozostawić limit i wyraźnie pokazać wymaganie mapy 18 dla sprzętu mitycznego.

## Źródła w projekcie

Ścieżki względem `Project Frontier/Assets`.

- Walka i klasy — `Scenes/Mapa_2_Hangar.unity`, `Campaign/Scripts/{WeaponShooting,ProjectileMovement,PlayerHealth,EnemyHealth,PlayerMovement}.cs`, `FrontierLobby/ClassPower.cs`, `Campaign/Hangar/{HeavyPilot,PilotSkill,PilotTalents,ResearchTree,FrontierAbilities}.cs`, `Campaign/Scout/CycloneLaser.cs`.
- Przeciwnicy — `FrontierGear/{FoeCatalog,FoeAgent,FoeCombat,FoeTactics,BossPhases,FoeEncounters,FoeReinforcements,FoePopulationChecks}.cs`.
- Wyposażenie i nagrody — `FrontierGear/Resources/GearLibrary.asset`, `FrontierGear/{GearBag,GearLibrary,ClassOutfit,ArmoryWork,RoundLoot,LootRules}.cs`.
- Kampania i baza — `Campaign/Scripts/{EnemySpawner,PlayerProgression,Storage}.cs`, `Campaign/Hangar/{MissionBalance,MissionContracts,FieldJobs,ColonyMission,ArmoryBench,Outpost}.cs`.
