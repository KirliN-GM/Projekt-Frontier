# Frontier 0.1.4 • sterowanie, radio i bateria

Wersja testowa Android ARM64, ETC2, kod 5. Plik `Builds/Android/Frontier.apk` zawiera dane gry. Zrzuty z Unreal Engine na komputerze są w folderze `Builds/Android/QA-UE`.

## Sprawdź w grze

1. Wybierz **Ustawienia → Układ i czułość HUD → Rozmiar**. Dotknij przycisku lub wybierz go strzałkami. Przeciągnij suwak albo użyj przycisków − i +, które zmieniają rozmiar o 5 punktów procentowych. Ustaw **Unik** na 125%, zatwierdź i otwórz edytor ponownie.
2. Skok, unik, moc, ogień, zmiana broni, zamiana drążków, widok, pauza i opcje mają osobne skale 75–150%. Drążki mają zakres 75–200%. Aby zmienić rozmiar przycisku ognia, wybierz **Ręczne Pro**. Auto ukrywa ten przycisk i pamięta jego rozmiar. Przy kolizji elementy mogą się odsunąć, zachowując pozycje zapisane przez gracza. Poprzedni zapis bez skal przycisków daje 100%.
3. Włącz **Ustawienia → Odpowiedzi drużyny**. Na mapie 16 po ósmym celu Borys pyta o światło nad kabiną. Odpowiada Technik. W drugiej fazie walki z bossem treść wezwania zależy od wybranej klasy. Dodano 16 meldunków misji i pięć wezwań klasowych po polsku i angielsku. Nowe kwestie są tekstowe. Drużyna odpowiada głosem z dotychczasowych nagrań. Suwak **Dialogi** reguluje ich głośność.
4. Wybierz **Ustawienia → Bateria**. Ustaw 60 FPS i wysoką jakość. Przełączaj tryby i obserwuj wartości nad przyciskami jakości. Limit menu działa po czterech sekundach bezczynności w pełnym menu. Dotknięcie przywraca aktywny limit. Brak ruchu podczas walki nie uruchamia ograniczenia menu.

| Tryb na telefonie | Limit gry przy wybranych 60 FPS | Bezczynne menu | Skala 3D przy wysokiej jakości |
|---|---:|---:|---:|
| Wył. | 60 | 60 | 74% |
| Auto (domyślny) | 60 | 30 | 74% |
| Oszczędny | 30 | 20 | 64% |

## Wyniki w UE 5.9

Grę Win64 Development uruchomiono w DX11 z osobnym profilem testowym. Podgląd mobilny wymusza ustawienia telefonu. Liczby FPS w tabeli opisują limity silnika.

- Przeszło 10 testów automatycznych. Sprawdzono 31 widoków w układzie mobilnym i 31 w komputerowym. Mikser uruchomił odpowiedzi dla pięciu klas i odpowiedź na meldunek z mapy 16. Wyjście było wyciszone, więc test nie oceniał brzmienia nagrań.
- Sprawdzono przejścia 30 → 20 → 30 i 60 → 30 → 60 w czasie rzeczywistym, bez stałego kroku symulacji. Wyłączenie oszczędzania przywróciło zapisane 60 FPS i skalę 74%.
- Automat ukończył 16 z 16 map, po jednym przejściu na mapę. Łącznie zanotował 80 zgonów. Wszystkie 32 meldunki pojawiły się po jednym razie mimo odrodzeń. Drużyna odpowiedziała 28 razy. Na mapach 9 i 14 pierwszeństwo miał początek walki z bossem, a na 2 i 12 zwycięstwo. Sprawdzono też odrzucanie czterech nieprawidłowych sekwencji radia.
- Celowanie automatyczne przeszło próbę na 16 mapach, podwójny dotyk na mapach 1 i 16. Każda klasa pokonała Komendanta w osobnych próbach walki przy kroku 30 i 60 Hz.
- APK ma ten sam identyfikator `com.kirlingm.frontier` i certyfikat co 0.1.3. Sprawdzono podpis v2, wyrównanie, osadzone dane, obecność 55 wymaganych plików i zgodność sum SHA-256 wszystkich 10 banków głosu. APK nie uruchamiano na Androidzie. Zużycie energii, temperatura i rzeczywista płynność na telefonie pozostają do pomiaru.

## Powtórzenie testów

W katalogu projektu z gotową wersją Win64 Development uruchom kolejno w PowerShell.

```powershell
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -PilotControls
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -Route
.\Tools\CheckWindows.ps1 -DX11 -MobilePreview -PilotAudio
.\Tools\CheckWindows.ps1 -DX11 -PilotAudio -Output (Join-Path $PWD 'Saved\WindowsQA\Desktop')
```
