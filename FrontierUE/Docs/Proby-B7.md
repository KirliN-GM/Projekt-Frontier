# B7 · weryfikacja w świecie gry

W kampanii UE 5.9 Development wykonano pełne trasy z ruchem, przeszkodami, zadaniami, rzeczywistym zegarem broni, walką i ewakuacją. Bot steruje własną postacią poleceniami symulacji. Dotyk sprawdzono w [osobnym teście interfejsu](Dotyk-B7.md). Dane o prawdopodobieństwie z [modelu starć](B7-Balance.md) nie są wynikiem pomiarów graczy.

## Próba po zmianie Medyka

Jedna pełna trasa na mapę, z automatycznym celowaniem i wyposażeniem na odizolowanej karierze. Na poziomie 1 postać nosi broń i dwa elementy pancerza, na poziomie 15 broń, sześć elementów pancerza, dwa moduły i rozwinięte talenty. Zapas testowy na każdej trasie to cztery małe i jedna duża apteczka. Nie przenosimy łupów między trasami. Czas od wejścia na arenę do zakończenia trasy obejmuje m.in. ewentualne odrodzenia i ewakuację. Liczba sekund wynika z liczby kroków przy 30 Hz.

| Mapa | Klasa | Poziom | Broń | Zgony | Na arenie | Małe | Duże | Trasa [s] | Od areny [s] |
|---:|---|---:|---|---:|---:|---:|---:|---:|---:|
| 1 | Zwiadowca | 1 | Horizon | 0 | 0 | 4 | 1 | 224.2 | 79.4 |
| 2 | Szturmowiec | 1 | Vektor | 0 | 0 | 4 | 0 | 126 | 82.4 |
| 3 | Medyk | 1 | Mica | 1 | 1 | 4 | 1 | 200.3 | 98.3 |
| 4 | Technik | 1 | Spectra | 0 | 0 | 4 | 1 | 171.5 | 109.4 |
| 5 | Tytan | 1 | Cyclone | 1 | 1 | 4 | 1 | 183.1 | 107.7 |
| 6 | Taran | 1 | Breach | 0 | 0 | 4 | 1 | 208 | 107.2 |
| 7 | Zwiadowca | 1 | Horizon | 2 | 2 | 4 | 1 | 196.3 | 105.2 |
| 8 | Szturmowiec | 15 | Strix | 0 | 0 | 4 | 0 | 186.2 | 77.1 |
| 9 | Medyk | 15 | Volt | 0 | 0 | 4 | 1 | 228.8 | 103.3 |
| 10 | Technik | 15 | Prism | 0 | 0 | 4 | 0 | 271.2 | 103.5 |
| 11 | Tytan | 15 | Rampart | 0 | 0 | 4 | 1 | 247.7 | 98.3 |
| 12 | Taran | 15 | Rook | 0 | 0 | 4 | 1 | 234.2 | 92.7 |
| 13 | Zwiadowca | 15 | Polaris | 0 | 0 | 4 | 1 | 199.8 | 78.6 |
| 14 | Szturmowiec | 15 | Strix | 0 | 0 | 4 | 1 | 231.1 | 100.8 |
| 15 | Medyk | 15 | Volt | 2 | 2 | 4 | 1 | 256.2 | 127.6 |

Ukończono 15 tras. Wszystkie 6 zgonów nastąpiło na arenie. Zużyto 60 małych i 12 dużych apteczek. Na 12 trasach wyczerpano cały zapas. Nie wystarczy to do określenia rozkładu trudności danej mapy. Przy pierwszej serii bot na mapie 2 utknął, strzelając w przeszkodę. Po zmianie nawigacji testowej ponowił i ukończył trasę. Zmiana dotyczy wyłącznie sterownika prób.

W próbach porównawczych Medyk przed i po zmianie miał po kolei na mapach 3, 9 i 15 odpowiednio 2 → 1, 1 → 0 i 3 → 2 zgony. Na mapach 3, 5, 9 i 15 po zmianie jego bilans to 1, 0, 0 i 2, a Tytana 1, 1, 0 i 2. Ta mała próba nie rozstrzyga przewagi na każdej mapie. Bot nie uruchamia szarży Tytana podczas nawigacji, korzysta z podpowiedzi konsol i zna cele. Porównanie klas wymaga także testów z ręcznie sterowanym Tytanem. Na mapie 15 w pojedynczych próbach wszystkich klas było 1, 1, 2, 0, 2 i 0 zgonów w kolejności z tabeli. Pozostałe klasy sprawdzono przed zmianą leczenia własnego Medyka. Ta zmiana nie wpływa na ich grę solo.

## HUD i modele

W kontrolowanym scenariuszu kampanii cel 43 utrzymał 472,8 HP przy 54,7 pancerza, a po przebiciu osłony miał 288,4 HP i 0 pancerza. Gdy zaczyna się walka z bossem, jego pasek przejmuje pierwszeństwo. Testowy boss 29 miał 11 285 HP i 3223 pancerza. W bliskim ujęciu UE odczytał 84 514 i 125 038 trójkątów. W osobnym prototypie kooperacji Windows C9 z dwoma procesami na jednym komputerze test fal na mapie 4 potwierdził 756,7 HP i stałą redukcję obrażeń 14%. W C9 nie ubywa ona od trafień. Nie jest to jeszcze pełna kampania przez sieć.

## Powtórzenie testu

W katalogu FrontierUE, po przygotowaniu wersji Windows Development, uruchom w PowerShell. Dla każdej nowej serii wybierz oddzielny katalog wynikowy. Parametr ForcePilot od 0 do 5 umożliwia powtórzenie wybranej mapy dla konkretnej klasy.

```powershell
& .\Tools\CheckWindows.ps1 -MobilePreview -Route -KitTrial 1 -Maps (1..15) -Output .\Saved\WindowsQA\RoutesB7
& .\Tools\CheckAuthority.ps1 -Mode Combat -Maps 1,4,15 -Pilots 2 -Seats 3 -Output .\Saved\WindowsQA\MedicB7
& .\Tools\CheckLink.ps1 -Maps 4 -Party 2 -Listen -Render -Combat
```
