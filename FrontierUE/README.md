# Project Frontier w Unreal Engine 5.9

**Uruchom grę dwuklikiem w `Frontier.cmd`.** Plik otwiera skompilowany projekt C++ w oknie 1280 × 720 na mapie 16. W lewym górnym rogu powinien pojawić się napis „Czerwony Arsenał”.

**Do pracy w edytorze** użyj `Edytor.cmd` lub `Frontier.uproject` w tym katalogu. Wybierz **Play**. Przed rozpoczęciem gry możesz zaznaczyć `Frontier_Landing` w panelu Outliner i nacisnąć **F**, żeby ustawić widok na miejscu startu. Poziom `Lvl_TopDown` należy do osobnego projektu szablonowego. Oryginał Unity pozostał w katalogu `Project Frontier` z commita `58cdbd8`.

![Start na mapie 16 w trybie C++](Docs/Arsenal-Start.png)

## Sterowanie na komputerze

| Działanie | Klawisze |
|---|---|
| Ruch i obrót postaci z kamerą | WASD i Q/E |
| Wybór przy starcie w promieniu 6 m | 1 Zwiadowca, 2 Szturmowiec, 3 Medyk, 4 Technik, 5 Tytan |
| Strzał do przodu | Spacja lub lewy przycisk myszy, po opróżnieniu magazynka broń przeładowuje się automatycznie |
| Skok i unik | F i lewy Shift |
| Umiejętność klasy | C |
| Aktywacja celu | Podejdź do znacznika na właściwym piętrze. Przy celu czasowym pozostań w zasięgu. |
| Ponowienie po śmierci albo po ewakuacji | R |
| Przejście między mapami 16 i 1 | M zachowuje klasę, zeruje postęp bieżącej misji. Puść klawisz przed kolejnym przejściem. |
| Skrót do Komendanta na mapie 16 | B w wersji deweloperskiej pomija wcześniejsze zadania |
| Zamknięcie okna gry | Alt+F4 |

## Co można sprawdzić

- **Czerwony Arsenał** ma dwa poziomy i pięć kładek na wysokości 4,5 m. Oświetlenie uwzględnia 380 źródeł i 1181 cieni zapisanych w teksturze. Działa 14 punktów misji, brama i punkt kontrolny. Komendant korzysta z dziewięciu ruchomych części i trzech faz walki. Ewakuacja po zwycięstwie losuje skrzynkę z szansą 80%. Wynik pozostaje w pamięci, bez przyznawania przedmiotów do profilu.
- **Statek Frontier** ma pięć sekcji i otwarte śluzy. W hangarze wykorzystano 17 siatek z Unity. Po przejściu na statek podążaj w prawo w kierunku mostka. Na tym etapie jest to zwiedzanie i próba sterowania. Maszyny są nieruchome, część detali jest uproszczona. Brakuje patroli, misji, blokad śluz i Regenta.
- **Klasy** korzystają z uproszczonych ruchomych modeli. Zwiadowca uruchamia kamuflaż, Szturmowiec przyspiesza i otrzymuje mniej obrażeń, Medyk stawia pole leczenia, a Technik przywołuje drona obronnego. Tytan zwiększa szybkostrzelność i odporność na sześć sekund. Aktywacja rozpoczyna odnowienie, którego zmiana klasy nie skraca. Brak pasków życia nad postaciami.

![Hangar statku Frontier](Docs/Frontier-Hangar.png)
![Pojedynek z Komendantem](Docs/Komendant.png)

Do przeniesienia pozostały między innymi geometria map 2–15, pełne AI, docelowe animacje, progresja, wyposażenie, profil, menu, baza i sieć. Arena bossa używa podstawowych statystyk klas. Balans i trafienia wymagają porównania z Unity. Sterowanie mobilne i kompilacja na Androida czekają na próby na urządzeniu.

## Kompilacja i testy

1. W katalogu FrontierUE uruchom w PowerShell `./Tools/Build.ps1`. Build Win64 Development Editor został sprawdzony z UE 5.9, Visual Studio Community, MSVC 14.52 i Windows SDK 10.0.28000.0. Katalog domyślny silnika to `%USERPROFILE%\Epic Games\UE_5.9`. W razie innej lokalizacji dodaj do skryptu parametr `-UnrealRoot` ze ścieżką instalacji. Dziennik znajduje się w `Saved/FrontierBuild.log`.
2. Uruchom `./Tools/CheckNative.ps1` po kompilacji. Skrypt testuje moduł gry bez grafiki w procesach UnrealEditor-Cmd. Sprawdza wczytanie danych, model Komendanta, strzelanie, obrażenia, przeładowanie, aktywację umiejętności i przejście na statek przy trzymaniu M. Dzienniki trafiają do `Saved/QA-*.log`.
3. Uruchom `./Tools/MapOneStage.ps1`, aby odczytać geometrię statku w oddzielnym procesie UE. Parametr `-Rebuild` odtwarza dane źródłowe i przebudowuje poziom w Saved/StageOne. Po sprawdzeniu należy przenieść razem MapOne.umap oraz katalog Frontier/MapOne.

