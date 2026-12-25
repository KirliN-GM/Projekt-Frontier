# Project Frontier · ratunek i desant

25 grudnia 2026 · Unreal Engine 5.9 · Windows Development · kampania 1–15. Wersja wyjściowa `15033ab`. Mapa 16 jest wycofana. Ten etap nie zmienia instalatora Androida.

## Jak sprawdzić zmiany w grze

1. W trybie AUTO wyceluj w beczkę lub pojemnik. Przytrzymaj **OGIEŃ** albo spację. Ręczny strzał ma wtedy pierwszeństwo. Zwolnienie przywraca pomoc w wyborze przeciwnika. Gra nie wybiera beczek do samoczynnego ostrzału. Bezpieczna osłona zatrzymuje pocisk. Kolor oznaczenia celu i stan obiektu pomagają rozpoznać, kiedy można go rozbić.
2. Przeskocz niską osłonę i spróbuj pokonać ścianę na zboczu Stratos. Zasięg ruchu w pionie pozostał równy 3 m. Za rozróżnienie między gruntem, przeszkodą i stałą konstrukcją odpowiada [klasyfikacja kolizji](Traversal-25.md). Większość starych brył ma tylko wymiary, obrót i znacznik gruntu. Nieznane konstrukcje domyślnie blokują skok.
3. Po ewakuacji sprawdź raport ze skrzyni. Każdy z dwóch rodzajów apteczki ma osobne losowanie. Startowa kariera i stare zapisy mają puste kieszenie do pierwszej wygranej z odpowiednim łupem. Zapas jest wspólny dla klas w ramach kariery. Nie wymaga ręcznego przypisywania.
4. Po otrzymaniu obrażeń dotknij lub kliknij wybrany slot na dole pośrodku ekranu. Na klawiaturze służą do tego **7**, **8** i **9**. Każde naciśnięcie zużywa jedną sztukę. Leczenie nie przekracza maksymalnego HP i nie odnawia pancerza. Pełne HP, zgon, pauza, trening i pusty slot blokują użycie. Nieudany zapis cofa zużycie.
5. Obejrzyj cały lot Kestrela 07 bez pomijania. Silniki, skrzydła, usterzenie, podwozie i oświetlona rampa pracują kolejno przy podejściu, wysiadaniu, powrocie i starcie. Na Stratos test rejestrował 6,24 s lądowania i desantu oraz 8,84 s odbioru i odlotu.
6. Przy śmiertelnym trafieniu kamera odsłania upadek i upuszczenie broni. Ponowienie przywraca sterowanie, kamerę i ekwipunek. [Opis fizyki upadku](Death-25.md) zawiera szczegóły symulacji graczy i uproszczonego odrzutu przeciwników.

## Zaopatrzenie

| Rodzaj | Szansa | Liczba sztuk | Leczenie jednej sztuki | Sloty |
|---|---:|---:|---:|---|
| Mała | 80% | 3–5 | 50% maks. HP | 1 i 2, uzupełniane od mniej pełnego |
| Duża | 40% | 1–2 | 80% maks. HP | 3 |

Z niezależnych losowań wynika 48% na same małe, 8% na same duże, 32% na oba rodzaje i 12% na brak apteczek. Pozostałe nagrody nadal obowiązują. W długiej serii jedna skrzynia daje średnio 3,2 małej i 0,6 dużej, co odpowiada 208% maksymalnego HP przed stratą nadmiarowego leczenia.

Test reguły w C++ objął wszystkie 10 000 par progów i milion losowań. Małe wypadły 800 628 razy, duże 400 850 razy, a oba rodzaje razem 320 710 razy. Wyniki mierzą regułę nagrody. Nie wykonano miliona pełnych misji.

## Próby w grze na Windows

W każdym wierszu sprawdzono w silniku kolizje kapsuły i trafienia obiektów. Test zniszczeń wykonuje śledzenie powierzchni z kilku kierunków, sprawdza poprawny cel i odejmuje HP, a następnie kontroluje widoczność oraz wyłączenie kolizji po zniszczeniu. Na każdej mapie są oba typy beczek, skrzynie, moduły i barykady. To test dostępności powierzchni, nie gwarancja strzału z dowolnej pozycji.

Niezależnie bot przeszedł każdą misję bez leczenia z paska. W każdej próbie sterował jedną klasą i mógł wracać do punktu kontrolnego. Kolumna „Pomosty” opisuje kontrolę geometrii górnych przejść. Bot nie odwiedził wszystkich pięter w trakcie misji.

