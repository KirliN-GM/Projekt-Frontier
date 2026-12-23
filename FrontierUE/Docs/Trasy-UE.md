# Przejścia kampanii w Unreal Engine

Test uruchamia po jednej misji na mapę w oddzielnym procesie gry UE, od lądowania po odlot. Każda próba zaczyna się ze standardowym wyposażeniem i nie korzysta z zapisu kariery. Domyślnie klasy występują na zmianę według numeru mapy. Raport podaje klasę dla każdej próby. To test dostępności tras, a próbka po jednej klasie na mapę nie wystarcza do porównania balansu klas.

## Pomiar z 23 grudnia 2026 r.

Wszystkie 16 prób zakończyło się odlotem. Pilot przeszedł 154 sektory i wykonał 108 zadań, w tym zadanie poboczne na statku i dwa wymagane zadania na kładkach Czerwonego Arsenału. Łączny dystans wyniósł 16 863,21 m. Najdłuższe przesunięcie w poziomie między klatkami sterowania miało 22,50 cm.

| Mapy | Zgony przed bramą | Zgony na arenie | Razem |
|---|---:|---:|---:|
| 1–4 | 0 | 11 | 11 |
| 5–8 | 0 | 17 | 17 |
| 9–12 | 0 | 23 | 23 |
| 13–16 | 8 | 19 | 27 |
| **Cała seria** | **8** | **70** | **78** |

Najwięcej zgonów odnotowano na Stacji Polarnej (9), w Odlewni Ferrum (8) i w Bastionie Helios (7). Na Czerwonym Arsenale Zwiadowca zginął trzy razy przed bramą i trzy razy na arenie. Przed bramą gracz odradzał się na początku mapy, co wydłużyło trasę. Warto sprawdzić, ile zgonów i powtórek na mapach 13–16 mają gracze z wyposażeniem zdobytym w kampanii.

W trakcie testów równoległych silnik zgłosił bardzo wolny odczyt pamięci podręcznej DDC. Przerwaną próbę mapy 16 powtórzono od lądowania w pojedynczym procesie. Tabela i plik CSV obejmują wyłącznie pełne przejścia zweryfikowane po zakończeniu procesów gry.

## Powtórzenie pomiaru

Po zbudowaniu modułu FrontierEditor należy uruchomić w PowerShell z katalogu projektu następujące polecenia.

```powershell
& .\Tools\CheckCampaign.ps1 -Route
& .\Tools\ReportRoutes.ps1
```

Wariant `-Route -Maps 1,16 -Class 0` ogranicza próbę do dwóch map i Zwiadowcy. Pojedyncze powtórzenie aktualizuje dziennik danej mapy. Pełny raport `Docs\Trasy-UE.csv` powstaje z ostatnich udanych przebiegów zapisanych w `Saved\Route-1.log` do `Saved\Route-16.log`. Po zmianie kodu lub danych należy powtórzyć całą serię przed wygenerowaniem raportu.

## Co sprawdza automat

- Pilot steruje ruchem przez zwykły układ wejścia postaci. Planer A* szuka drogi, korzystając z zapytań o podłoże i przestrzeń dla kapsuły w świecie UE. Ostateczne kolizje rozstrzyga CharacterMovement. Test nie przestawia postaci do kolejnego zadania, bramy ani wyjścia.
- Automat celuje na podstawie pozycji przeciwników, naciska spust i używa umiejętności oprócz szarży Tytana. Strzały przechodzą przez normalny test zasięgu, geometrii i trafień. Obowiązują zasady obrażeń, pancerza, amunicji i przeładowania. Automat nie przyznaje zdrowia ani obrażeń.
- Przy terminalach automat uruchamia interakcję klawiszem Enter i wielokrotnie korzysta z podpowiedzi H. Obowiązują test odległości, reguły układanki i czas jej zamknięcia. Trasa na pierwszej mapie obejmuje także cel poboczny. Na pozostałych mapach wymagane są cele główne. Dodatkowe interakcje po drodze nie oznaczają sprawdzenia wszystkich zadań pobocznych.
- Po śmierci pilot korzysta z normalnej funkcji ponowienia misji. Przed areną wraca na trasę, na arenie zachowuje uszczerbek zdrowia bossa. W raporcie każde odrodzenie odpowiada jednemu zgonowi. Zmiana pozycji w ramach odrodzenia nie powiększa dystansu.
- Próbę przerywa nienaturalny skok położenia między klatkami sterowania, powyżej 50 cm w poziomie albo 80 cm w pionie. Sprawdzane są wszystkie sektory, kolejność celów, oba cele na kładkach mapy 16, przekroczenie bramy, pokonanie bossa i dotarcie gracza do strefy ewakuacji. Obie sekwencje lotu muszą zakończyć się bez pomijania.
- Dystans jest sumą przesunięć poziomych w trakcie rozgrywki. Licznik klatek obejmuje sterowanie przy kroku 1/30 s. Nie obejmuje czasu filmu, rozwiązywania otwartego panelu ani wyboru ponowienia. Pogoda i przebieg walki mogą nieznacznie zmieniać wyniki kolejnych prób.

Tryb `-nullrhi` działa bez obrazu i dźwięku. Nie ocenia jakości grafiki, płynności renderowania ani miksu audio. Kariera jest wyłączona, więc ten test nie weryfikuje przyznania skrzyni. Skrócone testy `-Traversal` i `-Combat` korzystają z ułatwień przy docieraniu do celów i mają osobne dzienniki.
