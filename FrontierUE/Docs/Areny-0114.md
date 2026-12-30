# Areny PvP 0.1.14

Każda arena ma 30 × 50 m obszaru gry. Osie długą i krótką wyznaczają odpowiednio X i Y. Rozstawienie drużyn, cele i układ przeszkód zachowują symetrię po obrocie o 180°. Cztery podesty mają po dwie drabiny z żółtymi prowadnicami. Aby się wspiąć, trzeba wejść na oznaczony koniec i iść wzdłuż szczebli. Każdy punkt jest też dostępny po ziemi.

## Odmiany

Sześć planów zewnętrznych łączy się z pięcioma układami śluz, zmiennymi stanowiskami punktów bocznych i podestów. Każdy wynik ma odrębny rozkład ścian. Kolumny z pomiarami podają liczbę zajętych pól o wymiarach 2 × 2 m oraz liczbę krawędzi ścian stykających się z dostępną podłogą.

| Nr | Arena | Pogoda | Wysokość podestów | Pola ścian | Krawędzie |
|---:|---|---|---:|---:|---:|
| 1 | Dok Trzynasty | Deszcz | 185 cm | 60 | 142 |
| 2 | Wrota Junony | Deszcz | 197 cm | 58 | 130 |
| 3 | Suchy basen | Deszcz | 209 cm | 66 | 144 |
| 4 | Przesmyk | Deszcz | 221 cm | 68 | 156 |
| 5 | Złomowisko | Deszcz | 233 cm | 68 | 146 |
| 6 | Rafineria | Pył pustynny | 185 cm | 60 | 144 |
| 7 | Rdzawy szyb | Pył pustynny | 197 cm | 64 | 138 |
| 8 | Węzłownia | Pył pustynny | 209 cm | 56 | 120 |
| 9 | Dwie turbiny | Pył pustynny | 221 cm | 64 | 146 |
| 10 | Palenisko | Pył pustynny | 233 cm | 68 | 160 |
| 11 | Skład helu | Śnieżyca | 185 cm | 68 | 162 |
| 12 | Śluza zero | Śnieżyca | 197 cm | 64 | 144 |
| 13 | Biały rowek | Śnieżyca | 209 cm | 66 | 156 |
| 14 | Stacja szronu | Śnieżyca | 221 cm | 66 | 164 |
| 15 | Kriokomora | Śnieżyca | 233 cm | 66 | 156 |
| 16 | Dzielnica echa | Mgła | 185 cm | 62 | 154 |
| 17 | Stary targ | Mgła | 197 cm | 58 | 146 |
| 18 | Zaułek Hery | Mgła | 209 cm | 56 | 126 |
| 19 | Martwy sektor | Mgła | 221 cm | 64 | 156 |
| 20 | Plac buntu | Mgła | 233 cm | 68 | 170 |
| 21 | Kopalnia jonów | Popiół | 185 cm | 62 | 158 |
| 22 | Spalona ziemia | Popiół | 197 cm | 66 | 158 |
| 23 | Bramy pieca | Popiół | 209 cm | 66 | 154 |
| 24 | Kamieniołom | Popiół | 221 cm | 58 | 148 |
| 25 | Pogorzelisko | Popiół | 233 cm | 76 | 160 |
| 26 | Katedra fal | Burza jonowa | 185 cm | 52 | 134 |
| 27 | Linia burzy | Burza jonowa | 197 cm | 54 | 140 |
| 28 | Rdzeń orbitalny | Burza jonowa | 209 cm | 62 | 156 |
| 29 | Akcelerator | Burza jonowa | 221 cm | 62 | 162 |
| 30 | Ostatni bastion | Burza jonowa | 233 cm | 56 | 140 |

## Budowa i ruch

- `FrontierArenas.h` i `FrontierArenas.cpp` zawierają wspólny dla klientów i symulacji opis areny. Przesunięcie podłogi na 6000 cm oddziela arenę od poziomu bazowego. Identyfikatory 1–30 należą do osobnej listy PvP i nie modyfikują numeracji kampanii.
- Ściany mają 2,85–3,45 m wysokości. Ruch sprawdza każdą oś osobno w krokach do 19 cm. Tor strzału uwzględnia rzeczywistą wysokość brył. Planowanie trasy oblicza podczas wczytywania pierwszy krok do każdego celu. Tablica dla 375 pól zajmuje 281 250 bajtów. W trakcie ruchu bot odczytuje kolejne kroki z tabeli.
- `FrontierArenasView.inl` korzysta z powierzchni M_Voyage i M_StationWear oraz detali warsztatowych znanych z kampanii. Główna geometria zajmuje dwie sekcje materiałowe. Oświetlenie obrzeży korzysta z instancji, pogoda z jednej aktualizowanej siatki, a cztery beczki z osobnych komponentów wyłączanych przez maskę eksplozji.
- Kolory, wiatr, rodzaj opadu, prędkość ruchu i wielkość cząstek zależą od rejonu. Efekty pogodowe nie zmieniają balistyki. Główna scena przechowuje i przywraca ustawienia światła przy zmianie areny. Oznakowanie A/B/C wyznacza fizyczne punkty orientacyjne, a zasady rozgrywki i HUD wskazują aktywne cele.

## Weryfikacja

`Frontier.Data.Arenas` to test danych i generowania siatek w UE. Obejmuje unikatowość nazw i planów, symetrię, 1500 tras ze wszystkich pozycji do pięciu celów, 240 przejść po drabinach w obu kierunkach, 4470 prób przejścia i strzału przez ściany, granice aren, rozstawienie beczek, liczbę trójkątów, skończoność współrzędnych i ruch cząstek. Wiersz `FRONTIER_ARENA_QA` podaje liczniki po przejściu wszystkich przypadków. Limit 70 tys. trójkątów obejmuje kadłub, detale i beczki. Pomiar nie obejmuje instancji lamp, cząsteczek, postaci ani HUD.

Wynik z 30 grudnia 2026 r. w UE 5.9 w pliku `Saved/WindowsQA/Frontier14/auto1/test.log` to `Success` dla `Frontier.Data.Arenas`. Silnik wygenerował 30 unikatowych planów i potwierdził 1500 tras, 240 wejść i zejść oraz 4470 kontroli ścian. Największa wygenerowana siatka miała 31 891 trójkątów. Osobna symulacja potwierdziła liczbę układów, tras oraz krawędzi. Weryfikacja numeryczna nie ocenia wyglądu na ekranie, szybkości renderowania ani jakości połączenia sieciowego.

W osobnej próbie `ArenaQA1` UE zarejestrował `PASS` dla areny 21 w treningu 5v5 z kontrolą A/B/C. W logu widać 81 strzałów i jedno rozliczenie nagrody. Dwa zrzuty z tej próby pokazują punkt startowy z graczami i zakończenie meczu ze skrzynią oraz przyciskiem kontynuacji. To jeden sprawdzony widok spośród 30 aren.
