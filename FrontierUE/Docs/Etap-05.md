# Project Frontier · Etap 5

22 grudnia 2026 · Unreal Engine 5.9 · Windows

## Gdzie sprawdzić zmiany

Otwórz **Frontier.cmd** w głównym folderze FrontierUE. W edytorze wybierz **Play** na RedArsenal. Po otwarciu samego poziomu widać arsenał. Wybór mapy w menu decyduje o scenerii i zadaniach w rozgrywce. Wcześniejsze zrzuty z etapu 3 pokazują poprzedni interfejs.

| W menu | Co sprawdzić |
|---|---|
| Profil | Kliknij portret, by wybrać jeden z 24 awatarów. Obróć postać przeciągnięciem lub przyciskami przy modelu. Po prawej zmieniaj klasę, sprzęt, parametry i talenty. |
| Profil → Sprzęt | Kliknij broń albo jeden z sześciu elementów pancerza. Otworzy się plecak z filtrem danego miejsca. |
| Ekwipunek → Plecak | Wybierz klasę i przedmiot. Porównanie obejmuje obrażenia, tempo strzałów, magazynek, przeładowanie, zasięg, HP i pancerz. Korzystne zmiany są turkusowe, spadki czerwone. |
| Ekwipunek → Katalog | Przeglądaj wszystkie modele i sześć rzadkości. Możesz podejrzeć zgodny sprzęt przed zdobyciem go. Przycisk **Mój plecak** wraca do własnych przedmiotów. |
| Profil → Talenty | Każda klasa ma dwie ścieżki po trzy talenty. Maksymalna ranga to III. Kolejny talent wymaga co najmniej II rangi poprzedniego oraz poziomu 6 lub 12. Pierwszy punkt otrzymujesz na poziomie 2. |
| Mapy | Wybierz zakres numerów u góry, potem mapę, **Wybierz mapę** i **Graj**. |
| Ustawienia | Zmień jakość obrazu, głośność muzyki i efektów oraz język. W lewej kolumnie wybierz osobny spust lub strzał podczas celowania. |

### Sprzęt i zapis

**Druga broń.** W plecaku wybierz inny zgodny egzemplarz i naciśnij **Broń II**. Możesz go zdjąć, awansować na główną lub zamienić miejscami z obecną bronią. W misji naciśnij **X** albo dotknij nazwy zapasowej broni poniżej amunicji. Każda broń ma własny magazynek. Zmiana w misji nie zapisuje nowej kolejności. Podczas przeładowania, strzału, uniku lub szarży dokończ bieżącą czynność przed zmianą.

Mocna czerwień oznacza niezgodność z klasą. Przy zbyt niskim poziomie widoczny jest wymóg poziomu. W plecaku możesz oznaczać przedmioty jako ulubione. Opcja **Pasuje do klasy** ukrywa niedopasowane modele. Zmiany wyposażenia i talentów są dostępne poza misją. Zastąpienie lub zdjęcie sprzętu dotyczy wskazanej klasy. Aby wymienić główną broń, wskaż inną zgodną broń. Jedna kopia przedmiotu może służyć kilku zgodnym klasom.

| Grupa | Liczba modeli | Zasady |
|---|---:|---|
| Broń | 53 | 33 modele przypisane do klas. Pozostałe 20 zachowuje status rezerwowy z Unity. |
| Moduły | 124 | Wspólne dla pięciu klas. W tym samym miejscu może być zamontowany jeden moduł. |
| Pancerz | 18 | Sześć miejsc i trzy kategorie wagowe. |
| Użytkowe | 63 | Rezerwa katalogowa Unity. Bez aktywacji i losowania z obecnych skrzyń. |

Rzadkości to zwykła, niepospolita, rzadka, epicka, legendarna i mityczna. Zgodnie z tabelą Unity przedmioty mityczne można obejrzeć w katalogu, a ich losowanie jest przewidziane od mapy 18. Obecna kampania kończy się na 16.

**Ważne przy migracji kariery.** Jeśli masz wcześniejszą postać z Unity i chcesz skorzystać z [lokalnego importu](../Tools/UnityExport/README.md), zrób to przed pierwszą zmianą wyposażenia, ulubionych, talentów lub wyniku kariery. Import wymaga poprawnego pliku eksportu, a jego opcja jest dostępna przy nowej karierze. Gra zachowuje oddzielne zapisy menu i kariery. Katalog nie przekazuje na własność pokazanych modeli.

## Kampania

- **Statek Frontier.** Cztery śluzy, patrole, zadania główne i zmienne zadanie poboczne, układanie obwodów oraz strojenie sygnału. Regent zmienia technikę walki w trzech fazach. Po zwycięstwie pozostań na polu ewakuacji przez 1,5 s.
- **Mapy 2–15.** Wspólny poziom RedArsenal wczytuje geometrię wybranej misji, wymienia kolizje i dopasowuje oświetlenie. Dane obejmują 137 sektorów, 22 kładki, 92 cele główne i 48 miejsc zadań pobocznych. Na Khepri można m.in. eskortować konwój i naprawiać napęd. Opis formatu znajduje się w [ColonyBake.md](../Tools/ColonyBake.md).
- **Czerwony Arsenał.** Własny poziom, 14 celów, dodatkowe patrole i komendant na arenie. Skorzystaj z kładek, by dotrzeć do celów na piętrze.
- **Nagrody.** Po ewakuacji gra oblicza doświadczenie za zadania, pokonanych przeciwników i bossa, rozlicza surowce oraz losuje skrzynkę z szansą 80%. Wylosowanie skrzynki nie gwarantuje przedmiotu. Ekran wyniku przyjmuje kliknięcie lub dotyk w obrębie przycisku, Enter albo R.
- **Sterowanie.** Q i E obracają gracza wraz z kamerą. V przełącza trzy widoki. W bliskim ujęciu przytrzymaj prawy przycisk myszy, by wycelować. Spacja lub lewy przycisk oddaje strzał. R przeładowuje broń. C włącza moc klasy. Na ziemi Tytan wykonuje szarżę. P otwiera pauzę, O otwiera ustawienia.

## Co zweryfikowano

Testy poza silnikiem sprawdzają dane Unity, przejścia, geometrię, zasady walki, rozkłady nagród, ograniczenia klas i talentów oraz obliczenia animacji. Testy C++ można skompilować w standardzie 17 i 20. Podgląd poniżej powstał w narzędziu działającym na CPU. Pokazuje po dwa ujęcia geometrii każdej trasy z przybliżonym światłem. Nie przedstawia renderowania UE.

![Mapy 02–15 w kolejności numerów, po dwa ujęcia na każdą](ColonySurvey.png)

## Co pozostaje do sprawdzenia lub przeniesienia

Nie wykonano testów w uruchomionym UE. Należy sprawdzić kadrowanie profilu, ruch postaci, kolizje podczas szarży, przejścia między misjami, zapis kariery i wydajność na urządzeniach. Układ profilu powstał bez dostępnej grafiki referencyjnej. Tytan wykorzystuje własny model podłączony do wspólnego szkieletu 19 kości. Część efektów materiałów z Unity zastępują kolory wierzchołków. Przeciwnicy mają uproszczone modele. Nie ma jeszcze badań i rozbudowy bazy, wszystkich ekranów z Unity, końcowych animacji fabularnych, logowania online ani wydania na Androida.
