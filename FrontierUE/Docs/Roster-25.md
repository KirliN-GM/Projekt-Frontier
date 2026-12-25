# Project Frontier · 25 grudnia 2026

**Zakres wersji** — Unreal Engine 5.9, edytor i gra na Windows, gałąź `ue-etap-05`. Punktem wyjścia był commit `760a4be`. W tym etapie nie powstała aktualizacja APK. Starszy instalator Androida zawiera wcześniejszy kod.

## Jak obejrzeć zmiany

Uruchom `Builds\Windows\Frontier.exe` z głównego folderu FrontierUE. Klawisz **C** otwiera klasy. Wybierz jedną z pięciu przebudowanych klas i użyj przycisków **Zbliżenie 3D** oraz **Portret klasy**. Przycisk **Model 3D** przywraca widok animowanej postaci. Otwórz **Ekwipunek**, załóż element pancerza lub zmień osprzęt, następnie obejrzyj ponownie model. Klawisz **M** w menu prowadzi do wyboru mapy. **Stratos** ma numer 4. W misji **V** zmienia kamerę, **Q/E** obracają postać, a **F** wykonuje skok.

W projekcie edytora naciśnij **Play**. Poziom `RedArsenal` widoczny przed uruchomieniem to wspólna scena startowa. Właściwa geometria pojawia się po wybraniu misji. Zrzuty z testów są w lokalnym katalogu `Builds\Windows\QA-UE\Roster`.

## Modele i sprzęt

| Klasa | Elementy odróżniające postać w ruchu |
| --- | --- |
| Zwiadowca | Oliwkowy kaptur, trzy soczewki, lekki pancerz i luneta |
| Szturmowiec | Klinowy hełm, pomarańczowa szczelina, czerwone naramienniki |
| Medyk | Zaokrąglona osłona twarzy, jasne płyty, turkusowe krzyże |
| Technik | Maska spawalnicza z optyką, radio z anteną, ochrowe osłony |
| Tytan | Szeroki kołnierz, warstwowe barki i podwójny wizjer |
| Taran | Zachowany model referencyjny z bursztynowym wizjerem i strzelbą |

Pięć nowych siatek ma wspólny szkielet i bazowy kombinezon Tarana. Zmieniłem proporcje, wymodelowałem hełmy, osłony i osprzęt klas, dodałem powierzchnie ceramiki, metalu i szkła ze śladami zużycia. Sztywne płyty są miejscami gładsze niż powierzchnia Tarana. Portrety to osobne ilustracje. Rzeczywisty wygląd w grze pokazują zrzuty **Detail** i **Shoulder**.

Każdy z pięciu nowych modeli ma 19 kości i cztery poziomy szczegółowości. W profilu mobilnym gra pomija najcięższy poziom. Gdy ciało jest ukryte w pierwszej osobie, gra pomija też pracę nad ustawieniem stóp. Widok portretów przechowuje tylko ostatni zdekodowany obraz. Narzędzia `Operators.cjs` i `Operators.py` pozwalają odtworzyć siatki z lokalnego źródła Breacher i zaimportować je przez Interchange. Do gry wystarczą gotowe zasoby UE. Surowe pliki GLB nie są częścią tej aktualizacji.

Ruch tułowia, odciążenie nogi, lądowanie, upadek i unik wynikają z tempa oraz kierunku ruchu. Są to animacje proceduralne. Sześć miejsc pancerza i dziesięć rodzajów osprzętu odzwierciedla założony zestaw. Warianty korzystają z tych samych części w różnych kombinacjach. 124 wpisy modułów nie oznaczają 124 osobnych siatek.

## Asysta i skok

W trybie **Asysta + auto** gracz nadaje kierunek. Gra może skorygować tor strzału o maksymalnie 12° w poziomie, a przy ręcznym obracaniu lub pochylaniu o 6°. Cel musi być widoczny i w zasięgu. Asysta nie zmienia obrotu pilota ani kamery. **Ręczne Pro** zachowuje kontrolę nad każdym strzałem.

Skok ma nadal wysokość 3 m. Niskie osłony do 1,5 m można przeskoczyć. Ściany i wysokie kontenery mają dodatkową kolizję dla postaci. Pozostawiono otwarte przejścia, rampy i użytkowe podesty. Na Stratos sprawdzono w silniku ścianę, jej obniżony fragment i kontener na poziomie podłoża, na szczycie skoku i po wybiciu z osłony. Próba używa kapsuły gracza. Osobno sprawdzono przejście obok ściany, promienie kamery i widoczność nad przeszkodą oraz przez nią.

## Kampania

Nowa kariera zaczyna się na mapie 1. Gra przenosi dawny wybór 16 na 15. Misję 16 wycofano z rozgrywki, nawigacji i postępu. Jej dane źródłowe oraz scena startowa pozostają potrzebne do odczytu poprzednich danych i kontrolnych testów bossa.

