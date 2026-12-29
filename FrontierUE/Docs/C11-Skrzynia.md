# Skrzynia po ewakuacji

Model powstaje w UE z geometrii 3D. Kadłub, dwa niezależne zamki i pokrywa na zawiasie mają własne komponenty. Materiały łączą metal z lampkami i kolorowym podświetleniem. Kolor oraz liczba świecących segmentów odpowiadają jednej z sześciu rzadkości. Wnętrze zawiera komorę ze świetlnym rdzeniem. Ruch kamery i obrót pokrywy odsłaniają kanały chłodzące, pierścień zamka oraz metalową uszczelkę.

Sam widok nie przyznaje przedmiotów. Jest uruchamiany po zapisaniu nagrody. Raport pobiera rzadkość z zapisanego wyniku i pokazuje na kartach pochodzenie łupu, skalowanie i wylosowane bonusy. Przycisk pominięcia przechodzi prosto do raportu. Trening i błędy zapisu mają osobne komunikaty.

## Synchronizacja

Lokalny plik `Content/FrontierData/Chest.wav` ma 2 sekundy, 48 kHz, jeden kanał PCM 16-bit. Oba zamki zwalniają po 550 i 720 ms. Pokrywa osiąga ogranicznik po 1,36 s i wraca do położenia 101° przed 1,65 s. Dźwięk korzysta z wyciszenia i głośności efektów. Podgląd nie korzysta z sieci.

Na urządzeniach mobilnych kamera ma bufor od 576 × 432 do 864 × 648 w zależności od ustawień widoku. Geometria jest budowana jednorazowo dla otwarcia. Kamera przechwytuje maksymalnie około 30 klatek na sekundę, po czym raport korzysta z ostatniej klatki. Model nie ma kolizji, nawigacji, cieni dynamicznych ani własnego cyklicznego wywołania Tick.

## Kontrola w UE

- `Frontier.Data.ChestAnimation` sprawdza poprawność danych audio, zawiasu i zwalniania zamków, kolejność i orientację trójkątów, spójność buforów oraz budżet geometrii dla wszystkich sześciu wariantów.
- Przełączniki `-game -FrontierMenuTest -DeckFlow -FrontierChestQA -benchmark -fps=30 -seconds=14` w kompilacji deweloperskiej uruchamiają prezentację na mapie RedArsenal. Należy użyć osobnego katalogu `UserDir` przeznaczonego do testów. W logu występują wpisy `FRONTIER_CHEST` i `FRONTIER_CHEST_QA`. Ostatni marker potwierdza przejście sekwencji. Osobno należy sprawdzić, czy zapisano 24 obrazy i czy model jest widoczny.
- Dla każdej rzadkości zapisywane są cztery klatki o nazwach `Chest-<0..5>-<nr>.png`. Pokazują zamknięcie, ruch pokrywy, otwarcie i raport. Próbki korzystają z kopii przedmiotów w pamięci. Przełącznik prezentacji nie wykonuje transakcji ani losowania nagrody.
- Dodatkowy przełącznik `-FrontierChestVideo` w połączeniu z poprzednimi zapisuje 75 kolejnych klatek w 30 Hz dla skrzyni mitycznej, z polskimi napisami. Pliki mają nazwy od `Cargo-000.png` do `Cargo-074.png`. Do pokazu można zsynchronizować oryginalny plik efektu, rozpoczynając od klatki 0. Pierwszą i ostatnią klatkę można zatrzymać na czas odczytu nagłówka i statystyk.
