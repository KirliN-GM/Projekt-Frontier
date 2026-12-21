# Project Frontier w Unreal Engine 5.9

Pierwszy etap migracji obejmuje dane kampanii i prototyp rozgrywki na mapie 16. Projekt gry to `Frontier.uproject` w tym katalogu. Punktem odniesienia pozostaje wersja Unity z commita `58cdbd8` w sąsiednim katalogu `Project Frontier`. Do przeglądania mapy nie potrzeba Unity ani osobnej kopii repozytorium.

## Podgląd bez SDK

W PowerShell w katalogu FrontierUE uruchom `./Tools/Preview.ps1`. Skrypt tworzy podgląd w `Saved/Preview/ArsenalPreview.uproject` i otwiera go w edytorze. Przy innej lokalizacji edytora dodaj parametr `-UnrealRoot` ze ścieżką do folderu UE_5.9. Podgląd jest tymczasowy. Nie zapisuj w nim docelowych zmian.

- Otwiera się poziom `/Game/Maps/RedArsenal`. W panelu Outliner wyszukaj `Frontier_Landing`, zaznacz punkt i naciśnij **F** w widoku sceny, aby przejść do startu.
- W trybie Play podgląd używa standardowego GameModeBase. Służy do oglądania przestrzeni. Sterowanie Frontier, walka, zadania i nagrody wymagają skompilowania projektu gry.
- Poziom ma 12 sektorów i 5 kładek na wysokości 4,5 m. Siatki są grupowane według sektora, materiału i rodzaju kolizji. Oświetlenie, geometria mebli i wygląd postaci są wstępne.

## Projekt gry z C++

Potrzebne są UE 5.9, Visual Studio z MSVC x64 i Windows SDK 10.0.22621.0 lub nowszy. Zainstalowana wersja UE wskazuje 10.0.26100.0 jako preferowaną. W Visual Studio Installer wybierz Modyfikuj, następnie Pojedyncze składniki i Windows 11 SDK (10.0.26100.0).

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

Nie ukończono geometrii map 1–15, patroli i pełnego AI, zdolności klas, modeli i animacji, otwierania skrótu serwisowego, zapisu profilu i przedmiotów, menu, bazy, sieci ani kompilacji na Androida. Losowanie skrzynki w tym etapie pokazuje wynik w pamięci. Nie przyznaje przedmiotów w zapisie gracza.

## Odtwarzanie i testy

- `./Tools/Check.ps1` porównuje dane z Unity, uruchamia testy Node i kompiluje samodzielny test ataków bossa przez MSVC w C++17 i C++20. Potem otwiera podgląd w procesie UnrealEditor-Cmd i sprawdza każdą instancję, kolizje i PlayerStart. Ten test nie kompiluje modułu Frontier. Potrzebuje Node, MSVC i UE.
- `node Tools/MigrateData.cjs` eksportuje do Campaign.json dane 16 map, 154 sektorów, 5 klas, 53 definicji broni, 124 modułów, 63 przedmiotów użytkowych i 26 gatunków. Nie wszystkie bronie występują w aktualnej puli grywalnej. Dane obejmują 142 wpisy ataków oraz reguły nagród.
- `node Tools/Arsenal.cjs` tworzy Arsenal.json z opisem poziomu i sprawdza drogi przejścia. Po zmianie geometrii trzeba ponownie zbudować mapę.
- `node Tools/MediaInventory.cjs` buduje Media.json z identyfikatorami, ścieżkami i sumami kontrolnymi. Dodanie `--check` do każdego z tych trzech poleceń sprawdza zgodność bez zapisu.
- Po kompilacji modułu import można powtórzyć poleceniami poniżej z poziomu FrontierUE. Przy zmianie katalogu instalacji popraw pierwszą linię. Przebudowa nadpisuje wygenerowaną mapę, także ręczne zmiany w jej obrębie. Przed przebudową zatwierdź własne zmiany w Git.

```powershell
$editor = "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$project = (Resolve-Path .\Frontier.uproject).Path
& $editor $project -run=pythonscript "-script=$PWD\Tools\MediaImport.py" -unattended -nullrhi -NoSound -NoP4
& $editor $project -run=pythonscript "-script=$PWD\Tools\BakeMap.py" -unattended -nullrhi -NoSound -NoP4 -FrontierRebuild
& $editor $project -run=pythonscript "-script=$PWD\Tools\VerifyMap.py" -unattended -nullrhi -NoSound -NoP4
```

Przeliczenie osi z Unity na UE to (z, x, y) × 100 cm. Dla skal podstawowych brył o boku lub średnicy 1 m stosujemy kolejność (głębokość, szerokość, wysokość). Obiekty hull pozostają niewidoczne i blokują ruch. Mapę zapisujemy w Content/Maps, dźwięki, tekstury i materiały w Content/Frontier, a dane źródłowe w Content/FrontierData. Foldery Saved, Intermediate i Binaries są lokalne i pomijane przez Git.
