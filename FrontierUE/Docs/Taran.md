# Taran / Breacher

W menu **Klasy** wybierz **06 Taran** albo naciśnij **6**. Przed zatwierdzeniem możesz obejrzeć pancerz i broń. Kliknij **Zbliżenie 3D** i przeciągnij postać w bok, by ją obrócić. Przycisk **Cała postać** przywraca szerszy kadr. Obie opcje działają dla wszystkich sześciu klas.

Przycisk **Powiększ** pod miniaturą otwiera ilustrację. **Model 3D** przywraca animowany podgląd. W profilu możesz otworzyć zakładkę **Talenty**.

## Pierwsza linia

Taran otwiera drogę przez ciasne pomieszczenia. Podejdź do przeciwnika za osłoną i zachowaj Wyłom na chwilę, w której skończą się naboje. Jeśli nie możesz podejść, wycofaj się za narożnik i pozwól przeciwnikowi skrócić dystans.

- Początkowo ma 148 HP, 20% pancerza i prędkość 4,65 m/s. Wymaga ciężkiego pancerza. W obu gniazdach może nosić wyłącznie strzelby.
- Startowa strzelba **Breach** ma 5 nabojów, zasięg 9 m i nominalną szybkostrzelność 2,4 strzału na sekundę. Pełne trafienie zadaje 120 obrażeń przed modyfikatorami. Środkowa śrucina odpowiada za 28%, pozostałe sześć za 12% każda. Osłona może zatrzymać część śrutu.
- **Wyłom** natychmiast uzupełnia magazynek. Przez 6 sekund Taran otrzymuje o 35% mniej obrażeń i zadaje o 40% więcej obrażeń trafieniami z odległości do 5 m. Podstawowe odnowienie trwa 24 s od aktywacji.
- Na strzelnicy tory znajdują się 5, 7 i 6 m przed linią startu. Dystans do tarczy zależy jeszcze od ruchu w bok i różnicy wysokości. Trafienie kilku śrucin z jednego naboju liczy się do celności tylko raz.

## Talenty

Każdy talent ma trzy rangi. W każdej gałęzi kolejny talent wymaga co najmniej drugiej rangi poprzedniego oraz odpowiedniego poziomu postaci.

| Poziom | Przetrwanie i mobilność, efekt jednej rangi | Walka strzelbą, efekt jednej rangi |
|---|---|---|
| 2 | Stalowy krok zwiększa prędkość o 0,15 m/s | Kartacz zwiększa obrażenia o 4% |
| 6 | Grodź dodaje 2 punkty procentowe pancerza | Podajnik skraca przeładowanie o 5% |
| 12 | Oblężenie wydłuża Wyłom o sekundę | Drugi wyłom skraca odnowienie o sekundę |

## Głos i wygląd

W ustawieniach głosu dostępne są Nova, Atlas i Echo. W każdym języku postać ma 12 kwestii, po dwie reakcje na aktywację mocy, przeładowanie, eliminację, unik, trafienie i strzał. Odstępy między wypowiedziami ograniczają ich częstotliwość. Dwa banki PVA1 zawierają łącznie 72 nagrania z napisami.

## Model 3D

W menu i misjach Taran korzysta z siatki szkieletowej z ciężkimi płytami, bursztynowym wizjerem, żółtym oznaczeniem lewego naramiennika i nabojami na piersi. Obróć postać w zbliżeniu, by obejrzeć pas, mocowania i plecy. W menu Taran sprawdza zapas amunicji, ogląda broń i unosi pięść. Na wysokich ustawieniach Windows reflektor rzuca cienie na pancerz. Podgląd mobilny pomija ten reflektor.

Źródłem modelu jest widok postaci w pozie A, przekształcony przez Tripo H3.1 w Creative Claw. Źródłowy plik GLB zawiera 84 804 trójkąty i nieruchome dłonie. Skrypt `Tools/BreachScan.cjs` dopasowuje postać do 19 kości, przycina mankiety i usuwa nieruchome dłonie. Korpus przed importem ma 80 706 trójkątów i 45 163 wierzchołki. Gra dokłada rękawice, ruchome palce, broń i założony ekwipunek. Poziomy szczegółowości w UE mają progi rozmiaru ekranowego 1, 0,5, 0,25 i 0,125. Profil mobilny rozpoczyna od drugiego poziomu. W razie braku zasobu gra zachowuje wcześniejszy model segmentowy.

