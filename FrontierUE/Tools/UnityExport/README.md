# Jednorazowy import profilu z Unity

Import jest opcjonalny. Użyj go w menu głównym **przed pierwszym zapisem kariery w UE**. Jeśli masz już kariery w obu silnikach, zachowaj oba zapisy. W tej wersji gra nie łączy kont ani nie zastępuje postępów w UE.

## Sprawdzenie kopii bez uruchamiania gry

1. Zakończ Play w Unity, żeby profil nie zmieniał się w trakcie odczytu.
2. W folderze `Tools\UnityExport` uruchom `SprawdzProfilUnity.cmd`. Potrzebny jest Windows z .NET SDK 8 lub nowszym. Narzędzie korzysta z lokalnego SDK i katalogu przedmiotów w projekcie UE.
3. Program odczyta zapis edytora Unity dla `DefaultCompany\Project Frontier`. Sprawdzi pięć klas, doświadczenie, talenty, waluty, materiały, przypisania wyposażenia i zgodność modeli z katalogiem UE. Przy sukcesie zapisze prywatny plik `FrontierUnity.json` w nowym folderze w `%TEMP%`, sprawdzi go po odczycie i wyświetli ścieżkę. Ta próba pomija nick. Nie uruchamia żadnego silnika i nie modyfikuje zapisów gry.
4. Jeśli chcesz tylko sprawdzić zgodność, na tym zakończ próbę. Zatwierdzenie zgodności danych pozostawia jeszcze do sprawdzenia zapis i ponowne wczytanie przez sam silnik UE. Aby wykonać właściwy import, skorzystaj z punktów 4–6 poniżej. Jeżeli narzędzie nie odczyta danych, sprawdź, czy w edytorze zapisano postęp dla pięciu klas i wyposażenie. Możesz także użyć eksportera w edytorze.

## Jak przenieść zapis z edytora Unity

1. Zakończ rozgrywkę w Unity i wyłącz Play. Zrób kopię projektu przed dodaniem narzędzia. Do pierwszej próby użyj kopii projektu z tymi samymi ustawieniami Company Name i Product Name.
2. Skopiuj sam plik `FrontierUnityExport.cs` z tego katalogu do `Assets/Editor` w kopii projektu Unity. Utwórz folder `Editor`, jeśli go brakuje. Projekt korzysta z pakietu Unity Newtonsoft JSON.
3. Po kompilacji wybierz **Tools → Frontier → Eksport profilu do Unreal**. Zapisz plik w prywatnym katalogu jako `FrontierUnity.json`. Jeśli taki plik istnieje, wybierz nowy folder. Jeśli nick jest już ustawiony w Unity, zdecyduj, czy dołączyć go do eksportu.
4. W głównym katalogu FrontierUE utwórz folder `Saved/Import`. Umieść tam kopię pliku `FrontierUnity.json`. Nie zastępuj innego eksportu bez sprawdzenia, do kogo należy.
5. Uruchom grę w UE. Wybierz **Profil → Import z Unity → Importuj**. Po imporcie sprawdź poziom i doświadczenie wybranej klasy, wyposażenie oraz ilość kredytów. Uruchom grę ponownie i porównaj stan.
6. Zostaw oryginalny eksport poza projektem jako kopię prywatną. Nie umieszczaj profilu w repozytorium.

Narzędzie czyta wyłącznie zapis edytora Unity w bieżącym koncie systemowym. Postęp z gry zainstalowanej na Androidzie lub osobnego programu Windows wymaga eksportu w tej aplikacji. Kopia projektu sama nie tworzy osobnego zestawu PlayerPrefs. Polecenie eksportu nie uruchamia gry, nie zapisuje kluczy PlayerPrefs i odmawia nadpisania pliku. Zapis o wcześniejszym formacie nie jest samoczynnie aktualizowany przez eksporter.

## Co obejmuje wersja 1

