# Frontier UE • Etap 7

23 grudnia 2026 • Unreal Engine 5.9 • Windows

## Jak zagrać

Otwórz `Frontier.cmd`. Wybierz klasę, przejdź do **Mapy → Odprawa**, wróć do wyboru misji i uruchom **Graj**. Łączność radiowa jest tekstowa. Odprawy i rozmowy mają wariant polski i angielski. Podczas gry naciśnij **V**, aby przechodzić między widokiem z góry, zza ramienia i z oczu.

Na początku misji prom Kestrel 07 ląduje, opuszcza rampę, a wybrana postać z bronią schodzi na płytę. Po ukończeniu misji dotrzyj do punktu ewakuacji. Prom wróci, postać wejdzie na pokład, rampa zamknie się i statek wystartuje. Obie sceny można pominąć przyciskiem **Pomiń** lub klawiszem **Enter**. Przy wznowieniu walki z bossem nie trzeba powtarzać desantu.

![Zwiadowca opuszcza prom w Czerwonym Arsenale](Kestrel-Zejscie.png)

[Powrót na pokład](Kestrel-Powrot.png) · [Odlot](Kestrel-Odlot.png) · [Odprawa](Odprawa.png) · [Zestawy klasy](Buildy.png)

Geometria promu, podwozia, rampy, siłowników i doku pochodzi z projektu Unity. Ruch odtwarza kod UE w czasie rzeczywistym. Wszystkie 16 misji korzysta ze wspólnej scenografii doku z oświetleniem zależnym od misji. Po zakończeniu desantu kamera przechodzi na właściwą mapę. Desant trwa 6,24 s, odbiór i odlot 8,84 s.

## Postać i wyposażenie

**Profil → Buildy** i **Ekwipunek → Buildy** prowadzą do trzech miejsc A, B i C dla każdej z pięciu klas. W hangarze porównasz i zmienisz broń główną, broń II, pancerz, moduły oraz rozkład talentów. Warsztat chroni zapisane egzemplarze przed zużyciem. W misji dostępny jest podgląd. [Instrukcja i obsługa starszych karier](Buildy.md)

Wersja zapisu kariery wzrosła do 3. Jeżeli dopiero zamierzasz przenieść postać z Unity, wykonaj import przed pierwszym zapisem kariery. Istniejące zapisy UE w wersji 1 i 2 są odczytywane przy wczytaniu.

Nowe materiały UE różnicują połysk i zużycie płyt oraz broni. Drugi kanał współrzędnych na broni zachowuje oryginalny układ tekstur. Obniżono broń Tytana w widoku z oczu. W bliższych kamerach przyciski stają się bardziej przezroczyste, dopóki gracz ich nie dotyka.

## Przeciwnicy i balans

Patrole na obszarach kolonii mogą przekazać ostatnią znaną pozycję gracza w tym samym sektorze w promieniu 11 m. Każdy strzelec sprawdza widoczność samodzielnie. Po trafieniu strzelcy mogą szukać osłony. Ograniczenia liczby jednoczesnych ataków rosną wraz z kampanią. Pierwsza misja na statku i Komendant zachowują własne reguły.

Broń startowa pięciu klas osiąga w długiej serii około 162,5–174,3 obrażeń na sekundę z uwzględnieniem przeładowań i wyborem mocniejszej broni Tytana. Medyk odzyskuje 3% maksymalnych HP na sekundę w polu leczenia. Technik zaczyna ze 125 HP. Limit sumy zdrowia i pancerza bossa solo rośnie od 12 700 do 35 800. Po śmierci na arenie wznowienie zachowuje uszkodzenia bossa w obrębie tej samej wyprawy. Opuszczenie misji kończy próbę.

### 1000 kampanii w modelu offline

Dla każdej klasy użyto 200 profili. Ukończono 16 000 map z ponowieniami. Odnotowano 6579 zgonów, z czego 3464 na arenach. Bez śmierci ukończono 69,53% map i 77 pełnych kampanii. Na ostatniej mapie 8,1% profili przeżyło bez zgonu. W tym modelu gracz porusza się po okręgu na ostatniej arenie, co wpływa na wynik.

Z 12 923 skrzyń 3150 zawierało nagrody bez sprzętu. Łącznie wypadło 13 895 przedmiotów. Tylko 37,29% pasowało do klasy, która odebrała łup. To ważne przy planowaniu tempa rozwoju jednej postaci.

[Założenia i porównanie zmian](Przezywalnosc.md) · [Wyniki 1000 profili](Kampanie.csv) · [Rozkład na mapy i klasy](Przezywalnosc.csv)

## Pomiary UE na PC

