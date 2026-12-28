# B8 · pomiar sesji na Androidzie

## Sprawdzenie bez urządzenia

W PowerShellu 7 w katalogu FrontierUE uruchom poniższe polecenie. Test używa wyłącznie danych syntetycznych w pamięci. Sprawdza m.in. wybór procesu i warstwy gry, duplikaty klatek, przerwy, percentyle oraz brak czujników. Nie uruchamia ADB.

~~~powershell
.\Tools\MeasureB8Android.ps1 -SelfTest
~~~

## Opcjonalny pomiar po uzyskaniu zgody na urządzenie

Uruchom samodzielnie zainstalowaną grę i zostaw ją na pierwszym planie. Wymagany jest lokalny serwer ADB z autoryzowanym urządzeniem. Podaj jego identyfikator i ścieżkę SDK. Skrypt nie wybiera urządzenia automatycznie, nie instaluje aplikacji, nie wysyła dotknięć i nie zeruje liczników. Bez obu parametrów zgody i wyboru urządzenia pomiar jest wyłączony.

~~~powershell
$serial = Read-Host 'Lokalny identyfikator urządzenia'
.\Tools\MeasureB8Android.ps1 -Serial $serial -ConfirmLocalCapture -Sdk .\Saved\AndroidQA\Sdk
~~~

Przez domyślne 20 minut graj dotykiem. Powtórz najcięższy widok, serię trafień przy wielu wrogach, walkę z bossem, zużycie i zapis apteczki, upadek i transport. Zanotuj czasy tych zdarzeń. Powtórz tę samą trasę na słabszym i mocniejszym urządzeniu przy stałej jasności oraz tych samych ustawieniach gry. Cele to odpowiednio 30 i 60 FPS.

## Odczyt wyników

W folderze Saved/AndroidQA/B8-… zostają lokalnie samples.csv i summary.json bez numeru seryjnego i surowych danych systemowych. Zmiana lub utrata procesu przerywa pomiar. DurationReached potwierdza jedynie upływ czasu. Skrypt nie weryfikuje aktywności gracza. Brak danych oznacza pustą komórkę lub null.

- Co około 10 s skrypt odczytuje PSS i RSS procesu com.kirlingm.frontier w KiB oraz temperaturę baterii w °C, poziom i opcjonalnie prąd w µA całego urządzenia. Kierunek prądu zależy od sterownika. BatteryDropPoints wymaga rozładowywania bez zasilania we wszystkich próbkach. Ładowanie przez USB wyklucza tę miarę.
- SurfaceFlinger musi udostępnić jednoznaczną warstwę gry i znaczniki prezentacji. Odczyty co około 0,75 s pomijają historię sprzed testu, duplikaty i przerwy bez wspólnej próbki. Po co najmniej 100 odstępach skrypt liczy FPS i percentyle P95/P99 w ms. Porównaj ObservedSeconds z ElapsedSeconds oraz sprawdź StalePolls, MissingPolls i Gaps. Fragmentaryczny pomiar nie potwierdza płynności przez całą sesję.
- Temperatura baterii nie mierzy temperatury GPU. Czasy CPU i GPU wymagają osobnego profilowania, np. w Perfetto. Samo odpytywanie systemu może wpływać na wydajność. Test syntetyczny ani pojedynczy raport nie zamykają B8.
