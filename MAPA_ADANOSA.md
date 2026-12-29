# Adanos 1.3.1 · mapa funkcji i aktualizacja wtyczek

**Punkt odniesienia** to wydanie `1.3.1 (1e5bb572)`, Windows x64, wersja zasobu `1.3.1.0`, 25 343 488 B. SHA-256 pliku `adanos.exe` wynosi `39abd3fa9f0986911f644f0a9de4bcfb30f50707ad795a90d65ff9dd78808e7e`. REA potwierdza format PE32+ AMD64 i tożsamość badanego pliku (`ev_f89ce34c9de28c2f…`).

**Po aktualizacji** uruchom w katalogu `Adanos-Core` poniższe polecenia. Oba tylko odczytują pliki.

```powershell
Get-FileHash -LiteralPath "D:\Steam\steamapps\common\Gothic 3\Adanos\adanos.exe"
python -B .\compare_adanos.py
```

Dla innej instalacji zmień ścieżkę w pierwszym poleceniu i podaj plik EXE jako argument drugiego. Porównanie wymaga Pythona i `pefile`.

## Pełny ekran i cienie RT w 1.3.1

- Gdy obszar gry pokrywa monitor, [Hud.h](sdk/Hud.h) pozostawia fokus w grze. Podczas F6 i F7 przekazuje wejście z kolejki okna gry do panelu. Synchroniczny Esc wysyłany przez `PanelPause` nadal dociera do gry. Sprawdź F6, kliknięcia, kółko, F7, Esc i powrót do sterowania w pełnym ekranie oraz w oknie bez ramek.
- W `shaders/world.hlsl` pola `adanosSunMask`, `adanosFogCoverView`, `adanosFogCover`, `adanosGrassPush` i `adanosOpening` występują kolejno. W sesji z „Cieniami z Ray Tracing” cztery pola maski były zerowe. [Reader.h](sdk/Reader.h) szuka również tego wariantu. [World.h](sdk/World.h) sprawdza wtedy parametry 64 warstw mgły i kolejne indeksy tekstur mgły i schronienia. W próbie miały wartości 2129 i 2130, kod sprawdza ich relację.
- Test odczytu `build\Tests.exe --camera PID` przy włączonych cieniach RT wykrył świat, gracza i postacie. Przed zmianą odczytał 0/500 próbek kamery, po zmianie 500/500 i 60 obiektów w promieniu 40 m. Po zmianie wersji silnika powtórz próbę przy obu ustawieniach cieni, również podczas obrotu kamery.

## Gdzie sprawdzić, co działa

