# Frontier • Arsenał 3D

Otwórz **Uzbrojenie → Katalog 3D**. Górny rząd zmienia rodzaj broni, strzałki zmieniają model, a dolny rząd pokazuje sześć wersji tego samego projektu. W ekwipunku można też otworzyć widok konkretnej posiadanej sztuki z jej faktycznym malowaniem, ulepszeniami i rzadkością. Podgląd nie wydaje przedmiotów ani nie zapisuje zmian w karierze.

![Harrier w grze na Windows](Arsenal-3D.png)

Przeciągnij, żeby obrócić model w dwóch osiach. Użyj kółka myszy lub przycisków − i +, aby zmienić przybliżenie w zakresie 75–300%. Przycisk **Obrót 360°** przełącza między obrotem a przesuwaniem. Q i E obracają o 30°, R przywraca kadr, a Page Up i Page Down zmieniają egzemplarz.

## 89 projektów

| Rodzaj | Klasa | Liczba | Nowe modele |
|---|---|---:|---|
| Pistolet maszynowy | Medyk | 12 | Pacer, Crux, Slipstream, Nettle |
| Karabin szturmowy | Szturmowiec | 14 | Harrier, Kestrel, Axiom, Tempest |
| Karabin snajperski | Zwiadowca | 10 | Sextant, Parallax, Zenith, Perihelion |
| Broń ciężka | Tytan | 8 | Bulwark, Colossus, Torque, Maelstrom |
| Laser | Technik | 9 | Shard, Lattice, Zenon, Daybreak |
| Strzelba | Rezerwa | 7 | Breach, Tremor, Rift, Thunderhead |
| Pistolet | Rezerwa | 13 | Wisp, Oriole, Talon, Vigil |
| Wyrzutnia | Rezerwa | 7 | Spire, Meteor, Coma, Cataclysm |
| Plazma | Rezerwa | 9 | Vortex, Arcus, Corona, Quasar |

Każdy z dziewięciu rodzajów dostał cztery nowe projekty. 53 modele mają przypisaną klasę, z czego 20 to nowe pozycje. 36 projektów czeka na klasy obsługujące cztery pozostałe rodzaje. Są dostępne w katalogu i w eksporcie. Losowanie wykorzystuje dotychczasowe zasady poziomu i rzadkości. Możliwość obejrzenia mitycznego wariantu nie oznacza, że w aktualnej kampanii można go już wylosować.

![Po jednym przykładzie z dziewięciu rodzin](Arsenal-Showcase.png)

## Geometria i wygląd

Siedem plansz referencyjnych posłużyło do wyboru sylwetek i wzorów wykończenia. To autorskie modele modułowe. Niewidoczne boki, tył, spód i przekroje zaprojektowano na potrzeby gry. Wspólne części obejmują korpusy, chwyty i mocowania. Zmieniają się kolby, osłony, optyka, zakończenia luf i zasilanie. Oznaczenie na korpusie ma od jednego do sześciu pasków odpowiadających stopniom od zwykłego do mitycznego. Malowanie nie zmienia rzadkości.

Silnik buduje siatki w trakcie gry za pomocą kodu w `Source/Frontier/FrontierArms.h`. `FrontierArsenal.h` łączy identyfikatory kampanii ze wzorami. Zmiana broni korzysta z istniejących zapisów. `FrontierRigGear.cpp` umieszcza bryłę, zasilanie i rotor na niezależnych osiach animacji. W grze działa materiał powierzchniowy UE. Eksport GLB używa kolorów wierzchołków i materiału metalicznego, więc oświetlenie i stopień zużycia powierzchni mogą się różnić. Model wyświetlany na telefonie w trakcie walki pomija drobne elementy i zmniejsza podziały okrągłych części. Wydajność na telefonie wymaga osobnego pomiaru.

## Eksport i sprawdzenie

W zestawie lokalnym otwórz `MaterialyUE/Armory/Frontier.html` bez serwera. Dostępne są filtry, obrót, przybliżenie i pobranie GLB. Folder `Models` zawiera podfoldery typu i rzadkości, np. `Rifle/Epic/Harrier.glb`. Katalog obejmuje 534 warianty. W szczegółowych modelach jest od 2720 do 16 700 trójkątów.

Aby odtworzyć pliki w `Saved/Armory`, uruchom w katalogu projektu PowerShell z MSVC, pakietem Windows SDK i Node.js 22 lub nowszym.

```powershell
.\Tools\ExportArms.ps1 -AllGrades
```

Skrypt kontroluje kierunek trójkątów, współrzędne, normalne, rozmiary i spójność plików z galerią. Sprawdza też, czy obwiednie części nie są rozłączone w 2136 konfiguracjach. Obwiednie nie wykrywają wszystkich możliwych błędów styku. Bez parametru skrypt eksportuje po jednym wybranym wykończeniu dla każdego modelu.

Wersję Windows Development sprawdzają poniższe polecenia. Testy używają odrębnych danych w `Saved/WindowsQA`.

```powershell
.\Tools\CheckWindows.ps1 -Armory
.\Tools\CheckWindows.ps1 -Armory -DX11
.\Tools\CheckWindows.ps1
.\Tools\CheckWindows.ps1 -DX11
.\Tools\CheckWindows.ps1 -FieldArms -DX11
.\Tools\CheckWindows.ps1 -Route -Maps 1,16
```
