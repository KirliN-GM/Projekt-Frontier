# Project Frontier w Unreal Engine 5.9

W grze testowej możesz poruszać się Tytanem po mapie 16, Czerwonym Arsenale. Pełny projekt z modułem C++ znajduje się w `Frontier.uproject`. Wersja Unity z commita `58cdbd8` w sąsiednim katalogu `Project Frontier` pozostaje punktem odniesienia.

## Zagraj Tytanem bez Windows SDK

1. Na komputerze z przygotowanym podglądem kliknij dwukrotnie `Graj-Tytanem.cmd`. Gra otwiera się w oknie 1280 × 720. Skrypt wymaga UE 5.9 w folderze `%USERPROFILE%\Epic Games\UE_5.9`.
2. Poruszaj się klawiszami **WASD**. **Q** i **E** obracają postać razem z kamerą. **F** wykonuje skok. **Alt+F4** zamyka okno.
3. Przy pierwszym uruchomieniu po pobraniu repozytorium lub po zmianach w zasobach uruchom w PowerShell w katalogu FrontierUE `./Tools/Preview.ps1 -Play`. Flaga `-PrepareOnly` przygotowuje podgląd bez uruchamiania. W razie innej lokalizacji UE dodaj `-UnrealRoot` ze ścieżką instalacji.

![Tytan w Czerwonym Arsenale w działającym Unreal Engine](Docs/Arsenal-Tytan.png)

Ten podgląd działa przez Blueprinty na PC. Tytan ma roboczy pancerz, animowany krok i model broni. Kamera obraca się z postacią i unosi się wraz z nią podczas skoku. Brak tu walki, wyboru klasy, celów misji, nagród i sterowania dotykowego. Pięć kładek na wysokości 4,5 m łączy dwa poziomy mapy. Nocne światło jest zapisane w teksturze obejmującej 380 źródeł i 1181 cieni.

Do pracy w edytorze uruchom `./Tools/Preview.ps1` bez parametrów. Wybierz **Play**. Aby obejrzeć miejsce startu przed grą, znajdź `Frontier_Landing` w panelu Outliner i po zaznaczeniu naciśnij **F** w widoku sceny. Podgląd w `Saved/Preview/ArsenalPreview.uproject` można odtworzyć. Zmiany w tym folderze znikną podczas odświeżenia zasobów.

## Projekt gry z C++

Na tym etapie pełna kompilacja i rozgrywka C++ wymagają jeszcze sprawdzenia. Potrzebne są UE 5.9, Visual Studio z MSVC x64 i Windows SDK 10.0.22621.0 lub nowszy. Zainstalowana wersja UE wskazuje 10.0.26100.0 jako preferowaną. W Visual Studio Installer wybierz Modyfikuj, następnie Pojedyncze składniki i Windows 11 SDK (10.0.26100.0).

1. Uruchom `./Tools/Build.ps1` w katalogu FrontierUE. Dziennik kompilacji znajduje się w `Saved/FrontierBuild.log`.
2. Po udanej kompilacji otwórz `Frontier.uproject`. W testach automatyzacji UE uruchom `Frontier.Data.CampaignAndArsenal`.
3. Otwórz RedArsenal i wybierz Play. Na starcie użyj klawiszy 1–5, aby wybrać klasę. Domyślną klasą jest Tytan.

| Działanie | Sterowanie w prototypie |
|---|---|
| Ruch i obrót postaci z kamerą | WASD i Q/E |
| Ogień do przodu | Spacja lub lewy przycisk myszy |
| Skok i unik | F i lewy Shift |
| Aktywacja celu | Podejdź do znacznika na właściwym piętrze. Przy celu czasowym pozostań w zasięgu. |
| Ponowienie po śmierci albo po ewakuacji | R |
| Test areny w wersji deweloperskiej | F9 pomija zadania i przenosi do Komendanta |
| Dotyk | Lewa strefa odpowiada za ruch, prawa za obrót i ogień. W prawym górnym rogu można zamienić strony. |

Kod prototypu obsługuje pięć zestawów startowych, amunicję, przeładowanie, 14 kolejnych punktów misji, bramę, punkt kontrolny, walkę z Komendantem i jednorazowe losowanie skrzynki przy ewakuacji. HUD nie pokazuje pasków życia. Model areny zakłada płaski teren. Reakcja bossa na celowanie i uproszczone trafienia wymagają porównania z Unity. Poziom 16 korzysta z podstawowych statystyk klas, więc przed oceną trudności trzeba jeszcze przenieść progresję i wyposażenie.

Nie ukończono geometrii map 1–15, patroli i pełnego AI, zdolności klas, docelowych animacji szkieletowych, otwierania skrótu serwisowego, zapisu profilu i przedmiotów, menu, bazy, sieci ani kompilacji na Androida. Losowanie skrzynki w tym etapie pokazuje wynik w pamięci. Nie przyznaje przedmiotów w zapisie gracza.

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