| Element | Plik lub punkt wejścia | Co sprawdzić |
|---|---|---|
| Katalog instalacji | Folder z `adanos.exe` | Tutaj trafiają Core, ReShade oraz INI. Poszczególne DLL są w `AdanosPlugins`. Każde repo ma własny `build`. |
| Ładowanie | `adanos.exe` → `dxgi.dll` → `AdanosCore.addon64` → DLL | [Instalacja](README.md). ReShade 6.9.1 x64 z pełną obsługą dodatków, API 21. |
| Rejestracja | `ReShade.log` | Szukaj nazwy pliku, `Registered add-on`, błędów i ewentualnego natychmiastowego wyrejestrowania. Wpis rejestracji poprzedza kontrolę EXE. |
| Zgodność | [AddonHost.h](AddonHost.h), [Version.h](Version.h), [Modules.h](Modules.h) | `AdanosPlugins.log` pokazuje wynik kontroli EXE i osobny wpis dla każdej znalezionej DLL. Porównaj numer API, rozmiar struktury, rolę i profil silnika. |
| VobLocator i ItemMap | [Runtime.h](Runtime.h), [Addon.cpp](Addon.cpp) | Wątek HUD, odczyt świata i pauza należą do Core. Rysowanie jest w `Adanos-VobLocator/VobLocator.h` i `Adanos-ItemMap/ItemMap.h`. |
| Obraz HUD i OBS od 0.1.10 | [Hud.h](sdk/Hud.h) → [HudSurface.h](sdk/HudSurface.h) → [Addon.cpp](Addon.cpp) → [GpuHud.h](GpuHud.h) | GDI+ tworzy obraz BGRA z premnożoną alfą. ReShade wywołuje `present` przed DXGI Present. Sprawdź HWND, format bufora, kolejkę D3D12, sygnały zakończenia i `destroy_swapchain` po zmianie rozdzielczości. FPS 0.1.2 udostępnia tekst przez `GetAdanosFpsTextV1`. |
| FPS i tempo | [Modules.h](Modules.h) → `Adanos-FPS/Plugin.cpp` i `Adanos-TimeMultiplier/Plugin.cpp` | FPS korzysta z `finish_present` (100). Od Core 0.1.12 mnożnik ma dodatkowo `finish_execute_command_list` (101) na wątku okna gry. |
| Wspólne menu | [Controls.h](sdk/Controls.h), [Panels.h](sdk/Panels.h), [Hud.h](sdk/Hud.h) | F6 używa maski zarejestrowanych modułów. Sprawdź [interfejs SDK](sdk/Plugin.h), nawigację po brakujących kartach oraz osobne pliki INI. |
| Zasoby Locatora od 0.1.8 | [G3Archive.h](G3Archive.h) → [LocatorData.h](LocatorData.h), [LocatorWorld.h](LocatorWorld.h) → [Scenery.h](sdk/Scenery.h), [Atlas.h](sdk/Atlas.h) | Sprawdź G3V0, GENOMFLE, szablony v62, pola v30, warstwy modów i DDS. Po starcie porównaj wpis `VobLocator \| Data` w logu. Przy zmianach świata sprawdź początek układu współrzędnych, pulpity i ściany. |
| Zasoby mapy od 0.1.9 | [LocatorData.h](LocatorData.h), [LocatorWorld.h](LocatorWorld.h), [MapTerrain.h](MapTerrain.h) i [Runtime.h](Runtime.h) | Przy zainstalowanej mapie sprawdź wpis `ItemMap \| Data`. Obraz `g3_map_world` i dane obiektów pochodzą z archiwów gry. Po PPM na wolnym miejscu Core odczytuje wysokość z trójkątów `_landscape_cell_*.xnvmsh` w `_compiledMesh`. Sprawdź początek układu współrzędnych i kierunek normalnych. |

[AdanosProfile.h](sdk/AdanosProfile.h) zawiera identyfikator EXE i przesunięcia. Inny rozmiar, inny SHA-256 lub błąd odczytu blokuje ładowanie wtyczek. Limit odczytu wynosi 128 MiB. Zmiana profilu wymaga przebudowania wszystkich DLL z nowym SDK.

## Jak odczytać mapę funkcji

[functions.tsv](functions.tsv) zawiera **57 funkcji** z grupą, nazwą, RVA, sumą zakresu kodu i pełnym symbolem COFF. Kolumny można filtrować w edytorze arkuszy. Dla tej kompilacji baza obrazu w REA wynosi `0x140000000`. Przykład dla zegara to `0x140000000 + 0x412c90 = 0x140412c90`. RVA jest przesunięciem względem obrazu EXE. Pola `App+…` poniżej są przesunięciami w obiekcie w pamięci. Wtyczki nie wywołują funkcji po tych RVA.

