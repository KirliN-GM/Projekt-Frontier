# Taran / Breacher

W menu **Klasy** wybierz **06 Taran** albo naciśnij **6** i zatwierdź klasę. **Powiększ** pokazuje portret, a **Model 3D** przywraca animowany podgląd. W profilu można obracać postać i otworzyć zakładkę **Talenty**.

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

Portret jest fotorealistyczną ilustracją. W misji oraz w obrotowym podglądzie gra renderuje osobny, stylizowany model 3D z 19 ruchomymi częściami. Geometria zawiera wizjer z materiałem emisyjnym, kołnierz, segmentowe osłony, uchwyty nabojów i rękawice. Przy tworzeniu modelu gra przyciemnia zagłębienia między płytami. W widoku klasy na wysokich ustawieniach Windows dodatkowy reflektor rzuca cienie na pancerz. Uproszczony wariant mobilny nie wymaga tego reflektora.

## Weryfikacja

Zrzuty z testów są w `Builds/Windows/QA-UE/Taran`. Testy wykonano na Windows, w tym w trybie podglądu mobilnego. Wydanie Android 0.1.4 pozostaje bez zmian.

- `Tools/CheckMenu.ps1` sprawdza ekran klas, profil, ekwipunek, oba języki, strzelnicę, przeładowanie, Auto i powrót do misji.
- `Tools/CheckWindows.ps1 -DX11 -MobilePreview -PilotControls -ForcePilot 5` sprawdza zestaw testów UE i sterowanie. Numer 5 jest wewnętrznym identyfikatorem szóstej klasy.
- `Tools/CheckWindows.ps1 -DX11 -MobilePreview -Route -ForcePilot 5` uruchamia bota na 16 mapach. Zgony i odrodzenia są rejestrowane oddzielnie. Trasy testują przejście misji bez mierzenia wydajności GPU.
- `Tools/PilotVoice.ps1 -VerifyOnly` weryfikuje wszystkie 432 próbki i 144 napisy sześciu klas. Skrypt nie nadpisuje nagrań Tarana. Do ponownego złożenia jego banków z prywatnych nagrań służy `Tools/PackBreacher.cjs`.
- `node Tools/Survival.cjs` symuluje rozwój i losowanie ekwipunku. Przy ziarnie 20261223 Taran ukończył 200 kampanii, z czego 48 bez śmierci. Odnotowano 572 zgony, w tym 447 podczas walk z bossami. Model zakłada podejście na 4,5 m i pomija osłony. To osobny test od przejścia map przez bota w silniku.