### Podgląd bez SDK

`Graj-Tytanem.cmd` to wcześniejszy podgląd ruchu w Blueprintach. Przygotowuje go `./Tools/Preview.ps1 -PrepareOnly`. Działa tylko na mapie 16 z Tytanem, bez walki i misji. Pliki w `Saved/Preview` są tymczasowe.

## Odtwarzanie i testy

- `./Tools/Check.ps1` porównuje dane z Unity, uruchamia testy Node i sprawdza 37 warunków ruchu i walki z bossem przez MSVC w C++17 i C++20. UnrealEditor-Cmd weryfikuje rozmieszczenie obiektów, kolizje, materiały i miejsce startu. Na osobnej kopii podglądu w Saved/PreviewQA mierzy ruch, obrót, pracę nóg, kamerę, skok i lądowanie w dwóch przebiegach gry po 150 klatek. Opcja `-SkipPilot` pomija część z postacią. Test nie kompiluje modułu Frontier.
- `node Tools/MigrateData.cjs` eksportuje do Campaign.json dane 16 map, 154 sektorów, 5 klas, 53 definicji broni, 124 modułów, 63 przedmiotów użytkowych i 26 gatunków. Nie wszystkie bronie występują w aktualnej puli grywalnej. Dane obejmują 142 wpisy ataków oraz reguły nagród.
- `node Tools/Arsenal.cjs` tworzy Arsenal.json z opisem poziomu i sprawdza drogi przejścia. Po zmianie geometrii trzeba ponownie zbudować mapę.
- `node Tools/MediaInventory.cjs` buduje Media.json z identyfikatorami, ścieżkami i sumami kontrolnymi. Dodanie `--check` do każdego z tych trzech poleceń sprawdza zgodność bez zapisu.
- `node Tools/Pilots.cjs` zapisuje 494 elementy pięciu zestawów startowych, punkty obrotu oraz wyloty luf w Pilots.json. `Tools/BakePilots.py` generuje z nich 36 siatek i Blueprinty. Przy przebudowie użyj osobnego projektu roboczego z włączonym GeometryScripting, Campaign.json i Pilots.json w Content/FrontierData oraz pustymi katalogami Pilots i Playtest w Content/Frontier. Gotowy podgląd nie wymaga tego dodatku.
- `node Tools/Meshes.cjs` i `node Tools/Meshes.cjs --rigged` tworzą pliki wymiany GLB w Saved/Meshes. Po imporcie tekstur wykonaj w UE kolejno `Tools/ImportMeshes.py` i `Tools/ImportRigged.py`. W Originals są cztery oryginalne postacie i pięć broni. W Skinned są cztery postacie z 19 kośćmi każda i zestawami fizyki. UE przy imporcie usunął ze statycznego modelu Recon 1270 trójkątów o zerowej powierzchni. Modele szkieletowe czekają na podłączenie animacji.
- Przy zmianie oświetlenia uruchom `node Tools/ArsenalLight.cjs`. W czystym projekcie tymczasowym w `Saved/LightStage1` umieść Arsenal.json w Content/FrontierData oraz DuneMetalWear i DuneSandField w Content/Frontier/Textures. Uruchom tam `BakeMap.py`, potem `LightMap.py`, następnie `VerifyMap.py`. Przenieś zweryfikowane Surfaces i RedArsenal.umap do projektu. Zwykła przebudowa mapy używa istniejących materiałów.
- Po kompilacji modułu import można powtórzyć poleceniami poniżej z poziomu FrontierUE. Przy zmianie katalogu instalacji popraw pierwszą linię. Przebudowa nadpisuje wygenerowaną mapę, także ręczne zmiany w jej obrębie. Przed przebudową zatwierdź własne zmiany w Git.

```powershell
$editor = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$project = (Resolve-Path .\Frontier.uproject).Path
& $editor $project -run=pythonscript "-script=$PWD\Tools\MediaImport.py" -unattended -nullrhi -NoSound -NoP4
& $editor $project -run=pythonscript "-script=$PWD\Tools\BakeMap.py" -unattended -nullrhi -NoSound -NoP4 -FrontierRebuild
& $editor $project -run=pythonscript "-script=$PWD\Tools\VerifyMap.py" -unattended -nullrhi -NoSound -NoP4
```

Przeliczenie osi z Unity na UE to (z, x, y) × 100 cm. Dla skal podstawowych brył o boku lub średnicy 1 m stosujemy kolejność (głębokość, szerokość, wysokość). Obiekty hull pozostają niewidoczne i blokują ruch. Mapę zapisujemy w Content/Maps, dźwięki, tekstury i materiały w Content/Frontier, a dane źródłowe w Content/FrontierData. Foldery Saved, Intermediate i Binaries są lokalne i pomijane przez Git.