[compare_adanos.py](compare_adanos.py) szuka pełnych nazw COFF i porównuje zakresy opisane przez katalog wyjątków PE x64. W bazie 48 funkcji ma taki zakres. Dla 9 znamy tylko adres symbolu. Zakres może obejmować część procedury. Przesunięcie wywołania względnego też potrafi zmienić bajty. Nawet przy zgodności nazw nowy EXE wymaga przeglądu struktur.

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
| Obrysy przedmiotów | [OutlineModels.h](OutlineModels.h), `Adanos-VobLocator/ItemOutline.h`, `GetAdanosItemOutlinesV1` | Dla `kind=2` ten sam indeks w `Interactions.visuals`. W rekordzie 232 B nazwa modelu z sufiksem wariantu jest pod `+0x08`, a macierz 4×4 pod `+0x48`. Translacja `+0x78` pokrywa się z pozycją obiektu. Skala obejmuje przeliczenie cm na m. | Sprawdź leżący miecz, butelkę i liście z alfą XIMG w ruchu oraz po podniesieniu. Przy niezgodnym modelu pozostaje ikona. |
| Pulpity | `findHeroUsePoints 4e09b0`, `heroUsePointNameAt 2d9e90`, `finishHeroUse 08d5a0`, `heroUsePoints 2d8f00`, `GameSimulation::heroUsePoints 3e8520`, `heroUseRefused 0744c0` | `*(*App.simulation + 0x10600) + 0xa70` wskazuje na wektor punktów o rozmiarze rekordu 0x1a8. Typ +0x18 (64 lub 99), pozycja +0xe4, ID +0xf0, ScriptUseFunc +0x158, użyty +0x1a0. Drzewo ID użytych obiektów ma korzeń pod WorldInteraction+0xc18, ID w węźle +0x1c. | F6 → ItemMapa → Skrót otwierania mapy. Otwórz mapę przed i po odczytaniu. W lokalnym indeksie premię mają 22 pulpity alchemii, 13 pradawnej wiedzy i 6 tablic z 98 obiektów. Dopasowanie po pozycji do 0,5 m wymaga potwierdzenia w grze. |
| Skrzynie | `rolledContainer 3611a0`, `container 433230`, `mirror 432590`, `canOpen 42fde0` | Zamek `+0xe2`, stopień `+0xe4`, obecność klucza `+0xfc`, wygenerowanie łupu `+0x104`. Korzeń drzewa `WorldInteraction+0xbe8`. Kluczem jest indeks obiektu. | Skrzynia na klucz, zamki I–III, częściowe i całkowite opróżnienie. |
| NPC | `publishCharacters 40cd60`, `interpolateSnapshots 3e6970`, `fillFocus 0db0d0`, `heroParty 465f40` | Actor 2384 B, Pose 264 B. Nastawienie `Pose+0xb0`, grupa `+0xb1`. Kody 1, 3, 4 interpretujemy jako przyjazny, nieprzychylny i wrogi. Sprawdź semantykę w grze po każdej zmianie. | Rozróżnij drużynę, wroga i neutralnego. Przełącz tułów i pozycję nad głową. |
| Ciała | `focusNameAnchor 091b70`, `updateBodyLoot 07e790`, `bodyInventory 09e270`, `NpcBodies::body 552940` | Core sprawdza bit `0x10` bajtu `state+0x94` przez `Reader::readNpcDeath`. W Ardei ustawiony u 22 postaci z zerowym HP i pusty u 43 z dodatnim HP. `state+0x99` wynosiło zero w obu grupach. Pozycja po upadku `Pose+0xc4`, drzewo ciał `App+0x37b0`. ID węzła pod `+0x20`, wektor stosów `+0x30`, stos 40 B. Brak węzła nie rozstrzyga o pustym ekwipunku. | Sprawdź orka i niewolnika, ciało przed i po zabraniu ostatniego stosu oraz usunięcie celu polowania. Ogłuszeń nie rozróżniamy. |
| Czas | `start 412c90`, wątek `417b00`, `advanceTo 412b60`, `clock 3f7150`, `tick 4115f0` | Patrz niżej. To jedyna ścieżka bezpośrednio zapisująca dane symulacji. | Najpierw ×1, potem krótko ×1,5 na zapisie próbnym. Sprawdź pauzę, dialog, wczytanie i powrót do ×1. |

### Mnożnik czasu wymaga osobnego sprawdzenia

W 1.3.1 `Dx12Renderer::present` wybiera między dwiema ścieżkami prezentacji. W przypadku generowania klatek sprawdź, czy zdarzenie 100 nadal trafia na wątek okna gry. Po 45 ms bez takiego zdarzenia Core może zaktualizować mnożnik po wysłaniu listy poleceń przez `Dx12Renderer::Impl::submitFrame`. Zdarzenia z obcych wątków nie zmieniają mnożnika. Odstęp między aktualizacjami wynosi co najmniej 4 ms. Podstawą obliczeń pozostaje czas rzeczywisty. Dodatkowe zdarzenia nie zwiększają wyniku FPS.

Do sprawdzenia w grze pozostają FSR ×2, powrót do zwykłego renderowania, przełączenie tempa klawiszem i przez F6. W `AdanosPlugins.log` wpis `TimeMultiplier | submit | x2` oznacza wybranie ścieżki zapasowej i zgłoszenie mnożnika ×2 przez moduł. Faktyczne tempo potwierdź przez pomiar czasu tego samego ruchu w grze.