Gotowa siatka znajduje się w `Content/Frontier/Skinned/Breacher/SkeletalMeshes`. Materiał `M_BreachCeramic` i trzy mapy 4096 × 4096 znajdują się obok w `BreachMaterials`. Materiał korzysta z koloru, chropowatości, metaliczności i normalnych. Zapisany plik projektu zawiera wszystkie zasoby potrzebne do gry.

Do ponownego importu służy lokalny plik `Tools/TaranRaw.glb` o skrócie SHA-256 `CD3134A67555256072195B2DD31616391A771BB7761631B4F84B6BE4D90CAE46`. W katalogu projektu wykonaj `node Tools/BreachScan.cjs Tools/TaranRaw.glb`, a następnie uruchom w UE 5.9 skrypt `Tools/BreachScan.py` przez wtyczkę Python. Skrypt przypisuje materiał po imporcie samej geometrii. Zmiana geometrii wymaga czystego docelowego pakietu, ponieważ importer chroni istniejące zasoby przed nadpisaniem inną siatką.

## Klasy i animacja

Pozostałe pięć klas zachowuje własne modele bazowe. Nowe elementy geometrii w `FrontierPilotKit.h` dodają m.in. dalmierz Zwiadowcy, osłonę Szturmowca, oznaczenie ratunkowe Medyka i mocowania Tytana. Elementy korzystają z materiałów w `Content/Frontier/Surfaces`. Zakładany przedmiot zastępuje odpowiednią część zestawu.

Każda klasa ma własny ruch przeładowania i aktywacji. Zwiadowca sięga do hełmu, Szturmowiec dociska kolbę, Medyk kieruje dłoń do drużyny, Technik sprawdza terminal, Tytan opiera ciężar na przedniej nodze, a Taran przeładowuje strzelbę podczas Wyłomu. Czasy działania umiejętności są niezależne od długości animacji.

Ruch palców dłoni podtrzymującej broń jest widoczny w kamerze pierwszoosobowej wszystkich klas oraz w modelu Tarana. Profil mobilny upraszcza zgięcia paliczków. Łuski broni kinetycznej odbijają się od podłoża, lecz nie wykrywają ścian. Podgląd mobilny zmniejsza pulę efektów i wyłącza dodatkowe światło przy lufie.

## Weryfikacja

Zrzuty z testów są w `Builds/Windows/QA-UE/Taran`. Testy wykonano na Windows, w tym w trybie podglądu mobilnego. Wydanie Android 0.1.4 pozostaje bez zmian.

- `Tools/CheckMenu.ps1` sprawdza ekran klas, profil, ekwipunek, oba języki, strzelnicę, przeładowanie, Auto i powrót do misji.
- `Tools/CheckWindows.ps1 -DX11 -FieldArms` zapisuje widoki z góry, zza ramienia i z oczu dla każdej klasy. Opcja `-PoseTime` w osobnym teście menu pozwala zatrzymać ruch Tarana w określonej sekundzie.
- `Tools/Avatar.test.cpp` sprawdza geometrię, ustawienie stóp i kadry portretowe. `Tools/Locomotion.test.cpp` testuje chód, bieg, skręty, unik i reakcje na strzał przy 30, 60 oraz 120 krokach obliczeń na sekundę. Wynik przesunięcia stopy dotyczy płaskiego podłoża w symulacji.
- `Tools/CheckWindows.ps1 -DX11 -MobilePreview -PilotControls -ForcePilot 5` sprawdza zestaw testów UE i sterowanie. Numer 5 jest wewnętrznym identyfikatorem szóstej klasy.
- `Tools/CheckWindows.ps1 -DX11 -MobilePreview -Route -ForcePilot 5` uruchamia bota na 16 mapach. Zgony i odrodzenia są rejestrowane oddzielnie. Trasy testują przejście misji bez mierzenia wydajności GPU.
- `Tools/PilotVoice.ps1 -VerifyOnly` weryfikuje wszystkie 432 próbki i 144 napisy sześciu klas. Skrypt nie nadpisuje nagrań Tarana. Do ponownego złożenia jego banków z prywatnych nagrań służy `Tools/PackBreacher.cjs`.
- `node Tools/Survival.cjs` symuluje rozwój i losowanie ekwipunku. Przy ziarnie 20261223 Taran ukończył 200 kampanii, z czego 48 bez śmierci. Odnotowano 572 zgony, w tym 447 podczas walk z bossami. Model zakłada podejście na 4,5 m i pomija osłony. To osobny test od przejścia map przez bota w silniku.

