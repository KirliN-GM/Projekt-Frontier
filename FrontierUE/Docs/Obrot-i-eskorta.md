# Obrót w miejscu i eskorta na Khepri

## Ruch postaci

Gdy gracz stał w miejscu, warunek `Walk > .02` wyłączał blokadę stopy. Obrót postaci przesuwał wtedy obie podeszwy po podłożu. W widokach TOP i TPP `FFrontierPivot` korzysta teraz z faktycznej zmiany kierunku postaci. W trakcie kroku noga podporowa kompensuje obrót, a druga przestawia się razem z przeniesieniem ciężaru. Tytan i Taran mają osobne parametry kroku.

Po ruszeniu korekta wygasa w 105 ms. Skok, unik, śmierć, duża jednorazowa zmiana kąta i przełączenie na FPS zwalniają podporę. Kontroler zmienia tylko pozę. Sterowanie, kolizje kapsuły, tempo przemieszczania i kierunek strzału pozostają w dotychczasowych systemach.

Nowe osłony należą do elementu wyposażenia w slocie butów. Profil szczegółowy dodaje boczną klamrę, prowadnice i śruby. W obu profilach osłony palców, pięt i goleni korzystają z obecnych materiałów. Test silnikowy `Frontier.Data.PilotRig` sprawdza prześwit okuć obu butów przy skrajnych kątach przetaczania i przy płaskiej podeszwie.

## Testy bez uruchamiania Unreal Engine

Polecenia należy wykonać z katalogu `FrontierUE`. Testy C++ wymagają włączonych asercji.

### Windows w Developer Command Prompt dla Visual Studio

```bat
if not exist Saved mkdir Saved
cl /nologo /EHsc /std:c++17 /W4 /FeSaved\PivotTest.exe /FoSaved\PivotTest.obj Tools\Pivot.test.cpp && Saved\PivotTest.exe
python Tools\CheckKhepriEscort.py --cxx cl
```

### Linux z GCC i Pythonem 3

```sh
mkdir -p Saved
c++ -std=c++17 -O2 -Wall -Wextra Tools/Pivot.test.cpp -o Saved/PivotTest && Saved/PivotTest
python3 Tools/CheckKhepriEscort.py
```

| Zakres | Obserwacja w teście lokalnym |
| --- | --- |
| Obrót na płaskiej powierzchni przy stałej pozycji i postawie | 4 608 sekwencji od 20 do 144 Hz, 1 539 648 póz. Przesunięcie podpartej pięty i palców poniżej 0,000001 cm w modelu matematycznym. |
| Ruch i wyposażenie | Warianty obu nóg, sześciu klas, dwóch szerokości szkieletu i obu kierunków. Przejście przez granicę ±180°, odwrócenie obrotu oraz zwolnienie podpory. |
| Khepri | Wszystkie 22 symulacje zakończyły pięć etapów. Długość ścieżki wynosi około 65,90 m. Przy 60 Hz pojazd poruszał się przez 16,20 s w próbie bez dodatkowych postojów. |

Skrypt eskorty odczytuje trasę z `ColonyRoutes.bin` i kompiluje funkcje projektu w katalogu tymczasowym. Kod testowy zastępuje warstwę matematyczną silnika i dostarcza pozycję gracza, sygnał naprawy oraz stan obu napastników. Sprawdza zatrzymania, wznowienia, odległość od konwoju, kolejność celów i dojazd do stacji 07. Przy zmianach sygnatur lub formatu danych wymaga ponownej weryfikacji.

## Do sprawdzenia w silniku

- Skompilować moduł w UE 5.9 i uruchomić `Frontier.Data.PilotRig`. Sprawdzić buty w obu profilach szczegółowości, zwłaszcza na pochyłości i krawędzi stopnia.
- W TOP i TPP wykonać obrót w obie strony drążkiem oraz myszą. W połowie kroku rozpocząć bieg, unik i skok. Porównać celownik w FPS po zmianie kamery.
- Na Khepri sprawdzić kontakt kół z nawierzchnią, animację zawieszenia, kolizje i zachowanie przeciwników. Symulacja trasy nie ocenia tych elementów.
