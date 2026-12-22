# Project Frontier | Etap 4 • 22 grudnia 2026

## Ustawienia

Wybierz **Ustawienia** w menu albo **O** w misji. Zmiany trafiają do lokalnego pliku ustawień. W czasie misji przycisk **Wznów** zamyka ustawienia. Poprzedni zapis menu zachowuje klasę, mapę, portret, język, widok, limit FPS, układ joysticków i wyciszenie efektów.

- **Grafika** ma cztery profile skalowalności UE. Niski, średni, wysoki i ultra ustawiają też skalę 3D odpowiednio na 65%, 72%, 80% i 94%. Limit 30/60 FPS i licznik klatek są niezależne. Docelową rozdzielczość może ograniczać wybrany tryb wyświetlania. Pomiar wydajności wymaga gry na docelowym urządzeniu.
- **Efekty w grze** i **Muzyka** mają osobne suwaki 0–100%. Można je przeciągać palcem lub myszą. Przyciski − i + zmieniają poziom o 5 punktów. Przełącznik wycisza same efekty. Gra generuje tło muzyczne w pętli 24 s. Ustawienia początkowe to 100% dla efektów i 35% dla muzyki.
- **Konto i pomoc** zawiera siedem pozycji z Unity. Profil pozwala wybrać jeden z 24 portretów i jednorazowo ustawić nick o długości od 3 do 20 znaków na urządzeniu. Nick przechowuje lokalny zapis menu. Stan przeczytania wiadomości i alertów oraz usunięcia wiadomości pozostają po ponownym starcie. Usuwanie wymaga potwierdzenia.
- Skrzynka, trzy alerty i pięć kart historii aktualizacji odtwarzają przykłady z Unity. Google i Facebook czekają na usługi online, polityka prywatności na ostateczną treść. Wsparcie sprawdza temat i 10–1000 znaków opisu. Zgłoszenie pozostaje w pamięci, ponieważ w scenach Unity nie skonfigurowano serwera. Opis znika po zamknięciu poziomu. Gra nie wysyła formularza.

## Postać i wyposażenie

Cztery klasy używają modeli z Unity z 19 kośćmi. Tytan zachowuje własny korpus i otrzymuje osobne ruchome segmenty kończyn. Ruch bioder, kolan, łokci i stóp obliczany jest w trakcie gry. Położenie stóp uwzględnia podłoże. Położenie dłoni zależy od chwytu, odrzutu i przeładowania.

W bliskich ujęciach **V** pionowa oś drążka celowania zmienia kąt od −50° do +55°. Klawisze **↑ / ↓** regulują wysokość, **Home** zeruje kąt. Na komputerze można także przytrzymać prawy przycisk myszy i poruszać myszą. Widok z góry zachowuje sterowanie poziome. W widoku z oczu gracza widać broń i jej osprzęt.

W **Magazynie** wybierz filtr, kolejność i ewentualnie **Pasuje do klasy**. Widać pięć pozycji na stronę. Widok odróżnia egzemplarze identycznego modelu. Po prawej porównasz obrażenia, tempo ognia, pojemność magazynka, czas przeładowania, zasięg, zdrowie i pancerz. Spadek czasu przeładowania jest korzystny. Dla przedmiotu założonego zobaczysz wynik zdjęcia go. Zmiana wyposażenia jest dostępna poza misją.

Katalog zawiera 33 grywalne modele broni z Unity. Broń startowa zachowuje oryginalne elementy ruchome. Pancerz jest widoczny po założeniu w sześciu miejscach obejmujących głowę, tułów, ręce, nogi, stopy i plecy. Menu klas pozostaje ilustracją. Wygląd sprawdzaj w misji.

## Strzelnica i statek

**Strzelnica** lub **T** w menu otwiera stanowisko z trzema tarczami. Przycisk **Start** lub **Enter** rozpoczyna i wstrzymuje próbę. Użyj **Tab** do zmiany dostępnej broni, **T** do zmiany profilu celu, **M** do zmiany ruchu tarcz, **G** do przełączenia wspomagania, **Home** do wycentrowania i **R** do wyzerowania próby. **Esc** lub przycisk powrotu zamyka stanowisko. Widoczne wyniki obejmują trafienia, celność, użyteczne obrażenia i DPS. Próbom nie towarzyszą nagrody ani zmiana sprzętu w karierze.

Na mapie **01 Frontier** jest 25 posterunków z Unity na pięciu odcinkach statku, w tym Regent na mostku. Przeciwnicy patrolują, reagują na ostrzał i sygnalizują atak. Po śmierci **R** przywraca gracza na początku bieżącej sekcji. Pokonani w tej próbie strażnicy pozostają pokonani. Ataki Regenta są uproszczone. Śluzy pozostają otwarte. Pełny scenariusz misji i rozliczanie nagród na statku czekają na przeniesienie.

## Sprawdzenie i ograniczenia

- Kompilacja Win64 Development Editor i testy offline obejmują mechanikę ruchu, chwyt, kąt strzału, geometrię 33 broni, reguły strzelnicy, rozmieszczenie patroli, sygnał muzyki i eksport danych.
- [Kontrola kopii profilu Unity](../Tools/UnityExport/README.md) działa jako osobne narzędzie. Próba nie zastępuje kariery. Samo otwarcie programu lub magazynu nie importuje profilu.
- W tym etapie nie uruchamiano silnika. Nowe testy Frontier.Data oraz przebieg menu z wejściem na strzelnicę wymagają osobnego uruchomienia gry. Brakuje weryfikacji obrazu, odsłuchu i testu wielodotyku na telefonie. Zdjęcia w katalogu Docs pochodzą z wcześniejszych etapów.