1. Zweryfikuj `App+0xfc0` → symulacja, `simulation+0x107f8` → uchwyt wątku oraz `simulation+0x10800` → zegar.
2. Porównaj implementacje blokady `__libcpp_mutex_trylock 754d30` oraz `__libcpp_mutex_unlock 754d50`. W tym wydaniu korzystają z SRW przy `clock+0x9d8`.
3. Sprawdź, czy początek zegara pod `+0x1248` nadal oznacza 64-bitową liczbę nanosekund. Zweryfikuj pauzę `+0x1250`, stop `+0x1268` i sposób obliczania celu symulacji po wznowieniu. Kontrola tempa pomija przerwy powyżej 100 ms.
4. Jeżeli nie ma potwierdzenia tych zależności, pozostaw nową kompilację poza profilem. Nie przenoś samej sumy SHA-256. Komendy zmiany długości doby i biegu bohatera mają inny zakres.

## ExperienceBar od Core 0.1.4

Analiza statyczna wersji 1.3.1 i test sztucznego stanu wskazują na `*(App + 0x2F38) + 0x5E8` jako początek PlayerProgress. Zweryfikuj w `App::heroStats` i `heroSheet` trzy liczby int32 pod +0 (łączne XP), +8 (poziom L) i +12 (dostępne PN). Porównaj zapis w `giveExperience` i odjęcie kosztu nauki w `endTeachInfo`. W `nextLevelExperience` sprawdź ręcznie próg 250 × (L + 1) × (L + 2). Brak zakresu COFF dla tej funkcji uniemożliwia wykrycie zmiany wzoru wyłącznie przez skrót.

[Reader.h](sdk/Reader.h) sprawdza właściciela i stan świata podczas odczytu. [Runtime.h](Runtime.h) próbkuje XP co 125 ms lub co 75 ms z paskami bohatera lub co 25 ms z HP celu, również bez kamery. [Hud.h](sdk/Hud.h) odświeża prostokąt osobno od ikon. Wtyczka liczy progi i rysuje pasek. Domyślne położenie wynika z wymiarów okna, ze skalą wzorowaną na `interfaceScale`. Po zmianach HUD sprawdź `buildHudStatus` i `quickslotBar`. Test w grze obejmuje porównanie z kartą bohatera, awans, naukę, zmianę zapisu, Y, F6, F7 i zmianę skali.

## AutoQuickLoot od Core 0.1.11

Od Core 0.1.13 mechanizm w Modules.h obsługuje AutoQuickLoot i TimeMultiplier w finish_present, a po 45 ms bez prezentacji na wątku gry także w finish_execute_command_list. Tylko wątek okna może wywołać moduł. Dodatkowe wywołania w ciągu 4 ms są scalane. Automat ma własny odstęp 500 ms. AdanosPlugins.log zapisuje zmianę stanu, źródło wywołania i wynik również przy wyłączonym komunikacie. Odczyt i interakcja muszą odbywać się na wątku właściciela aktywnego okna z potwierdzonym App. Przed aktualizacją sprawdź grupę Loot w `functions.tsv` razem z grupami Obiekty, NPC i Ciala.

| Obszar | Co sprawdzić w kolejnej kompilacji |
|---|---|
| Stan bohatera | `App+1458h` wskazuje na opublikowany stan. `publishHero` ustawia przemianę +23Ch, ID +240h, obserwację +244h i walkę +260h. Ręce to napis libc++ pod App+1540h. Sprawdź też blokady +1288h, +12C8h i +12E8h oraz menu i życie. |
| Widoczność | `focusSight` przyjmuje dwa Vec3 w metrach i 21 bajtów opcjonalnego EntityId. Wymaga działającej fizyki pod App+FE8h. |
| Przedmioty | `quickLootObject` przyjmuje adres pary indeksu i odległości. `use` kieruje żądanie do reguł gry. Sprawdź usunięcie ze świata +2Ch, stos i reakcję NPC. |
| Ciała | `collectFocusCharacters` bada pozę +B2h i przekazuje +DAh do `bodyInventory`. Sprawdź limit ID pod Simulation+8138h, strony pod +130h po 256 wpisów o rozmiarze 128h, nazwę +8 i argumenty `quickLootBody`. |
| Świadkowie | `perceivesTake` ustala, czy NPC dostrzega podnoszenie. `mindsTheft` ocenia dodatkowo konkretną sytuację. Lista pod +248h służy m.in. do oceny skrzyń. Moduł wykorzystuje sygnał +244h i wyjątek typu 17. |

