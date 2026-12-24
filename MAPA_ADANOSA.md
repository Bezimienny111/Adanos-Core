# Adanos 1.3.1 · mapa funkcji i aktualizacja wtyczek

**Punkt odniesienia** to wydanie `1.3.1 (1e5bb572)`, Windows x64, wersja zasobu `1.3.1.0`, 25 343 488 B. SHA-256 pliku `adanos.exe` wynosi `39abd3fa9f0986911f644f0a9de4bcfb30f50707ad795a90d65ff9dd78808e7e`. REA potwierdza format PE32+ AMD64 i tożsamość badanego pliku (`ev_f89ce34c9de28c2f…`).

**Po aktualizacji** uruchom w katalogu `Adanos-Core` poniższe polecenia. Oba tylko odczytują pliki.

```powershell
Get-FileHash -LiteralPath "D:\Steam\steamapps\common\Gothic 3\Adanos\adanos.exe"
python -B .\compare_adanos.py
```

Dla innej instalacji zmień ścieżkę w pierwszym poleceniu i podaj plik EXE jako argument drugiego. Porównanie wymaga Pythona i `pefile`.

## Gdzie sprawdzić, co działa

| Element | Plik lub punkt wejścia | Co sprawdzić |
|---|---|---|
| Katalog instalacji | Folder z `adanos.exe` | Tutaj trafiają Core, ReShade, INI oraz indeks. Poszczególne DLL są w `AdanosPlugins`. Każde repo ma własny `build`. |
| Ładowanie | `adanos.exe` → `dxgi.dll` → `AdanosCore.addon64` → DLL | [Instalacja](README.md). ReShade 6.9.1 x64 z pełną obsługą dodatków, API 21. |
| Rejestracja | `ReShade.log` | Szukaj nazwy pliku, `Registered add-on`, błędów i ewentualnego natychmiastowego wyrejestrowania. Wpis rejestracji poprzedza kontrolę EXE. |
| Zgodność | [AddonHost.h](AddonHost.h), [Version.h](Version.h), [Modules.h](Modules.h) | `AdanosPlugins.log` pokazuje wynik kontroli EXE i osobny wpis dla każdej znalezionej DLL. Porównaj numer API, rozmiar struktury, rolę i profil silnika. |
| VobLocator i ItemMap | [Runtime.h](Runtime.h), [Addon.cpp](Addon.cpp) | Wątek HUD, odczyt świata i pauza należą do Core. Rysowanie jest w `Adanos-VobLocator/VobLocator.h` i `Adanos-ItemMap/ItemMap.h`. |
| FPS i tempo | [Modules.h](Modules.h) → `Adanos-FPS/Plugin.cpp` i `Adanos-TimeMultiplier/Plugin.cpp` | Zdarzenie `finish_present` o numerze 100. Licznik mierzy czas rzeczywisty. Mnożnik korzysta z zegara symulacji. Każda funkcja jest opcjonalna. |
| Wspólne menu | [Controls.h](sdk/Controls.h), [Panels.h](sdk/Panels.h), [Hud.h](sdk/Hud.h) | F6 używa maski zarejestrowanych modułów. Sprawdź [interfejs SDK](sdk/Plugin.h), nawigację po brakujących kartach oraz osobne pliki INI. |
| Zasoby świata | [index.py](index.py) → `VobLocator.dat` → [Scenery.h](sdk/Scenery.h), [Atlas.h](sdk/Atlas.h) | F7, teren, nazwy, ikony, osłony. Aktualizacja danych G3 wymaga kontroli indeksu nawet przy tym samym EXE. |

[AdanosProfile.h](sdk/AdanosProfile.h) zawiera identyfikator EXE i przesunięcia. Inny rozmiar, inny SHA-256 lub błąd odczytu blokuje ładowanie wtyczek. Limit odczytu wynosi 128 MiB. Zmiana profilu wymaga przebudowania wszystkich DLL z nowym SDK.

## Jak odczytać mapę funkcji

[functions.tsv](functions.tsv) zawiera **44 funkcje** z grupą, nazwą, RVA, sumą zakresu kodu i pełnym symbolem COFF. Kolumny można filtrować w edytorze arkuszy. Dla tej kompilacji baza obrazu w REA wynosi `0x140000000`. Przykład dla zegara to `0x140000000 + 0x412c90 = 0x140412c90`. RVA jest przesunięciem względem obrazu EXE. Pola `App+…` poniżej są przesunięciami w obiekcie w pamięci. Wtyczki nie wywołują funkcji po tych RVA.