Zachowano główne trasy i obydwa poziomy. Przebudowa objęła 119 osłon z kolizją, oznaczenia, obiekty przy trasie i dalszy plan. Zadania otrzymały 27 wariantów urządzeń i oznaczeń. Niektóre mają wspólną obudowę. Na mapach 3, 5, 6, 9 i 10 początkowe ustawienie postaci prowadzi w stronę przejścia na prawo lub lewo od przegrody. Przy odrodzeniu na arenie bossa kierunek pozostaje bez zmian.

| Mapa | Znak rozpoznawczy | Osłony | Zgony Tarana | Drugi przebieg | Zgony |
| --- | --- | ---: | ---: | --- | ---: |
| 1. Frontier | oznaczenia śluz i doków transportowca | 1 | 2 | Zwiadowca | 2 |
| 2. Khepri | obrotowe żagle odsalania | 3 | 1 | Szturmowiec | 2 |
| 3. Nereida | turbiny pływowe w obudowie | 8 | 3 | Medyk | 3 |
| 4. Stratos | widły cumownicze, lampy i nadajnik Iry | 5 | 2 | Technik | 3 |
| 5. Eden-0 | uszkodzona kopuła botaniczna | 5 | 2 | Tytan | 4 |
| 6. Borealis | maszty pogodowe pośród lodowców | 6 | 4 | Taran | 4 |
| 7. Vulcan | przewody pieców i dopływ stopu | 7 | 4 | Zwiadowca | 4 |
| 8. Helix | przerwana obręcz stacji | 9 | 4 | Szturmowiec | 4 |
| 9. Lumen | świecące formacje mineralne | 10 | 4 | Medyk | 8 |
| 10. Nexus | rozszczepiony monolit i lewitujące romby | 10 | 6 | Technik | 5 |
| 11. Rdzawy Azyl | suwnice przeładunkowe | 11 | 5 | Tytan | 6 |
| 12. Bastion Helios | podwieszone moduły medyczne | 11 | 6 | Taran | 6 |
| 13. Odlewnia Ferrum | manipulatory hutnicze | 11 | 6 | Zwiadowca | 7 |
| 14. Nocny Pasaż | pionowe szyldy i neony | 11 | 5 | Szturmowiec | 5 |
| 15. Stacja Polarna | segmentowe anteny śledzące | 11 | 6 | Medyk | 11 |

**Jak czytać tabelę.** W obu seriach bot przeszedł 15 z 15 tras. Pierwszą serię wykonano po dodaniu osłon, przed ostatnimi zmianami wyglądu i kierunku startu. Druga obejmuje wersję końcową i sześć klas wybieranych kolejno. W pierwszej serii odnotowano 60 zgonów, w drugiej 74. Bot prowadzi walkę według scenariusza testowego i nie symuluje decyzji typowego gracza. To test dostępności celów, przejść i ewakuacji. Asystę sprawdzono oddzielnie. Największą różnicę widać u Medyka na Stacji Polarnej. Do wniosków o balansie potrzebny jest porównywalny zestaw starć każdej klasy.

## Co zweryfikowano

- Obie kompilacje Win64 Development, w tym moduł edytora. W edytorze 25 testów danych i 1 test banku radiowego oraz kontrola menu w 1920 × 1080.
- 75 testów Node, bez pominięć. Testy C++ objęły 2700 próbek skoku, 9420 porównań promieni, 10 800 przypadków wyprzedzania celu, 1080 cykli magazynka i 60 grywalnych modeli broni. Test połączeń części nie wykrył rozłączonych grup w 3456 siatkach.
- W gotowej grze Windows sprawdzono 41 widoków interfejsu w każdym z dwóch profili, sześć modeli w trzech ujęciach menu ze sprzętem i bez dodatkowych modułów, osiem póz każdej klasy, efekty broni i umiejętności.
- Dla każdej mapy sprawdzono trzy kamery i asystę. Po korekcie kierunku startu powtórzono wszystkie te próby dla pięciu zmienionych map oraz test kolizji na Stratos.
- Galeria lokalna `Builds\Windows\QA-UE\Roster\Podglad.html` zawiera 87 zrzutów. Otwórz obraz, aby ocenić go w oryginalnym rozmiarze. W katalogu obok są dwa zestawienia PNG. Galeria działa bez serwera i bez sieci.

## Wydajność

Pomiar na Windows w trybie Development, DX11, GeForce RTX 5050 Laptop, 1280 × 720, bez synchronizacji pionowej. Taran poruszał się do przodu w tym samym fragmencie każdej mapy. Próbki pochodzą z profilera CSV Unreal. Krok symulacji wynosił 1/30 s. Czas klatki pokazuje pracę silnika przy nieograniczonym renderowaniu. Nie przeliczam go na FPS telefonu.