| Mapa | Blokady | Osłony | Pomosty | Zniszczone | Klasa | Cele | Zgony |
|---|---:|---:|---:|---:|---|---:|---:|
| 1 · Statek | 94 | 1 | 0 | 22 | Zwiadowca | 2 | 2 |
| 2 · Khepri | 120 | 3 | 0 | 15 | Szturmowiec | 1 | 2 |
| 3 · Nereida | 142 | 8 | 0 | 37 | Medyk | 1 | 4 |
| 4 · Stratos | 87 | 5 | 0 | 20 | Technik | 2 | 3 |
| 5 · Eden | 87 | 5 | 0 | 18 | Tytan | 3 | 4 |
| 6 · Borealis | 143 | 6 | 0 | 24 | Taran | 4 | 3 |
| 7 · Vulcan | 148 | 7 | 0 | 29 | Zwiadowca | 5 | 4 |
| 8 · Helix | 153 | 9 | 0 | 33 | Szturmowiec | 6 | 5 |
| 9 · Lumen | 145 | 10 | 0 | 37 | Medyk | 7 | 8 |
| 10 · Nexus | 191 | 10 | 0 | 41 | Technik | 8 | 5 |
| 11 · Rusthaven | 340 | 11 | 0 | 48 | Tytan | 9 | 6 |
| 12 · Helios | 450 | 11 | 10 | 48 | Taran | 10 | 6 |
| 13 · Ferrum | 312 | 11 | 3 | 47 | Zwiadowca | 11 | 8 |
| 14 · Night Arcade | 113 | 11 | 5 | 48 | Szturmowiec | 12 | 5 |
| 15 · Stacja Polarna | 86 | 11 | 4 | 48 | Medyk | 13 | 12 |
| **15 ukończonych** | **2611** | **119** | **22** | **515** | **6 klas** | **94** | **77** |

Kontrola wspomagania celowania przeszła na 15 mapach. Próby dwoma palcami w symulacji wejścia na mapach 1 i 15 obejmowały równoczesny ogień i leczenie. Zestaw 75 testów danych i narzędzi przeszedł bez pominięć. Obejrzano kadry interfejsu oraz zarejestrowano po cztery ujęcia upadku dla sześciu klas na Helix i osiem klatek transportu na Stratos. Te kontrole dotyczą wersji Windows i podglądu mobilnego. Wydajność, dotyk i układ na fizycznym telefonie wymagają oddzielnego pomiaru.

## Porównanie klas

Na obu mapach każda klasa miała jedną parę przejść z ustalonym przebiegiem pogody. Bot w wariancie leczenia mógł zużyć cztery małe apteczki i jedną dużą, korzystając z zapasu zebranego ze skrzyń w odrębnym profilu. Uruchamiał leczenie po przekroczeniu progów HP. W standardowej grze użycie jest ręczne. Liczby w tabeli oznaczają zgony.

| Klasa | Stratos bez | Stratos z | Stacja Polarna bez | Stacja Polarna z |
|---|---:|---:|---:|---:|
| Zwiadowca | 3 | 1 | 8 | 6 |
| Szturmowiec | 3 | 0 | 7 | 4 |
| Medyk | 3 | 1 | 11 | 6 |
| Technik | 3 | 0 | 6 | 4 |
| Tytan | 3 | 1 | 7 | 5 |
| Taran | 2 | 0 | 7 | 4 |
| **Razem** | **17** | **3** | **46** | **29** |

W 24 przejściach liczba zgonów spadła z 63 do 32. Największą różnicę widać na Stratos. Na Stacji Polarnej każda klasa z leczeniem nadal ginęła od czterech do sześciu razy. We wszystkich wariantach z leczeniem bot wykorzystał pełny przydział. Próba nie mierzy długoterminowej podaży apteczek i nie dowodzi równej trudności klas. Kilka zgonów potrafi całkowicie zmienić dalszą trasę. Szczególnej uwagi wymagają długie powroty z punktu kontrolnego oraz przeżywalność Medyka na Stacji Polarnej. Nie zmieniono bazowych statystyk klas.

## Jak odtworzyć próby

W PowerShell w katalogu FrontierUE, z gotowym pakietem Windows Development, uruchom poniższe polecenia. Każdy wariant korzysta z osobnego katalogu testowego.

```powershell
$qa = Join-Path $PWD 'Saved\WindowsQA\Rescue'
& .\Tools\CheckRescue.ps1 -Map 8 -Output $qa
& .\Tools\CheckRescue.ps1 -Map 4 -Roles 5 -Transport -Output $qa
foreach ($map in 1..15) {
    & .\Tools\CheckRescue.ps1 -Map $map -Roles (($map-1)%6) -Audit -Output $qa
}
& .\Tools\CheckWindows.ps1 -Output "$qa\Routes" -DX11 -MobilePreview -Route -Maps (1..15)
foreach ($pilot in 0..5) {
    foreach ($use in 0,1) {
        & .\Tools\CheckWindows.ps1 -Output "$qa\Trial-$pilot-$use" -DX11 -MobilePreview -Route -Maps 4,15 -ForcePilot $pilot -KitTrial $use
    }
}
```

Dalsze prace i warunki powodzenia opisuje [plan przygotowania kooperacji](Przed-multiplayerem.md).
