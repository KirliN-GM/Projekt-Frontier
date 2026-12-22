# Project Frontier | Etap 3 • 22 grudnia 2026

## Sterowanie i postać

**WIDOK** lub **V** przełącza perspektywę z góry, zza prawego ramienia i z oczu postaci. Gracz nadal obraca się razem z kamerą. Przy ścianie kamera zza ramienia skraca dystans i w razie potrzeby automatycznie przechodzi do oczu. Po odsunięciu od przeszkody wraca. Zmiana widoku zachowuje kierunek strzału. Oba bliskie widoki mają celownik. Swobodne celowanie w pionie pozostaje do wdrożenia.

**PAUZA** lub **P** wstrzymuje rozgrywkę. Koło zębate **OPCJE** lub **O** prowadzi bezpośrednio do ustawień we wstrzymanej misji. **WZNÓW** przywraca sterowanie. Paski HP oraz EXP dotyczą aktywnej klasy, z uwzględnieniem jej maksymalnego zdrowia i progu kolejnego poziomu. Przy 100. poziomie pasek doświadczenia pokazuje MAX.

![Czerwony Arsenał i nowy panel](Etap3-HUD.png)

![Widok zza ramienia na statku](Etap3-Kamera.png)

![Ustawienia w misji](Etap3-Opcje.png)

Animacja dostosowuje długość i tempo kroku do ruchu postaci. Uwzględnia ruch w bok, cofanie, skręt, oddech, wybicie, lądowanie, obrót w kierunku uniku, przeładowanie i odrzut. Uproszczone modele zachowują jednoczęściowe nogi. Pełne zginanie kolan wymaga modeli ze szkieletem.

## Kariera i magazyn

Przed pierwszym zapisem kariery można [zaimportować profil z edytora Unity](../Tools/UnityExport/README.md). Nie łączymy dwóch zapisów. Starsza kariera UE w wersji 1 zachowuje postęp i dostaje wyposażenie startowe. Nowa wersja używa dwóch naprzemiennych zapisów kariery.

**Magazyn** lub **I** z ekranu głównego pokazuje wspólny sprzęt. Wybierz klasę przed otwarciem magazynu. Zmiana wyposażenia jest dostępna poza misją. Każda kopia ma własny identyfikator. Przedmioty wpływają na statystyki. Modele broni pozostają przypisane do klas. Surowce przechowujemy zbiorczo w sześciu kategoriach. Pełne dane wejściowe importu pozostają w zapisie również dla funkcji czekających na przeniesienie.

![Wspólny magazyn w angielskiej wersji menu](Etap3-Magazyn.png)

Na mapie 16 po ewakuacji gra rozlicza misję, nagrodę za bossa, materiał i fragment antymaterii. Pięć fragmentów daje jednostkę antymaterii. Szansa na skrzynię wynosi 80%. W skrzyni są kredyty. Gra osobno losuje broń, pancerz, moduł i dodatkową walutę. Przejście skrótem B służy wyłącznie do treningu.

## Sprawdzenie na Windows

- Kompilacja Win64 Development Editor w UE 5.9. Testy C++ ruchu, animacji i pojedynku przeszły pod MSVC w trybach C++17 oraz C++20.
- Siedem testów Frontier.Data w UE, w tym zapis, odzyskiwanie, import, ochrona przed duplikatami, wyposażenie, mapy i sterowanie. 31 testów danych Node.js. 18 prób eksportera na syntetycznych danych. Nie odczytywano profilu gracza z Unity.
- Przebieg menu objął magazyn, wybór postaci i mapy, zmianę języka, start, pauzę oraz wznowienie. Testy z symulowanym dotykiem i myszą objęły mapę 16 w 1280 × 720 oraz mapę 1 w 1600 × 720.
- Po dodaniu sufitu do bliskich ujęć test mapy 1 przeszedł ponownie. Automatyczna kontrola przerwała ponowne uruchomienie mapy 16 przy próbie połączenia z usługą Epic. Po ostatnim teście obniżono i przesunięto broń w widoku z oczu, aby uchwyt Tytana nie nachodził na celownik. Ta korekta ma kontrolę geometrii i kompilacji, czeka na ponowną ocenę w grze.
- Pozostają próba na fizycznym Androidzie, porównanie animacji i celowania z Unity oraz test przenoszenia rzeczywistej kopii profilu.
