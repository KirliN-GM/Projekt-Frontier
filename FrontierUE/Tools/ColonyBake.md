# Mapy 2–15 w FrontierUE

Gra ładuje mapę z menu misji. Wspólny poziom `RedArsenal.umap` udostępnia oświetlenie i świat gry. Po wybraniu mapy 2–15 `FFrontierColony::Build` ukrywa statyczne grupy arsenału, wyłącza ich kolizje i buduje wybraną trasę w pamięci. Na trasę nakłada osłony, oznaczenia i obiekty charakterystyczne dla danego miejsca. Misję 16 wycofano z kampanii. Dawna geometria jest widoczna po otwarciu sceny w edytorze i służy do testów regresji. Aby zobaczyć przebudowane mapy, naciśnij **Play** i wybierz misję.

Do działania gry wystarczą moduł C++ z wtyczką `ProceduralMeshComponent`, materiały projektu oraz pliki z `Content/FrontierData`. Podczas gry Unity, źródła C# i .NET są zbędne. Pakiety `Colony02.bin`–`Colony15.bin` przechowują po jednej mapie, a `ColonyRoutes.bin` zawiera osie tras, wysokości, punkty zadań i stanowiska przeciwników dla map 2–16. Folder `FrontierData` jest dołączany do pakietu UE jako UFS.

## Sprawdzenie danych bez uruchamiania silnika

W katalogu `FrontierUE`, w PowerShell z Node 22.2 lub nowszym, uruchom kolejno

```powershell
node --test Tools/Colony.test.cjs Tools/FrontierTerrain.test.cjs
node Tools/ColonyRender.cjs
```

Pierwsze polecenie sprawdza pakiety binarne, przejścia po siatce co 25 cm z promieniem 52 cm, orientację podłoża co 50 cm, wysokości, zamknięcie areny bossa i dostępność punktów misji. Test mapy 16 porównuje punkty z istniejącym planem `Arsenal.json`.

Drugie polecenie zapisuje `Saved/ColonySurvey.png`. Każda para sąsiednich kadrów przedstawia jedną mapę. Numery w lewym górnym rogu odpowiadają numerom misji. Podgląd CPU odczytuje dokładnie te trójkąty i barwy, które ładuje gra. Używa kamery pochylonej o 55°, 8 m za postacią i 14 m nad podłożem. Oświetlenie jest przybliżone. Ten test pozwala wykryć odwrócone ściany, niewidoczną podłogę i zasłonięcie kamery. Odbicia, animacje, materiały i wydajność wymagają osobnego sprawdzenia w UE.

## Aktualizacja po zmianie projektu źródłowego

Kompilator geometrii wymaga .NET SDK 8 lub nowszego, oryginalnego folderu `Assets/Campaign/Hangar` i istniejącego `Content/FrontierData/Arsenal.json`. Korzysta z lokalnych plików. Przy domyślnym układzie katalogów odczytuje kod z sąsiedniego projektu `../Project Frontier`. Zmienna `FrontierHangar` wskazuje źródło, gdy katalogi są rozdzielone.

```powershell
$env:FrontierHangar = 'C:\UNITY GRY\Project Frontier\Project Frontier\Assets\Campaign\Hangar'
$env:DOTNET_CLI_TELEMETRY_OPTOUT = '1'
$env:DOTNET_CLI_WORKLOAD_UPDATE_NOTIFY_DISABLE = '1'
$build = Join-Path (Get-Location) 'Saved\ColonyBuild'
dotnet build Tools\ColonyBake.csproj --artifacts-path $build -c Release --disable-build-servers
dotnet "$build\bin\ColonyBake\release\ColonyBake.dll" --check
```

Parametr `--check` odtwarza mapy w pamięci i zgłasza różnice względem plików gry. Parametr `--write` aktualizuje zmienione pliki `Colony*.bin` oraz tabelę typów terenu. Po aktualizacji powtórz `--check` i oba polecenia Node.

## Typy kolizji na mapach 1–15

`Tools/ColonyTerrain.cs` odczytuje nazwy brył i warstwy z Unity. Dla statku oraz mebli i skrzyń ze wspólną nazwą lista `approved` jawnie wskazuje dozwolone obiekty przez numer mapy i środek w centymetrach UE. Po przesunięciu takiego elementu zweryfikuj wpis w tej liście. Osierocone wpisy, niejednoznaczne środki i niedozwolona wysokość przerywają eksport.

W pakiecie FCO5 pozostaje warstwa podłoża. `Source/Frontier/FrontierTerrain.inl` zawiera wyjątki dla niskich przeszkód, pomostów z rampami, ich podpór oraz pokładów statku. Wymiary ograniczają dopuszczalną wysokość skoku. Sam rozmiar mebla nie nadaje mu uprawnienia do przeskoczenia. Nieopisane bryły poza podłożem pozostają stałe. Gra sprawdza sumę kontrolną części kolizyjnej każdego FCO5 przy wczytywaniu mapy. Błąd `FRONTIER_STALE_TERRAIN` oznacza, że trzeba dopasować eksport do danych i ponownie skompilować moduł gry.

Po zmianie samych oznaczeń można sprawdzić zgodność z bieżącym FCO5 i wygenerować wyłącznie tabelę C++ bez zapisu plików map.

```powershell
dotnet "$build\bin\ColonyBake\release\ColonyBake.dll" --write-terrain
dotnet "$build\bin\ColonyBake\release\ColonyBake.dll" --check-terrain
node --test Tools/FrontierTerrain.test.cjs
```

Po zmianach statku najpierw sprawdź zgodność `MapOne.json` z Unity poleceniem `node Tools/MapOne.cjs --check`. W przypadku rozdzielonych katalogów zmienna `FRONTIER_UNITY_ASSETS` wskazuje folder `Assets`. Po każdej zmianie tabeli skompiluj ponownie moduł gry.

## Co odtwarza kompilator

- `ColonyCapture.cs` i `ColonyMath.cs` obsługują lokalne generatory scenerii Unity w zwykłym procesie .NET. Proceduralne nieregularności korzystają z lokalnego przybliżenia szumu. Trasy, kolizje, spadki i cele pochodzą z danych kampanii.
- `ColonyGeometry.cs` przelicza osie świata, zapisuje kierunki ścian i odwzorowuje maski cienia w kolorach wierzchołków. Zachowuje dwustronne powierzchnie tam, gdzie wymagały tego źródłowe materiały.
- `ColonyLandmarks.cs` dodaje oznaczenia dojść, ślady, konsole i pola ewakuacji. `ColonyRoutes.cs` odczytuje opisy celów z `FieldJobs.cs` i ustawia stanowiska z uwzględnieniem kolizji.
- `FrontierColony.cpp` zakłada osobną kolizję ze zorientowanych brył, ładuje materiały, reguluje światła i mgłę, przesuwa tramwaje oraz ukrywa zasłaniające fragmenty górnych kondygnacji. Efekty cząsteczkowe i animacja materiałów Unity wymagają własnych odpowiedników w UE.
