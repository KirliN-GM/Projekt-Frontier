# Ares · Cytadela w kanionie · 29 grudnia 2026

W menu wybierz **Baza → Rozbudowa**. Dotknij budynku, znacznika albo jego przycisku pod sceną. Okno na środku pokazuje funkcję, poziom, skutki ulepszenia i wymagane surowce. Zamkniesz je krzyżykiem, dotknięciem tła lub przyciskiem Wstecz. Wybór pozostaje w prawym panelu. Surowce są pobierane dopiero po wybraniu budowy lub rozbudowy.

Obracaj bazę poziomym przeciągnięciem. Przyciski + i − przybliżają wybrany obiekt. Strzałki zmieniają kąt o 15°, a 1× przywraca widok całości. Poziomy i [zasady odblokowywania](Ares-28.md) zostały zachowane. Profile do testów mają inne salda niż prawdziwe zapisy.

## Obraz i sterowanie

Na obrazie wzorcowym 1540 × 866 stara scena zajmowała około 954 × 466 pikseli. Obrys sięgał w przybliżeniu do x=1234 i y=718. Nowy widok zajmuje około 1232 × 607 pikseli od lewej krawędzi i y=103. Przyciski sześciu budynków mają 142 × 44 jednostki układu zamiast 145 × 67. Zostaje dolna nawigacja. Na ekranach panoramicznych scena korzysta również z dodatkowej szerokości. Prawy panel zajmuje 288 jednostek. Okno na środku ma 90% krycia. Po jego otwarciu widoczne w tle elementy tracą obsługę dotyku.

Scena zawiera sześć oddzielnych zespołów geometrii. Wybór działa przez przecięcie promienia kamery z trójkątami widocznej zabudowy. Wzniesiono centralę z kopułą i przeszkloną galerią, wielopiętrowy magazyn, zbrojownię z instalacją przemysłową, wieżę radaru, laboratorium i obwód obronny. Plac budowy ma własną niedokończoną bryłę. Skały, drogi, galerie, lądowisko, tunele, rurociągi i baterie słoneczne otaczają ruchome pojazdy i obsługę. Wysokość przelotowa wahadłowca wzrosła o 6 m.

Geometria terenu i infrastruktury ma 86 594 trójkąty. Sześć obiektów ma łącznie 49 010 na początku i 72 116 na poziomie 20, poza animowanymi elementami. Cienie i zacienienie wnęk są wyliczane dla geometrii statycznej na wejściu i przy zmianie poziomu. Obecny koszt to krótka pauza podczas przygotowywania sceny. W przebiegu 1540 × 866 na Windows zmierzono od 147 do 185 ms na przebudowę. Ta miara nie obejmuje prezentacji klatki na telefonie. Uproszczone krawędzie skał i drobne elementy pojazdów wciąż widać przy maksymalnym zbliżeniu.

## Powtarzalne próby UE

W folderze zawierającym projekt uruchom w PowerShell 7 z bieżącym buildem Windows.

```powershell
.\Tools\CheckAres.ps1 -MobilePreview -Width 1540 -Height 866
.\Tools\CheckAres.ps1 -MobilePreview -Width 1800 -Height 810
.\Tools\CheckAres.ps1 -English -Width 1366 -Height 768
.\Tools\CheckTouchAudit.ps1 -Inset -Slate -Career -Width 1800 -Height 810
.\Tools\CheckTouchAudit.ps1 -Inset -Width 1280 -Height 720
```

Trzy próby Ares zakończyły się powodzeniem. Każda weryfikuje 119 ulepszeń, 6 funkcji, wybór 6 obiektów, ochronę przed podwójnym pobraniem, blokadę kamery oraz 7 zrzutów. Używa profilu tymczasowego. Dwie osobne próby menu i gry objęły 327 i 288 dotknięć, w sumie 116 826 próbek powierzchni interfejsu. Stuknięcie w fasadę centrali poza znacznikiem otwiera okno. Próbki pochodzą z różnych ekranów gry, a liczba nie oznacza tylu niezależnych przycisków.

Android 0.1.7 (kod 8) jest wersją testową ARM64. Do zbadania na Androidzie pozostają czas wejścia do bazy, pamięć, płynność podczas obracania, czytelność małych napisów i temperatura po dłuższej sesji. Tryb mobilny na Windows nie sprawdza działania sterownika urządzenia.