[compare_adanos.py](compare_adanos.py) szuka pełnych nazw COFF i porównuje zakresy opisane przez katalog wyjątków PE x64. W bazie 35 funkcji ma taki zakres. Dla 6 znamy tylko adres symbolu. Zakres może obejmować część procedury. Przesunięcie wywołania względnego też potrafi zmienić bajty. Nawet przy 41 zgodnych nazwach nowy EXE wymaga przeglądu struktur.

| Wynik | Dalsza czynność |
|---|---|
| OK | Zgodny adres i skrót badanego zakresu. Przy zmianie silnika sprawdź też dane wejściowe. |
| PRZENIESIONA | Otwórz nowy RVA w REA i sprawdź odwołania do pól. |
| ZMIANA KODU | Porównaj obie dekompilacje i testy grupy wskazanej w raporcie. |
| BEZ ZAKRESU | Ręcznie sprawdź procedurę. Dotyczy m.in. `escapePressed`, `heroParty` i `focusNameAnchor`. |
| BRAK lub NIEJEDNOZNACZNA | Zweryfikuj przeciążenia i funkcje wywołujące w REA. Przy braku tabeli COFF użyj dopasowania funkcji między wydaniami w REA. |

## Zależności i kontrola po zmianie silnika

Wszystkie liczby z prefiksem `0x` są szesnastkowe. Pełne układy struktur oraz warunki na rozmiary znajdują się w [World.h](sdk/World.h). Zależności od konkretnych pól sprawdzają [Reader.h](sdk/Reader.h) oraz `Adanos-TimeMultiplier/TimeMultiplier.h`.

| Grupa | Funkcje do otwarcia w REA i RVA w 1.3.1 | Co porównać | Próba po aktualizacji |
|---|---|---|---|
| Okno | `windowProc 0375d0`, `createInteraction 155060`, konstruktor `WorldInteraction 4304d0` | `GWLP_USERDATA` → App, pierwszy wskaźnik App wskazuje okno. `App+0x2880` musi się zgadzać ze wskaźnikiem spod `*(App+0x28a0)+0xf0`. Zestaw postaci zaczyna się przy `App+0x1478`. | Wejście do świata i wczytanie innego zapisu. Sprawdź ponowne powiązanie obiektów. |
| Pauza | `escapePressed 0367e0`, `updateMenuRequests 06e1c0`, `updateGameplay 0a0170`, `setPaused 412e30` | `App+0x129` żądanie Esc, `+0x2b10` strona 0 lub 7, `+0x2fd0` menu. Przejrzyj też oba zestawy warunków w profilu. Potwierdzeniem pauzy jest bajt `clock+0x1250`. | F6 → F7 → Esc. Powtórz z wcześniej otwartym menu gry. Wtyczka ma oddać tylko własną pauzę. |
| Kamera | `updatePlayerCamera 0c7310`, `updateDialogue 07a390`, `render 0c9a60` | `App+0x1490` pozycja bohatera, `+0x1630` ważność. Macierz kamery jest rozpoznawana po układzie pól przed i za nią oraz warunkach `View::valid`. Od Core 0.1.2 sprawdzamy współrzędne X/Z lub wyzerowany wektor `after[4..7]` z indeksem `after[9] == before[1]+4`. Pole `after[8]` zmienia się między klatkami. W obu układach muszą się zgadzać macierz i cztery kolejne indeksy tekstur. To heurystyka zależna od renderera. | Obrót, pochylenie, zmiana rozdzielczości, spójność pozycji na F7 i celu PPM. |
| Obiekty | `focusCandidates 431d80`, `objectFocus 433110`, `take 360eb0`, `setUsedByPlayer 362410` | Rekord obiektu 336 B, wizualizacji 232 B. Flagi usunięcia `+0x2c`, fokusu `+0x4a`, nazwa `+0x50`, typ użycia `+0xb4`, użycie przez gracza `+0xd0`. | Podnieś przedmiot i sprawdź zniknięcie w 3D i na mapie. Sprawdź użyte koło. |
| Pulpity | `findHeroUsePoints 4e09b0`, `heroUsePointNameAt 2d9e90`, `finishHeroUse 08d5a0`, `heroUsePoints 2d8f00`, `GameSimulation::heroUsePoints 3e8520`, `heroUseRefused 0744c0` | `*(*App.simulation + 0x10600) + 0xa70` wskazuje na wektor punktów o rozmiarze rekordu 0x1a8. Typ +0x18 (64 lub 99), pozycja +0xe4, ID +0xf0, ScriptUseFunc +0x158, użyty +0x1a0. Drzewo ID użytych obiektów ma korzeń pod WorldInteraction+0xc18, ID w węźle +0x1c. | F6 → ItemMapa → Skrót otwierania mapy. Otwórz mapę przed i po odczytaniu. W lokalnym indeksie premię mają 22 pulpity alchemii, 13 pradawnej wiedzy i 6 tablic z 98 obiektów. Dopasowanie po pozycji do 0,5 m wymaga potwierdzenia w grze. |
| Skrzynie | `rolledContainer 3611a0`, `container 433230`, `mirror 432590`, `canOpen 42fde0` | Zamek `+0xe2`, stopień `+0xe4`, obecność klucza `+0xfc`, wygenerowanie łupu `+0x104`. Korzeń drzewa `WorldInteraction+0xbe8`. Kluczem jest indeks obiektu. | Skrzynia na klucz, zamki I–III, częściowe i całkowite opróżnienie. |
| NPC | `publishCharacters 40cd60`, `interpolateSnapshots 3e6970`, `fillFocus 0db0d0`, `heroParty 465f40` | Actor 2384 B, Pose 264 B. Nastawienie `Pose+0xb0`, grupa `+0xb1`. Kody 1, 3, 4 interpretujemy jako przyjazny, nieprzychylny i wrogi. Sprawdź semantykę w grze po każdej zmianie. | Rozróżnij drużynę, wroga i neutralnego. Przełącz tułów i pozycję nad głową. |
| Ciała | `focusNameAnchor 091b70`, `updateBodyLoot 07e790`, `bodyInventory 09e270`, `NpcBodies::body 552940` | Śmierć `state+0x99`, pozycja po upadku `Pose+0xc4`, drzewo ciał `App+0x37b0`. ID węzła pod `+0x20`, wektor stosów `+0x30`, stos 40 B. Brak węzła nie rozstrzyga o pustym ekwipunku. | Sprawdź przesunięcie po upadku i zniknięcie znacznika po ostatnim stosie. |
| Czas | `start 412c90`, wątek `417b00`, `advanceTo 412b60`, `clock 3f7150`, `tick 4115f0` | Patrz niżej. To jedyna ścieżka bezpośrednio zapisująca dane symulacji. | Najpierw ×1, potem krótko ×1,5 na zapisie próbnym. Sprawdź pauzę, dialog, wczytanie i powrót do ×1. |