**Korekta AutoQuickLoot 0.1.1 na 1.3.1 (1e5bb572).** Wersję potwierdzono przez REA (ev_f89ce34c9de2), instrukcje przez Capstone. GameSimulation::heroKnockedOut przy 0x3EE6C0 oczekuje miejsca na wynik w RCX i obiektu w RDX. Wywołujący przy 0x133934 sprawdza flagę obecności pod +8. Dawna deklaracja bool(simulation) była błędna. Zarówno ten akcesor, jak i heroDead przy 0x3ED850 wywołują __libcpp_thread_isnull dla simulation+0x107F8 i mogą rzucić wyjątek przy pracującym wątku symulacji. Moduł nie wywołuje już tych akcesorów. Sprawdza zachowawczo bajty +0x944 i +0xA6B pod stanem wskazanym przez simulation+0x10600 oraz weryfikuje powtórnie wskaźnik stanu. Brak spójnego odczytu blokuje zbieranie. Przy aktualizacji silnika zweryfikować ponownie oba pola i warunki w grze. Poprzedni log potwierdził załadowanie DLL, nie pozwala ustalić dokładnej przyczyny pojedynczej pominiętej próby.

Próby w grze obejmują pojedynczy przedmiot, ciało przed i po opróżnieniu, widok przez ścianę, NPC przy cudzej rzeczy, walkę, przemianę, okna F6/F7 i zmianę zapisu.

## HP wskazanej postaci od Core 0.1.16 i UIUtilities 0.1.1

W Adanosie 1.3.1 (1e5bb572) x64 `App::fillFocus` (RVA 0xDB0D0) korzysta z ID pod `App+0x1B20` i flagi obecności pod `+0x1B24`. `GameSimulation::publishCharacters` (RVA 0x40CD60) oblicza proporcję na podstawie pól aktora. Wektor zaczyna się pod `simulation+0x10278`, element ma 0x950 bajtów. Maksymalne HP jest pod `+0x700`, a bieżące pod `+0x710` (int32). Pod Ardeą dla Gorna (ID 1421) odczytano 1000/1000 i 993/1000. Flaga `active` była początkowo zerowa mimo wskazania postaci. Odczyt uwzględnia śmierć, ponownie sprawdza tablicę i ID celu.

`Interface::buildHudStatus` (RVA 0x574B90) używa slotu `Focus`. `IDC_VIEW_BAR_FOCUS_2` ma zakotwiczenie 4 u góry pośrodku i prostokąt 411,10,612,28 w gui.mod lub 411,10,612,29 w gui.pak. Przyjęty środek dla 1024×768 to (511,5 / 19,25). Testy offline sprawdzają pojawienie się i wyczyszczenie pikseli. Ostateczne dopasowanie do natywnego HUD wymaga oceny w grze, zwłaszcza przy zmienionej skali.

## UIUtilities i przesuwanie pasków od Core 0.1.7

**Dane liczbowe.** REA potwierdziła plik 1.3.1 x64 zgodny z profilem (`ev_f89ce34c9de28c2fb09d97ebe88cf5f20fbbe5a13f82a6dc44b82e113659493f`). Analiza symboli COFF i instrukcji Capstone w `App::fillHudState` (RVA 0x0DAC50) pokazuje trzy pary int32 odczytywane od App+0x15B0. Kolejno są to HP +0x15B0/+0x15B4, wytrzymałość +0x15B8/+0x15BC i mana +0x15C0/+0x15C4. Każda para zawiera stan i maksimum. Ułamki trafiają do InterfaceState+0x14, +0x1C i +0x24. Przy App+0xB54 równym 1 silnik może użyć innych proporcji wizualnych z +0xB48…+0xB50. Wtyczka zawsze pokazuje liczby bohatera. Sprawdzić na żywo przy obrażeniach, biegu, czarach i zmianie maksymalnych wartości.

**Położenie.** `Interface::buildVitals` (0x574670) odszukuje Health, Endurance i Mana. `Frame::slot` (0x57E850) pobiera zakotwiczenie i prostokąt, `ui::place` (0x567F10) przelicza współrzędne, a `Painter::bar` (0x57E9F0) rysuje pasek. Źródłem obu zbadanych układów są okna IDC_VIEW_BAR_*_2 w pliku G3.gui.res. Dla skali odniesienia 1024×768 poniższa tabela podaje wartości GUI.Window.Placement.