Dla każdego zestawu wykonano trzy przebiegi. Z każdego po rozgrzaniu wzięto 240 klatek, razem 8640 klatek. W kolumnach podano mediany trzech wyników przed i po zmianie. P95 to czas, w którym zmieściło się 95% klatek danego przebiegu. CPU oznacza czas wątku gry, RAM to szczyt pamięci roboczej procesu, a VRAM odczyt lokalnej pamięci GPU. Przy czasach niższa liczba jest lepsza.

| Profil Windows | Mapa | Klatka, ms | P95, ms | CPU, ms | GPU, ms | RAM, MiB | VRAM, MB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| PC | Frontier | 4,80 → 4,10 | 6,45 → 5,09 | 2,14 → 1,97 | 4,63 → 4,07 | 590,7 → 605,2 | 306,6 → 313,8 |
| PC | Stratos | 4,15 → 4,64 | 5,26 → 6,53 | 1,93 → 2,08 | 4,12 → 4,45 | 676,2 → 684,1 | 335,1 → 336,9 |
| PC | Stacja Polarna | 4,70 → 4,42 | 6,54 → 6,15 | 2,22 → 2,09 | 4,49 → 4,31 | 654,6 → 664,5 | 326,9 → 331,0 |
| Mobilny | Frontier | 3,55 → 3,63 | 4,68 → 4,98 | 2,03 → 2,01 | 3,65 → 3,66 | 589,6 → 600,9 | 263,0 → 269,3 |
| Mobilny | Stratos | 3,37 → 3,38 | 4,69 → 4,33 | 1,84 → 1,85 | 3,38 → 3,36 | 668,0 → 669,6 | 305,7 → 306,6 |
| Mobilny | Stacja Polarna | 3,51 → 3,65 | 4,96 → 4,65 | 1,99 → 2,04 | 3,48 → 3,65 | 645,7 → 653,2 | 293,3 → 296,0 |

Profil mobilny używa uproszczonego renderowania na PC. Łączna liczba trójkątów nowej warstwy otoczenia w 15 misjach spada z 266 416 do 124 458 (o 53,3%). Ta liczba obejmuje tylko dodaną warstwę. Zużycie pamięci i płynność na Androidzie wymagają osobnego pomiaru na urządzeniu.

Największy koszt przebudowy zaobserwowałem na Stratos w pełnym profilu. Mediana czasu klatki wzrosła o 0,50 ms, a P95 o 1,27 ms. W profilu mobilnym mediana na tej mapie zmieniła się o 0,01 ms. Na wszystkich trzech mapach wzrosło szczytowe użycie RAM. Różnice rzędu setnych części milisekundy mogą wynikać z wahań pracy komputera.

### Porównanie klas na Stratos

Osobny przebieg na każdą klasę, 240 klatek na klasę w profilu mobilnym Windows. Wynik obejmuje całą scenę wraz z bronią i przeciwnikami. Pojedynczy przebieg pozwala wychwycić duże różnice. Nie wystarcza do ustalenia stałej kolejności wydajności modeli.

| Klasa | Klatka, ms | P95, ms | CPU, ms | GPU, ms | RAM, MiB | VRAM, MB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Zwiadowca | 3,63 | 5,10 | 1,90 | 3,59 | 690,1 | 324,0 |
| Szturmowiec | 3,58 | 5,04 | 1,99 | 3,56 | 689,8 | 323,5 |
| Medyk | 3,92 | 5,50 | 2,12 | 3,94 | 685,6 | 324,1 |
| Technik | 3,80 | 5,41 | 2,06 | 3,65 | 689,9 | 324,6 |
| Tytan | 3,39 | 4,49 | 1,84 | 3,35 | 684,3 | 324,1 |
| Taran | 3,48 | 4,36 | 1,86 | 3,48 | 667,4 | 306,6 |

## Powtórzenie prób

Z katalogu FrontierUE w PowerShell można uruchomić poniższe polecenia. Każdy pomiar wydajności należy wykonywać osobno. Testy korzystają z odrębnego katalogu zapisu. Sonda tras wyłącza rysowanie sceny, dlatego czasy jej przejścia nie służą do obliczania FPS.

```powershell
.\Tools\CheckWindows.ps1 -DX11 -Roster
.\Tools\CheckWindows.ps1 -DX11 -Roster -SuitQA -MobilePreview
.\Tools\CheckWindows.ps1 -DX11 -Tour -Maps 1,4,15
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -PilotControls
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -Route
.\Tools\CheckWindows.ps1 -DX11 -ActionPoses
.\Tools\CheckWindows.ps1 -DX11 -WeaponFX
.\Tools\MeasureWindows.ps1 -Maps 4,1,15 -Repeats 3
.\Tools\MeasureWindows.ps1 -Maps 4,1,15 -MobilePreview -Repeats 3
```