DX11, 1280 × 720, bez synchronizacji pionowej i dźwięku. Po rozgrzewce zebrano po 180 klatek na mapę i wariant w trakcie ruchu do przodu. Niższy czas klatki oznacza lepszy wynik. P95 to czas, w którym zmieściło się 95% klatek.

| Mapa | Mediana klatki przed → po, ms | P95 przed → po, ms | Mediana wątku gry, ms | Mediana GPU, ms | Mediana lokalnej pamięci GPU, MB |
| --- | --- | --- | --- | --- | --- |
| 1 | 3,83 → 3,86 | 4,58 → 4,69 | 2,15 → 2,08 | 3,83 → 3,83 | 319,8 → 319,9 |
| 12 | 4,31 → 4,17 | 5,27 → 5,07 | 2,36 → 2,29 | 4,33 → 4,15 | 381,5 → 382,3 |
| 16 | 4,49 → 4,11 | 6,18 → 5,07 | 2,47 → 2,26 | 4,47 → 4,04 | 309,6 → 309,2 |

Odległe patrole rzadziej przeliczają zachowania. Modele poza polem widzenia pomijają część obliczeń animacji i przesyłania geometrii. Zasięg obrażeń i ostrzeżenia pozostają aktywne. Odczyty pamięci GPU są zbliżone. Próbki są krótkie, obciążenie komputera między pomiarami mogło się różnić. Pomiar końcowy wykonano przed kosmetyczną zmianą przezroczystości przycisków. Wydajność podczas całej misji i na Androidzie wymaga osobnego sprawdzenia.

[Wyniki profilera z czasami wątków, GPU, liczbą wywołań rysowania i pamięcią](Wydajnosc-UE.csv)

## Jak sprawdzono 16 misji w silniku

[Wyniki dla każdej mapy i przypisanej klasy](Testy-UE.csv) obejmują trzy niezależne próby. Numer mapy wyznacza klasę w stałej kolejności. Każda próba zaczyna się od nowej postaci testowej.

1. W krótkim teście klawisze sterowały ruchem, ogniem i mocą postaci.
2. W teście widoków UE renderował 12 ujęć na misję, w tym obie animacje promu, trzy kamery i bossa. Łącznie powstały 192 kadry. Test przechodził między zadaniami skrótami, podstawiał wynik łamigłówki i przyspieszał pokonanie bossa. Sprawdzał również pauzę oraz wznowienie. W raporcie pozostawiono wybrane kadry.
3. W teście walki użyto skrótów do areny. Od punktu kontrolnego automat celował, poruszał się i strzelał w silniku. Działały magazynki, przeładowanie, pancerz, obrażenia, śmierć i ponowne wejście do walki. Na końcu automat szedł do punktu ewakuacji. Zginął 78 razy i wrócił do walki 78 razy. Pokonał wszystkich 16 bossów. Najwięcej zgonów było na mapie 13, gdzie Medyk zginął dziewięć razy. Automat nie używa pełnego zestawu uników ani szarży Tytana.

Trzy próby dają potwierdzenie działania poszczególnych mechanik. Nadal potrzebne jest ręczne przejście tras bez skrótów, odsłuch oraz test na urządzeniu dotykowym. Wynik walk z podstawowym sprzętem nie jest bezpośrednio porównywalny ze średnią dla postaci rozwijanych przez 16 map w modelu offline.

### Odtwarzanie testów w PowerShell

Uruchom z katalogu projektu. Zamknij edytor gry przed kompilacją. Seria wizualna wymaga karty graficznej z DX11. Testy integracyjne używają kariery testowej. Wyniki i kadry trafiają do `Saved`.

```powershell
.\Tools\Build.ps1
.\Tools\CheckNative.ps1
.\Tools\CheckCampaign.ps1
.\Tools\CheckCampaign.ps1 -Combat
foreach ($map in 1..16) { .\Tools\CheckMenu.ps1 -Scene $map }
.\Tools\CheckMenu.ps1
.\Tools\CheckSticks.ps1 -Map MapOne
.\Tools\CheckSticks.ps1 -Map RedArsenal
foreach ($map in 1,12,16) { .\Tools\CheckMenu.ps1 -Scene $map -Measure -Sample After }
```

### Kontrola interfejsu

Po korekcie przezroczystości przycisków uruchomiono ponownie 15 testów automatycznych UE i próbę menu z 25 kadrami. Testy sterowania na statku i w Czerwonym Arsenale zarejestrowały po dziewięć ujęć. W bliskim widoku wciąż zdarzają się sytuacje, w których etykieta przycisku lub pasek radia częściowo zasłania przeciwnika przy krawędzi kadru.

[Nocny Pasaż zza ramienia](Nocny-Pasaz.png) · [Stacja Polarna z oczu Tytana](Stacja-Polarna.png)
