# Project Frontier | Etap 2, 22 grudnia 2026

## Sterowanie

Wybierz **Graj** na mapie 16 albo 1. Na PC przeciągnij lewą gałkę, następnie przytrzymaj prawą. Możesz też chodzić klawiszami WASD i celować myszą, przeciągając celownik. Oba drążki są widoczne w grze na Windows. Zamiana stron działa przez **Tab**, przycisk **Zamień** i ustawienia w menu.

![Jednoczesny ruch, obrót i ogień](Joysticki-Ruch.png)

![Po zamianie stron w hangarze](Joysticki-Statek-Zamiana.png)

## Profil i dane

Każda z pięciu klas ma swój poziom, PD, liczniki celów, zgonów, wygranych walk z bossem, ewakuacji i skrzyń. Kredyty są wspólne. Statystyki obejmują rozgrywkę od tej wersji UE. Pierwszy zapis powstaje po zdarzeniu w misji, a od drugiego zdarzenia przechowywana jest także poprzednia generacja. Gdy UE wykryje nowszy nieobsługiwany format, zablokuje nadpisanie.

![Profil klasy](Menu-Profil.png)

Rozszerzony eksport kampanii obejmuje 107 celów głównych, 13 kontaktów, 39 odpowiedzi oraz identyfikatory i odwołania do modeli i materiałów. Pozostaje przeniesienie zachowania nowych zadań i dialogów do gry, wyposażenia, wspólnego magazynu i importu zapisu z Unity. Na mapie 16 pełne przejście rozlicza nagrodę za bossa i misję łącznie po ewakuacji. Bieżące położenie gracza i otwarte zadanie nie są wznawiane po zamknięciu gry.

## Weryfikacja wersji Win64 Development Editor

| Próba | Wynik |
|---|---|
| Kompilacja UE 5.9 | Udana |
| Eksport i testy danych Node.js | 31 z 31 |
| Scenariusze drążków na mapie 16 w 1280 × 720 oraz 1 w 1600 × 720 | Oba przeszły. Symulowane wejście dwóch palców i myszy, oryginalny silnik gry i grafika |
| Automatyczny przebieg menu | Udany, z wyborem postaci, mapy, zmianą ustawień, startem i pauzą |
| Testy UE Frontier.Data | 5 z 5, w tym 75 warunków sterowania w pięciu rozdzielczościach oraz odzyskiwanie uszkodzonego zapisu |
| Lokalne testy ruchu i walki | 37 warunków w każdym z trybów C++17 i C++20 |
| Pełny zestaw scenariuszy walki w UE | Przerwany przez kontrolę połączeń z usługami Epic. Brak wyniku dla całego zestawu |
| Fizyczny ekran dotykowy Android | Do sprawdzenia |
