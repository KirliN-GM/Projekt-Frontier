# Frontier 0.1.3 • sterowanie, radio i testy walki

Wersja testowa Android ARM64, ETC2, kod 4. Identyfikator `com.kirlingm.frontier`. Instalator `Builds/Android/Frontier.apk` zawiera dane gry. Zrzuty z gry UE na komputerze są w folderze `Builds/Android/QA-UE`.

## Jak sprawdzić zmiany

1. Wybierz **Ustawienia → Układ i czułość HUD**. Przesuń przyciski i oba drążki. Zmień rozmiary drążków, czułość ruchu i celowania (50–200%) oraz krycie drążków i przycisków (25–100%). Zastosuj ustawienia i otwórz ponownie. Przycisk Ogień można przestawić w trybie Ręczne Pro. Strzelnica zachowuje własny układ.
2. W trybie **Automatyczne** porównaj cztery priorytety na grupie wrogów. Bursztynowa ramka oznacza obrót, turkusowa potwierdza ustawienie broni na celu. Cel za przeszkodą lub zasłonięty przez innego przeciwnika powinien ustąpić widocznemu.
3. Wycisz efekty i użyj **Odsłuchu**. Głosem steruje suwak **Dialogi**. Przełącznik **Odpowiedzi drużyny** pozwala pozostawić tylko głos własnej postaci. Odpowiedzi korzystają z istniejących kwestii innych klas, mają inny wariant głosu i losowe przerwy. To wymiany radiowe w trybie solo.

## Wyniki w Unreal Engine 5.9

Testy uruchomiono w grze Win64 Development z własnymi zasobami UE, w trybie DX11. Podgląd mobilny wymusza ustawienia interfejsu przeznaczone dla telefonu. Testy korzystają z oddzielnego katalogu danych użytkownika.

- 29 ekranów w podglądzie mobilnym i 29 w trybie komputerowym. Sprawdzono czcionkę, ustawienia PL/EN, podgląd czterech stron edytora, przejście do misji, pauzę i powrót.
- 7 testów automatycznych UE. Obejmują kampanię, zapis preferencji, sterowanie, reguły ograniczenia FPS i obsługę nagrań. Test miksera sprawdził uruchamianie i przerywanie odpowiedzi dla pięciu klas przy wyciszonych efektach. Końcowe wyjście dźwięku było wyciszone. Jakości głosu nie oceniano odsłuchowo.
- 16 map z próbą namierzania, jedna klasa na mapę. Testy jednoczesnego sterowania dwoma drążkami na mapach 1 i 16. Osobna próba czterech priorytetów na każdej klasie przy dwóch częstotliwościach dała 40 poprawnych wyborów na 40 i potwierdziła pomijanie zasłoniętego wroga.
- Po czterech sekundach bezczynności menu limit w podglądzie zmienił się z 60 na 30 FPS, następnie wrócił do 60. Karta bestiariusza używa pasa tekstury 1,5 MiB zamiast pełnego atlasu 10,5 MiB. To rozmiar danych tej tekstury. Całkowitego RAM, poboru energii i płynności na telefonie nie mierzono.
- Nagrania PL i EN obejmują 360 klipów w 10 bankach. Wyrównano poziomy, ograniczono sybilanty i skrócono ciszę. Łączna długość wynosi 530 s. Wersja korzysta z tych samych głosów syntetycznych co 0.1.2.

## Próba porównawcza przeciw Komendantowi

Postać stoi 13 m od bossa na mapie 16 i korzysta z podstawowej broni, bez uniku, ruchu i mocy. Po śmierci od razu wraca z pełnym magazynkiem, a boss zachowuje bieżące punkty życia i pancerza. Wartości po lewej i prawej stronie ukośnika odpowiadają krokom symulacji 30 i 60 Hz. To osobne próby logiki walki, niezależne od liczby klatek wyświetlanych na urządzeniu.

| Klasa | Czas do pokonania bossa (s) | Obrażenia na sekundę | Zgony |
|---|---:|---:|---:|
| Zwiadowca | 151,7 / 151,1 | 182,64 / 183,32 | 9 / 9 |
| Szturmowiec | 156,5 / 153,9 | 177,00 / 179,97 | 7 / 7 |
| Medyk | 164,6 / 165,1 | 168,29 / 167,78 | 8 / 9 |
| Technik | 166,0 / 165,3 | 166,83 / 167,57 | 6 / 6 |
| Tytan | 146,4 / 141,8 | 189,16 / 195,37 | 6 / 6 |

Przy 60 Hz Tytan zadał o 16,6% więcej obrażeń na sekundę niż Technik. Warto osobno sprawdzić, ile z przewagi wynika z częstotliwości aktualizacji broni i odnowienia magazynka. Wyniki nie uwzględniają leczenia Medyka ani wsparcia drona Technika. Statystyki klas pozostawiono bez zmian.

## Przejścia całych tras

Skrypt przeszedł wszystkie 16 map od lądowania po odbiór przez statek. Łącznie odnotowano 79 zgonów. Sterownik testowy sam wyznacza trasę i wydaje polecenia walki. Na każdej mapie grała jedna klasa, po jednym przejściu. Liczby pokazują miejsca do zbadania. Do porównania klas na tej samej mapie potrzebna jest osobna seria.

| Mapa | Klasa | Sektory | Zadania | Zgony |
|---:|---|---:|---:|---:|
| 1 | Zwiadowca | 5 | 2 | 2 |
| 2 | Szturmowiec | 5 | 1 | 2 |
| 3 | Medyk | 10 | 1 | 4 |
| 4 | Technik | 6 | 2 | 3 |
| 5 | Tytan | 6 | 3 | 3 |
| 6 | Zwiadowca | 8 | 4 | 3 |
| 7 | Szturmowiec | 9 | 5 | 3 |
| 8 | Medyk | 10 | 6 | 6 |
| 9 | Technik | 11 | 7 | 5 |
| 10 | Tytan | 12 | 8 | 6 |
| 11 | Zwiadowca | 12 | 9 | 6 |
| 12 | Szturmowiec | 12 | 10 | 7 |
| 13 | Medyk | 12 | 11 | 9 |
| 14 | Technik | 12 | 12 | 5 |
| 15 | Tytan | 12 | 13 | 9 |
| 16 | Zwiadowca | 12 | 14 | 6 |

## Weryfikacja instalatora

Potwierdzono poprawność podpisu, ten sam certyfikat co w 0.1.2, wyrównanie ZIP, architekturę ARM64, wbudowane OBB i obecność 55 wymaganych nazw zasobów. Po rozpakowaniu APK wszystkie 10 banków audio było bajtowo zgodnych z bankami użytymi w testach. Instalatora nie uruchamiano na Androidzie.

Rozmiar wynosi 354 468 498 bajtów. SHA-256 `C8E43B7A0AEB47DDCE9CC2C2EFCB4ACC8E3C4CC6D5BD597EE8816A3EF2EA968E`.

## Powtórzenie prób

Z katalogu projektu w PowerShell, po przygotowaniu wersji Windows Development

```powershell
& .\Tools\CheckWindows.ps1 -DX11 -MobilePreview -PilotAudio
& .\Tools\CheckWindows.ps1 -DX11 -MobilePreview -PilotControls
& .\Tools\CheckWindows.ps1 -DX11 -MobilePreview -Route
& .\Tools\PilotVoice.ps1 -VerifyOnly
```