- Eksport przenosi oryginalne obiekty `Frontier_ClassCareers_v2` i `Frontier_gear_v1`, pięć drzewek talentów, ustawienia sterowania i dźwięku, portret, ostatnie lądowanie, decyzję Eden, stan 16 wariantów misji i 26 wpisów bestiariusza. Brak wpisu oznacza wartość początkową. Edytor Unity może nie zapisać decyzji Eden i ostatniego lądowania.
- UE wczytuje pięć ścieżek poziomu i PD, zapisane talenty, obie waluty, sumy sześciu rodzajów materiałów, fragmenty antymaterii, broń, moduły i pancerze. Wczytuje także aktywną klasę, portret, kamerę, strony joysticków, język, wyciszenie efektów oraz ostatnią mapę, jeśli jest grywalna.
- Każdy egzemplarz zachowuje własną pozycję w imporcie. Dwie identyczne bronie pozostają dwiema sztukami. Pozycje z kolejki dostaw trafiają do wspólnego magazynu UE. Pancerze są liczone według listy egzemplarzy, bez ponownego dodawania sum zbiorczych.
- Dodatkowe pola wersji 1 obejmują profil jakości grafiki, miernik wydajności, ogólną głośność, wyciszenia i znaczniki przeczytania lub usunięcia przykładowych wiadomości oraz odczytu alertów. Eksporter w edytorze może dołączyć nick za zgodą gracza. Narzędzia pomijają dane logowania, klucze gildii, prywatne wiadomości i zgłoszenia.
- Pełny dokument zostaje zachowany w pliku kariery UE. Zestawy A, B i C każdej klasy korzystają z tych samych egzemplarzy co w Unity. Pole `activePresets` wskazuje aktywny zestaw. Gdy go brakuje, gra przyjmuje A. Wszystkie zestawy danej klasy otrzymują na początku jej rozkład talentów z Unity. Po imporcie każdy build można zapisać osobno. UE odczytuje 26 liczników gatunków z pola `bestiary`. Zero oznacza gatunek nieznany, jeden oznacza odkrycie, kolejne wartości odpowiadają liczbie pokonanych przeciwników powiększonej o jeden. Starszy dokument bez tego pola nadal można wczytać. Import nie odtwarza trwającej misji.
- Gra obsługuje dokument UTF-8 o formacie `Frontier.Unity`, wersji 1 i wielkości do 2 MiB. Limit importu wynosi 16 384 egzemplarze, a każda waluta może mieć do 2 147 483 647 jednostek. Niepoprawny dokument, nieznany model i niezgodne dane powodują odrzucenie importu. W takim przypadku zachowaj plik do diagnostyki.

## Kontrola na danych fikcyjnych

Plik `FrontierUnityExportTests.cs` testuje funkcje eksportu poza Unity. Należy go skompilować razem z `FrontierUnityExport.cs` i odwołaniem do biblioteki Newtonsoft.Json, definiując tylko symbol `FRONTIER_EXPORT_TEST`. Test tworzy plik o losowej nazwie przy programie testowym i usuwa wyłącznie ten plik po sprawdzeniu. Test po stronie UE ma nazwę `Frontier.Data.UnitySnapshot`.

Wersja narzędzia `FrontierOffline.dll` uruchomiona z argumentami `--self-test <ścieżka-do-Campaign.json>` korzysta wyłącznie z danych fikcyjnych. Tryb `--copy` w pliku CMD czyta rzeczywisty zapis edytora.

## Opcjonalny test zapisu UE na wskazanej kopii

Test automatyczny `Frontier.Data.ImportCopy` działa w kompilacji deweloperskiej UE. Wymaga przekazania parametru `-FrontierImportCopy="C:\ścieżka\FrontierUnity.json"` do procesu testowego. Po podaniu ścieżki sprawdza odrzucenie urwanego pliku, import, ponowne wczytanie i ochronę przed powtórnym importem. Porównuje wszystkie egzemplarze, poziomy, talenty, materiały, waluty i ustawienia. Używa wyłącznie nowych tymczasowych slotów z losowym identyfikatorem i usuwa je po teście. Bez kopii wypisuje `SKIPPED` i pomija test. Sam zielony wynik zestawu testów bez wpisu `ImportCopy verified` nie potwierdza testu prawdziwego profilu.
