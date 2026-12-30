# Project Frontier · czego brakuje do 100/100

Stan na 30 grudnia 2026 r. · [Oceny i podział prac](Plan-kooperacji.md) · [Próby wersji 0.1.17](QA-0117.md) · [Poprzednie pomiary](QA-0116.md)

Proponowane kryteria odbioru. Każdy punkt oceniamy w jego własnym zakresie. Sam wynik 100% automatycznych prób jednej wersji nie potwierdza gotowości do wydania. Wynik zamykamy po powtórzeniu scenariuszy na danej wersji bez utraty postępu, blokady ukończenia i możliwości sterowania cudzą postacią. Próby na telefonie są oddzielnym etapem użytkownika.

## A · Reguły i architektura

W 0.1.17 oceniamy lokalnie UE. Gracze online nie wchodzą do mianownika. Oddzielamy testy reguł w pamięci, świat jednej instancji, osobne procesy połączone przez pętlę lokalną i docelową usługę C13. Raport 0.1.17 wymienia wykonane scenariusze i luki. Poniższe warunki dotyczą także późniejszego odbioru z udziałem graczy.

### 1. Zasady kooperacji PvE

Do zamknięcia potrzebny jest powtarzalny protokół z prawdziwymi uczestnikami dla dwóch i trzech osób. Najpierw należy przeprowadzić próby we wspólnej sesji UE. Usługa publiczna pozostaje osobnym zadaniem C13.

| Próba | Warunek odbioru |
|---|---|
| Lobby publiczne i prywatne | Lista pokazuje oba i kłódkę, PIN zachowuje zera początkowe. Zły PIN nie zajmuje miejsca. Bezpośrednie zaproszenie wpuszcza wyłącznie adresata. Czwarty gracz nie wejdzie nawet przy równoczesnych dołączeniach. |
| Zaproszenia i skład | Osobno sprawdzić znajomych, gildię i różną wielkość liter nicka. Dwie te same klasy działają. Klasy całej drużyny i gotowość zgadzają się u wszystkich. Usunąć gracza może tylko założyciel. |
| Zmiana prowadzącego | Sprawdzić wyjście i utratę połączenia w lobby, w trakcie gotowości, na bramie, przy bossie i po wyniku. Potwierdzić jednoznacznego prowadzącego, zachowanie składu i brak drugiej instancji przy ponowieniu. |
| Trzy życia i etapy | Start, każdy odblokowany punkt i ostatnie życie. Brak wzajemnego wskrzeszania. Pauza nie zatrzymuje świata. Obserwacja po trzecim zgonie działa tylko w obrębie żywych sojuszników. Wyjście obserwatora pozwala od razu zagrać ponownie i odebrać poprzednią należną nagrodę dokładnie raz. |
| Utrata połączenia | Zmierzyć według zegara serwera powrót tuż przed 30 s, dokładnie na granicy i tuż po. W okresie ochronnym postać pozostaje bezczynna. Po upływie okna lub dobrowolnym wyjściu z pozostałymi życiami brak nagrody. Sprawdzić odmowę po 179 s i wejście po 180 s, także po restarcie klienta. |
| Walka | Przy 2 i 3 graczach porównać HP i pancerz z solo, odpowiednio 140% i 170%. Mnożnik kolosa stosować tylko raz. Przejść mapy 9–11 i 19–21 z wyposażeniem i apteczkami. Porównać drużyny ze wsparciem i bez, zachowując różnice klas. |
| Rozliczenie | Jeden MVP na misję, osobna wypłata każdego uprawnionego bez mnożenia liczby przedmiotów. Powtórzyć mapę, odebrać skrzynię po kolosie, zmienić broń na ekranie wyniku i kontynuować. Sprawdzić zapis przed i po zerwaniu połączenia, ponowienie pakietu oraz powrót do menu bez rozwiązania drużyny. |

Dla każdej próby zachować numer wersji, mapę, skład i wyposażenie testowe, czas zdarzenia na serwerze, zgodność końcowych stanów i zmiany w zasobach każdej osoby. Osobno odnotować, czy grał człowiek, czy automat. Nie wliczać lokalnych atrap znajomych lub gildii do weryfikacji prawdziwego konta.

### 2. Architektura rozgrywki

Oddzielić pozostałe wywołania dźwięku, rysowania i animacji od reguł. Odtworzyć ten sam zapis poleceń bez renderowania i w podglądzie mobilnym. Wymagać identycznych trafień, zdarzeń celów, wyniku i wypłat.

### 3. Wspólny świat