| Archiwum | GUI.Window.Anchor | Health | Endurance | Mana |
|---|---|---|---|---|
| gui.mod | 8, dół i środek | 16,742,217,760 | 412,742,613,760 | 807,742,1008,760 |
| gui.pak | 10, dół i prawa | 807,688,1008,707 | 807,708,1008,727 | 807,728,1008,747 |

Współrzędne pochodzą z odczytu lokalnych archiwów przez klasę Pak. Przeliczenie współrzędnych etykiet pasuje do zrzutów 2560×1440. Wymaga potwierdzenia w innych skalach i z ustawieniami szerokości HUD.

**Możliwość przesuwania oryginałów.** Najprostszy wariant do zbadania to generator osobnego archiwum z lokalnej, obowiązującej wersji G3.gui.res. Zmienić wyłącznie GUI.Window.Placement oraz ewentualnie GUI.Window.Anchor trzech okien, zsynchronizować współrzędne napisów i sprawdzić priorytet archiwów po restarcie. Wspólny katalog Data wpływa też na klasyczne G3. Gotowa kopia całego zasobu może zasłonić zmiany innych modów. Dla zmian w czasie rzeczywistym trzeba dodatkowo ustalić właściciela aktywnych zasobów UI, moment ich odświeżenia i właściwy wątek. W wersji 0.1.0 zmieniane są wyłącznie napisy. Nie wprowadzono żadnej zmiany w archiwach gry.

## Procedura wydania

1. Zachowaj obecną mapę i odczytaj wynik porównania. Na nowym pliku kod zakończenia 1 oznacza, że nie został dopuszczony albo istnieją różnice. Raport nie odblokowuje wtyczek.
2. Porównaj procedury w REA z poprzednimi zapisami analiz interakcji, świata i symulacji. Dla okna i pauzy zweryfikuj zachowanie na nowej wersji. Adresy tabeli pochodzą z symboli lokalnego EXE i analiz REA.
3. Po potwierdzeniu pól popraw profil, struktury i odpowiednie testy. Do utworzenia propozycji nowej tabeli użyj `python -B compare_adanos.py ścieżka_do_exe --export nowa.tsv`. Eksport wymaga jednoznacznego dopasowania każdej nazwy i wolnej nazwy pliku. Zmiany nazw opracuj w REA. Po przeglądzie zaktualizuj `functions.tsv` i tę mapę.
4. Uruchom `python -B -m unittest -v test_compare_adanos`, `.\build.ps1` i `.\integration.ps1 -GameRoot 'D:\Gry\Gothic 3'`. Testy odczytują archiwa z instalacji. Sprawdź osobno widok z obrazem mapy i z siatką.
5. Przy zamkniętej grze zaktualizuj Core i wtyczki. Po wejściu do gry sprawdź oba logi oraz próby z tabeli. Zachowaj informację, które wyniki pochodzą z testów poza grą.

Generator dopisków reputacji pracuje na archiwach danych G3 poza procesem Adanosa. Ma własne sprawdzanie układu archiwów i nie używa profilu pamięci silnika.

## Złoty ślad od Core 0.1.14 i ItemMap 0.1.4

- Moduł ItemMap udostępnia opcjonalny eksport GetAdanosTrailV1. Modules.h pobiera go przy ładowaniu mapy i zatrzymuje wątek przez clear(true) przed FreeLibrary. Bez eksportu Core ukrywa przełącznik. Układ PluginV1 pozostaje bez zmian.
- Runtime.h przekazuje kopie pozycji gracza i celu przy aktualizacji postaci. MapTerrain.h ustala wysokość pinezki na pustej mapie. Po zmianie silnika sprawdź także menuState, player, jednostki świata i projekcję Camera.
- Navigation.h korzysta z lokalnego G3NAVMSH v5 i Detour 1.6.0 z DT_POLYREF64. Po zmianie formatu lub profilu postaci porównaj nagłówki i sekcje kafla. Uruchom `.\build.ps1 -GameRoot` z katalogiem zawierającym adanos.exe w repozytorium ItemMap. Następnie uruchom integration.ps1 w Core z katalogiem nadrzędnym Gothic 3 jako GameRoot.
- W grze sprawdź zakręt przy murze, cel na innym piętrze, zmianę celu podczas marszu, przełączenie F6, wczytanie zapisu i zamknięcie gry z aktywnym śladem.