### Test nowej siatki i balansu z 25 grudnia 2026

Wersja Windows DX11 i profil mobilny Windows przeszły po 41 widoków menu. Testy misji objęły 18 widoków z trzech kamer, 48 ujęć podczas aktywacji i przeładowań oraz 18 ujęć efektów wystrzału. W 24 momentach chwytu odległość od punktu mocowania magazynka wyniosła 0,00000 cm w logu. To pomiar położenia dłoni względem punktu odniesienia. Poszczególne palce mogą wnikać w obudowę broni.

Bot w UE ukończył Taranem wszystkie 16 osobno uruchamianych map. Po korekcie balansu podczas walk z bossami zginął 58 razy, poza arenami 6 razy. Łącznie były 64 zgony wobec wcześniejszych 67. Najwięcej problemów nadal sprawia mu mapa 15. Ostatnia korekta po tym teście dotyczyła wyłącznie wczytywania tekstur w podglądzie menu.

| Mapa | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Zgony | 2 | 1 | 3 | 2 | 2 | 4 | 4 | 4 | 5 | 5 | 5 | 6 | 6 | 5 | 7 | 3 |

Oddzielne [porównanie 1000 kampanii na klasę](Survival-25.md) używa symulacji walki z rozwojem wyposażenia. W tej próbie liczba zgonów na arenach spadła o 10,74%. Wyniki obu metod opisują różne zachowania i warunki walki.

### Poprzedni test Windows z 25 grudnia 2026, wersja 091562b

Bot grający Taranem ukończył każdą z 16 map w osobnej próbie. W teście z wyłączonym renderowaniem odnotowano 67 zgonów i 67 odrodzeń. Na areny bossów przypadły 62 zgony (92,5%). Najwięcej było ich na mapie 15. To wynik konkretnego sposobu sterowania botem. Nie mierzy liczby klatek na telefonie ani średniej liczby zgonów innych graczy.

| Mapa | Zgony na trasie | Zgony na arenie | Razem |
|---|---:|---:|---:|
| 1 | 0 | 2 | 2 |
| 2 | 0 | 2 | 2 |
| 3 | 0 | 3 | 3 |
| 4 | 0 | 3 | 3 |
| 5 | 0 | 2 | 2 |
| 6 | 0 | 4 | 4 |
| 7 | 0 | 4 | 4 |
| 8 | 0 | 3 | 3 |
| 9 | 1 | 4 | 5 |
| 10 | 0 | 6 | 6 |
| 11 | 0 | 5 | 5 |
| 12 | 0 | 6 | 6 |
| 13 | 1 | 5 | 6 |
| 14 | 0 | 5 | 5 |
| 15 | 2 | 5 | 7 |
| 16 | 1 | 3 | 4 |
| **Łącznie** | **5** | **62** | **67** |

Edytor UE przeszedł test 41 widoków w 1920 × 1080. Gra Windows przeszła test tych samych widoków w 1280 × 720 na ustawieniach komputera i w podglądzie mobilnym. Dodatkowo sprawdzono 24 testy danych oraz trzy kamery w misji dla każdej z sześciu klas. Pliki `Fist.png` oraz `Shells.png` pokazują zbliżenie podczas gestu i sprawdzania amunicji.
