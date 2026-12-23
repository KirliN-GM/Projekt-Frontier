# Frontier • Załoga Kestrela

W menu **Klasy** wybierz postać i przeciągnij palcem lub myszą, żeby obrócić model. Podczas postoju operator rozgląda się, ogląda broń i pancerz oraz pozdrawia gracza. Kolejność gestów zależy od klasy. Tło jest ilustracją. Postać, broń i wyposażenie renderuje silnik w czasie rzeczywistym.

![Medyk w izbie przyjęć](Medyk-08.png)

| Klasa | Jedyny dopuszczalny typ broni | Działanie podczas aktywnej zdolności |
|---|---|---|
| Zwiadowca | Karabin snajperski | Kamuflaż zwiększa obrażenia o 20% |
| Szturmowiec | Karabin szturmowy | Adrenalina zwiększa obrażenia o 15% |
| Medyk | Pistolet maszynowy | Przywraca 3% maksymalnego HP na sekundę sobie i sojusznikom w promieniu 3,5 m |
| Technik | Laser | Dron zmniejsza otrzymywane obrażenia o 50% u właściciela i o 25% u sojuszników do 6 m |
| Tytan | Broń ciężka | Podczas szarży szybkostrzelność rośnie o 50% |

Można przełączać dwa egzemplarze tej samej kategorii. Gra zachowuje w magazynie stare egzemplarze spoza specjalizacji. Efekty drużynowe wymagają drugiego pilota w tej samej misji i na tej samej kondygnacji, w zasięgu wzroku. Gra nie zawiera jeszcze usługi dobierania graczy ani sieciowej kampanii.

![Technik sprawdza laser](Technik-08.png)

## Misje

Każda zwycięska ewakuacja daje skrzynię. Skrzynia może zawierać same materiały albo walutę. Przy losowaniu wyposażenia gra częściej wybiera sprzęt dla bieżącej klasy. W [raporcie z symulacji](Przezywalnosc.md) są osobne wyniki dla każdej mapy i rzadkości. Zobacz też [premie za 2, 4 i 6 części](Buildy.md).

Kestrel obsługuje 16 lądowisk. Na pokładzie usłyszysz angielskie komunikaty przez radio. 93 nagrania powstały lokalnie z syntezatora Microsoft Zira. W grze odtwarza je mikser UE. Głośność zależy od suwaka efektów. Napisy i menu mogą pozostać po polsku.

![Kestrel w Czerwonym Arsenale](Kestrel-08.png)

![Prom zbliża się do lądowiska na Vulcanie](Vulcan-08.png)

![Technik czeka na ewakuację w Nocnym Pasażu](Pasaz-08.png)

Przeciwnicy reagują na trafienia i przewracają się po śmierci. Odłamki, błyski, ślady po pociskach i iskry są ograniczone ustawieniem jakości. Zużycie metalu i betonu zależy od położenia powierzchni w świecie.

## Powtarzanie testów w Windows

Uruchom w katalogu projektu z zainstalowanym UE 5.9. Przed przebudową zamknij działające instancje tego projektu.

```powershell
.\Tools\Build.ps1
.\Tools\EnglishVoice.ps1 -VerifyOnly
.\Tools\CheckNative.ps1
.\Tools\CheckMenu.ps1
.\Tools\CheckSticks.ps1
.\Tools\CheckSticks.ps1 -Map MapOne
.\Tools\CheckCampaign.ps1 -Route
foreach ($id in 1..16) { .\Tools\CheckMenu.ps1 -Scene $id }
```

Tryb **Route** porusza postacią po mapie, celuje automatycznie i ponawia próbę po śmierci. [Wyniki tras](Trasy-UE.md) opisują oddzielne podejścia. Tryb **Scene** skraca przejścia między punktami, by sfotografować loty, kamery i walkę. Nie mierzy trudności.

Mapy główne to MapOne i RedArsenal. Poziomy kolonii wczytują własną geometrię z FrontierData. Wersję na Windows można przygotować w UE z menu **Platformy → Utwórz pakiet projektu → Windows**, z konfiguracją **Development** i katalogiem docelowym **Builds**. Po spakowaniu uruchom `Tools\CheckWindows.ps1`, aby sprawdzić interfejs bez edytora. Gotową grę uruchamia `Builds\Windows\Frontier.exe`. Zachowaj całą zawartość katalogu Windows.

Pomiar tras i 192 klatki z 16 map powstały na module sprzed zmiany nazw czterech stałych w kodzie HUD i interakcji. Zmiana usuwa kolizje nazw przy łącznej kompilacji plików w pakiecie Windows. Nie wpływa na wartości parametrów ani zasady walki.

## Sprawdzenie samodzielnej gry

Pierwszy start na DirectX 12 ujawnił brak postaci przy szybkim wyborze klas. Silnik czekał na przygotowanie potoku graficznego i pomijał model w pierwszym ujęciu. Gra na Windows zgłasza teraz geometrię od razu. Siatki tworzone podczas gry otrzymują też informacje o gęstości tekstur dla każdego kanału UV. Pozwala to wczytywać odpowiednią rozdzielczość materiałów po spakowaniu gry.

Test menu zapisuje 25 klatek i sprawdza widoczność pięciu sylwetek w rozdzielczości 1280 × 720. Analiza koloru pancerza i butów odróżnia same tła i zawieszoną broń od obecnych modeli. Po zmianie kostiumów lub kadrowania trzeba ponownie sprawdzić progi testu. Ruchy postaci należy dodatkowo ocenić w czasie rzeczywistym.

```powershell
.\Tools\CheckWindows.ps1
.\Tools\CheckWindows.ps1 -DX11
.\Tools\CheckWindows.ps1 -Route
```

Wariant `-Route` sprawdza grę z pakietu Windows. Może przyjąć też wybrane numery map, np. `-Maps 1,16`. Uruchamia DirectX 11 poza ekranem z wyłączonym rysowaniem świata. Wersja z przetworzonymi zasobami wymaga urządzenia graficznego do tworzenia siatek. Użycie `-nullrhi` w tym konkretnym pakiecie przerywa inicjalizację. Każda próba ma oddzielny dziennik w `Saved\WindowsQA`. Testy uruchamiają się z wyłączonym dźwiękiem i osobnym katalogiem użytkownika.
