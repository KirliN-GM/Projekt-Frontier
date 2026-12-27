# Project Frontier B7 · modele przeciwników

Zestaw zawiera 48 oryginalnych modeli proceduralnych. Pięć tablic referencyjnych posłużyło do projektowania sylwetek, pancerzy, uzębienia i sposobu ruchu. Powierzchnie wykorzystują kolor i cieniowanie wierzchołków, wypukłości w geometrii oraz wspólny materiał UE z detalem w układzie pozy bazowej. Zestaw nie zawiera osobnych kompletów tekstur PBR dla każdego gatunku.

## Identyfikatory

Zachowaj kolejność wpisów ze względu na zgodność zapisów gracza.

| ID | Zawartość |
| --- | --- |
| 00–25 | Pierwotne gatunki. ID 02, 10, 11 i 20 to ranga 3 z budżetem bossa. |
| 26–40 | Bossowie aktywnych map 1–15. |
| 41 | Komendant z archiwalnej mapy 16. Ten wpis zachowuje zgodność indeksów. |
| 42–47 | Nosorożec oblężniczy, Lew reaktorowy, Rogacz, Łamacz roju, Płaszczka jaskiniowa, Piaskowy chwytacz. |

## Kontrola wydania

| Pomiar z zapisanych plików | Wynik |
| --- | --- |
| 28 modeli zwykłych LOD0 | 84 500–84 862 trójkątów na model |
| 20 modeli z budżetem bossa LOD0 | 125 016–125 462 trójkąty na model |
| Cały zestaw LOD0 | 4 870 788 trójkątów |
| LOD1 na dystansie | 2 652–9 288 trójkątów na model, 265 960 łącznie |
| Paleta kolorów LOD1 z dodatkowym cieniem | szacowane 19 882 wpisy na 149 194 wierzchołki, 13,33% przy limicie 30% |
| Szkielety | 639 kości, 51 póz na model, 2 448 póz na poziom szczegółowości |
| Różnica skrajnych współrzędnych LOD w spoczynku | maks. 3,5 cm przed skalowaniem do wysokości rozgrywki |
| Odchylenie od podłoża w pozach naziemnych | LOD1 poniżej 0,01 cm, LOD0 maks. 2,49 cm przed skalowaniem, bez pozy śmierci |
| Orientacja i kontakt brył | 18 470 części z dodatnią objętością skierowaną, spójne obwiednie we wszystkich 4 896 pozach obu LOD |
| Atlas bestiariusza | 48 zgodnych renderów, pokrycie nieprzezroczyste 10,7–55,6% pola |

Test wykrywa również zdegenerowane i powtórzone trójkąty, brakujące kości, uszkodzone indeksy, powtórzenie całej geometrii i błędne przejścia między klatkami pętli. Test spójności obwiedni używa tolerancji 0,75 cm. Drobne przenikanie powierzchni oraz szczeliny podczas interpolacji wymagają dodatkowych oględzin. Czas klatki na telefonie i jakość materiału po kompresji wymagają pomiaru na docelowym sprzęcie.

## Odtworzenie

Uruchom w katalogu projektu. Wersja użyta do generowania to Node.js 24.24.0. Plansza zbiorcza wymaga PowerShell i System.Drawing w Windows. Skrypty działają lokalnie.

```powershell
node Tools/Guide.cjs --check
node Tools/CreatureBake.cjs
node Tools/Creature.test.cjs --deep --report
node Tools/FaunaCompare.cjs
& ./Tools/FaunaIndex.ps1
```

Skrypt generujący nadpisuje 50 plików w `Content/FrontierData/Fauna` o łącznym rozmiarze 126 039 128 bajtów. Przy samym sprawdzaniu pomiń polecenie `CreatureBake.cjs`. Flaga `--legacy` uruchamia dawny importer Unity, przeznaczony tylko do odtwarzania archiwalnych danych.

- `Field.bin` zawiera sygnaturę CRF1, 48 rekordów LOD1 oraz animacje. Plik zajmuje 5 883 784 bajty.
- `00.bin` do `47.bin` zawierają siatki LOD0 z indeksami 32-bitowymi. Korzystają z układu kości i animacji odpowiedniego rekordu LOD1.
- `Guide.bin` zawiera 6 × 8 kart po 256 × 256 pikseli, BGRA8 sRGB, prosty kanał alfa.
- `Saved/Fauna/manifest.json` zawiera pomiary każdego modelu. `Bestiariusz-B7.png` przedstawia karty, a `LOD-B7.png` pokazuje LOD0 po lewej i LOD1 po prawej dla ID 20, 31, 43, 45, 46, 47. Są to rendery kontrolne CPU bez końcowego oświetlenia i materiału UE.

## Zasady edycji

1. Kształty organiczne zmieniaj w `Tools/FaunaBeasts.cjs`, mechaniczne w `Tools/FaunaMachines.cjs`. Zachowaj układ w centymetrach, przód +X i góra +Z. Wspólny szkielet ma limit 32 kości. Przypisz każdy wierzchołek do jednej kości i umieszczaj osie obrotu wewnątrz łączonych brył.
2. Zachowaj elementy rozpoznawcze w obu LOD. W `m.fine()` umieszczaj jedynie drobne elementy, np. śruby i fakturę naskórka. Osobne części wykonuj jako zamknięte bryły z prawidłowym kierunkiem ścian. Unikaj nakładających się współpłaszczyznowych pokryw.
3. Dostosuj gęstość siatki przez profil i wagę powierzchni w `Tools/FaunaSculpt.cjs`. Zasady oświetlenia i zużycia materiału są wspólne. Zachowaj kwantowanie łącznego cienia w LOD1, bo gra przelicza trafienia na wpisach palety. Kanał alfa od 204 oznacza aktywny wskaźnik świetlny.
4. Spoczynek obejmuje klatki 0–23, ruch 24–47, ostrzeżenie 48, atak 49 i śmierć 50. Sprawdź zmianę LOD w ruchu, obrót ostrza lub wirnika, widok od spodu i kontakt kończyn z podłożem. Po zmianie geometrii uruchom również test UE `Frontier.Data.EnemyBudget`.
