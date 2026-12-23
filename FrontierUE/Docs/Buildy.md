# Buildy postaci

W hangarze wybierz **Profil → Buildy** lub **Ekwipunek → Buildy**. Każda z pięciu klas ma własne miejsca A, B i C. Podczas misji możesz je przeglądać. Zmiany są dostępne po powrocie do hangaru.

## Pierwszy zapis

Jeśli planujesz przenieść karierę z Unity, najpierw użyj **Profil → Import z Unity**. Import działa tylko do pierwszego zapisu kariery. Przy próbie zapisania pierwszego buildu gra wyświetli ostrzeżenie.

1. Wybierz klasę. Na komputerze możesz też użyć klawiszy od 1 do 5.
2. Załóż broń główną, opcjonalną broń II, moduły i pancerz. Rozdziel dostępne punkty w zakładce **Talenty**.
3. Otwórz **Buildy**, wybierz wolne miejsce A, B lub C i naciśnij **Zapisz → Potwierdź**.
4. Zmień wyposażenie lub rozkład talentów i zapisz drugi wariant w innym miejscu.
5. Wybierz zapisany build. Porównaj zdrowie, pancerz, obrażenia, szybkostrzelność, czas przeładowania, prędkość i rangi talentów. Kliknij **Wczytaj → Potwierdź**, aby zastosować go do wybranej klasy.

**Założono** oznacza, że sprzęt i talenty dokładnie odpowiadają zapisowi. Po zmianie ekwipunku lub rozkładu punktów wybierz **Nadpisz**, jeśli chcesz utrwalić nową konfigurację w tym miejscu. Wczytanie innego buildu zastępuje także niezapisane zmiany. Pusty slot w zapisanym zestawie pozostaje pusty po wczytaniu.

## Ochrona wyposażenia

| Działanie | Skutek |
|---|---|
| Zwróć punkty | Zwraca tej klasie wydane punkty talentów. Następnie możesz rozdzielić je w zakładce Talenty. Zdobyte badania i zapisane buildy pozostają bez zmian. |
| Usuń build | Zwalnia jedno miejsce. Aktualny sprzęt i talenty zostają na postaci. |
| Ulepsz przedmiot | Wszystkie buildy odwołujące się do tego egzemplarza korzystają z nowych parametrów. |
| Recykling, fuzja i wymiana z magazynem | Gra chroni przed zużyciem lub oddaniem egzemplarza zapisanego w dowolnym buildzie, także dla innej klasy. |

Build wskazuje dokładny egzemplarz przedmiotu. Gdy któregoś brakuje, gra blokuje wczytanie całego zestawu, nawet jeśli w plecaku jest drugi przedmiot o tej samej nazwie. To samo dotyczy blokady poziomu, klasy lub niedozwolonego rozkładu talentów. Pozostałe buildy nadal działają. Przygotuj właściwy zestaw i nadpisz niedostępny zapis.

## Starsze kariery

UE odczytuje wersje 1 i 2 kariery. Przy kolejnej udanej zmianie zapisze format 3. Jeżeli starsza kariera w UE zawiera zachowany eksport z Unity, gra odtworzy z niego zapisane zestawy według oryginalnych identyfikatorów egzemplarzy. W Unity rozkład talentów był wspólny dla zestawów danej klasy, więc po imporcie stanowi punkt wyjścia dla każdego z nich.

## Testy techniczne

- `Frontier.Data.Builds` używa osobnych tymczasowych slotów z losowym identyfikatorem. Sprawdza 15 miejsc po ponownym wczytaniu, obie bronie, moduł, pancerz, talenty, zgodność podglądu ze statystykami postaci oraz odrzucenie nieaktualnych i niekompletnych zmian.
- `Frontier.Data.Stash` sprawdza przeniesienie aktywnego i zapisanego zestawu z Unity oraz migrację kariery UE w wersji 2.
- `-FrontierMenuTest` używa ustawień i kariery w pamięci. Kolejny test widoku zaczyna się z czystym profilem.