Rozłączyć prowadzącego podczas terminala, salwy bossa, ostatniego trafienia i ewakuacji. Po powrocie porównać stan misji, uszkodzenia, miejsca graczy, numer etapu, MVP i księgę nagród. Żaden przeciwnik ani łup nie może odtworzyć się podwójnie.

### 4. Tożsamość obiektów

Porównać identyfikatory oraz pozycje przeciwników, beczek, przejść, ruchomych obiektów i zniszczeń u serwera i klientów na wszystkich aktywnych mapach oraz 30 arenach. Powtórzyć po powrocie gracza i wznowieniu procesu. Oddzielić elementy dekoracyjne od wpływających na kolizję.

### 5. Walka pod kontrolą serwera

Powtórzyć długie starcia przy opóźnieniu, zmianie kolejności i powtórzeniu poleceń. Sprawdzić amunicję, przeładowanie, osłony, apteczki, czas odnowienia, przebicie pancerza i pojedyncze trafienie salwą. Po zmianie obserwowanego celu serwer odrzuca zlecenia dla innej postaci.

### 6. Kariera i ekwipunek

Powiązać zapis z uwierzytelnionym kontem. Przerwać zapis po przyznaniu łupu i po założeniu przedmiotu, także przy pełnym magazynie. Wymusić konflikt dwóch wersji i ponowne dostarczenie wyniku. Potwierdzić jedną zmianę stanu, brak ujemnych sald i brak wypłaty sprzętu z meczu z SI.

## B · Balans i urządzenia

### 7. Balans sześciu klas

Przejść każdą trasę sześcioma klasami z bronią, pancerzem i apteczkami. Dla map 9–11 i 19–21 powtórzyć z takim samym zestawem przed i po wydaniu punktów. Oddzielnie zestawić czas bossa, zgony, udział leczenia i cele w solo, duecie i trójce. Zmierzyć czas przejścia całej dostępnej kampanii przez nowych i doświadczonych graczy. Po dodaniu dalszych map ponowić na 30 i 40. Liczba symulacji nie mierzy czasu nauki gracza. Nie wyrównywać DPS wsparcia do klas ofensywnych.

### 8. Płynność

Powtórzyć na aktualnej wersji pierwszy start bazy Ares, przejścia przez wszystkie widoki, wybuchy, największych bossów, animację łupu i walkę 5v5 na wszystkich 30 arenach. Porównać 95. i 99. percentyl czasu klatki, maksymalne przycięcie oraz pamięć względem tej samej maszyny i ustawień. Oddzielna weryfikacja sprzętowa po 20 minutach obejmie 30 i 60 FPS, baterię i temperaturę na dwóch telefonach.

## C · Multiplayer

### 9. Obserwacja i sieć

W duecie i trójce sprawdzić zmianę żywego sojusznika, utratę ostatniego celu kamery, odłączenie i powrót na każdej trasie. Powtórzyć w 3v3 i 5v5. Obserwator nie może nadać polecenia innej postaci ani stracić należnego wyniku.

### 10. Wspólna walka

Porównać ruchome pociski, osłony i ostrzeżenia po obu stronach połączenia. Przejść oba finały bez skróconego paska bossa w składach z różnymi talentami. Zweryfikować leczenie i wsparcie przed granicą 10 m, na niej i poza nią. Zanotować zużycie apteczek i liczbę żyć przed finałem oraz po nim.

### 11. Pełna misja

Przejść z ludźmi ciąg lobby → misja → kolos → skrzynia → założenie → powtórka → zmiana mapy → menu. Sprawdzić, czy zmienione parametry obowiązują od pierwszego trafienia w następnej instancji, a każdy zachowuje własny ekwipunek i skład.

### 12. Jakość połączenia

Domknąć kombinacje opóźnień 0/60/120/200 ms z utratą 0/1/5% pakietów, zmiennym opóźnieniem i przerwą podczas walki oraz rozliczenia. Porównać korekty pozycji, czas przywrócenia oraz końcowe stany. Osobno przejście Wi-Fi ↔ sieć komórkowa poza lokalnym symulatorem.

### 13. Usługa online

Połączyć konta, katalog i trwały zapis kariery z klientem Android. W środowisku testowym sprawdzić odtwarzanie po awarii, ponowienie wyniku, rozdział treningu od rankingu, obciążenie i powrót do poprzedniej wersji. Potrzebne są monitoring, zasady retencji i próby z niezależnych sieci. Uruchomienie płatnej infrastruktury i publikacja wymagają oddzielnej decyzji.