### Mnożnik czasu wymaga osobnego sprawdzenia

1. Zweryfikuj `App+0xfc0` → symulacja, `simulation+0x107f8` → uchwyt wątku oraz `simulation+0x10800` → zegar.
2. Porównaj implementacje blokady `__libcpp_mutex_trylock 754d30` oraz `__libcpp_mutex_unlock 754d50`. W tym wydaniu korzystają z SRW przy `clock+0x9d8`.
3. Sprawdź, czy początek zegara pod `+0x1248` nadal oznacza 64-bitową liczbę nanosekund. Zweryfikuj pauzę `+0x1250`, stop `+0x1268` i sposób obliczania celu symulacji po wznowieniu. Kontrola tempa pomija przerwy powyżej 100 ms.
4. Jeżeli nie ma potwierdzenia tych zależności, pozostaw nową kompilację poza profilem. Nie przenoś samej sumy SHA-256. Komendy zmiany długości doby i biegu bohatera mają inny zakres.

## Procedura wydania

1. Zachowaj obecną mapę i odczytaj wynik porównania. Na nowym pliku kod zakończenia 1 oznacza, że nie został dopuszczony albo istnieją różnice. Raport nie odblokowuje wtyczek.
2. Porównaj procedury w REA z poprzednimi zapisami analiz interakcji, świata i symulacji. Dla okna i pauzy zweryfikuj zachowanie na nowej wersji. Adresy tabeli pochodzą z symboli lokalnego EXE i analiz REA.
3. Po potwierdzeniu pól popraw profil, struktury i odpowiednie testy. Do utworzenia propozycji nowej tabeli użyj `python -B compare_adanos.py ścieżka_do_exe --export nowa.tsv`. Eksport wymaga jednoznacznego dopasowania każdej nazwy i wolnej nazwy pliku. Zmiany nazw opracuj w REA. Po przeglądzie zaktualizuj `functions.tsv` i tę mapę.
4. Uruchom `python -B -m unittest -v test_compare_adanos`, `.\build.ps1` i `.\integration.ps1 -GameRoot 'D:\Gry\Gothic 3'`. Test mapy używa lokalnego indeksu. Po zmianie danych odśwież go przez `Prepare-Index.cmd`.
5. Przy zamkniętej grze zaktualizuj Core i wtyczki. Po wejściu do gry sprawdź oba logi oraz próby z tabeli. Zachowaj informację, które wyniki pochodzą z testów poza grą.

Generator dopisków reputacji pracuje na archiwach danych G3 poza procesem Adanosa. Ma własne sprawdzanie układu archiwów i nie używa profilu pamięci silnika.
