# Adanos Core 0.1.25

**[Pobierz Core i wtyczki (ZIP)](https://github.com/Bezimienny111/Adanos-Core/blob/main/DOWNLOADS.md#polski)** · **[Download Core and plugins (ZIP)](https://github.com/Bezimienny111/Adanos-Core/blob/main/DOWNLOADS.md#english)**

[Polski](#polski) · [English](#english)

## Polski

> [!WARNING]
> **Masz już ReShade? Pobierz Core bez ReShade.** Zachowaj własne `dxgi.dll`, `ReShade.ini`, presety i folder `reshade-shaders`. Plik INI z Core Full wyłącza efekty graficzne. Jeśli nie wiesz, do czego należy istniejący `dxgi.dll`, nie zastępuj go.
>
> [**Jak zachować presety i włączyć efekty z wtyczkami →**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#reshade-i-presety)

[**🐞 Zgłoś błąd na Discordzie**](https://discord.gg/hP2g4MQS5T) · Podaj nazwę wtyczki i numery wersji gry, Core oraz wtyczki. Opisz, jak odtworzyć problem.

### Nowości w Core 0.1.25

- **ItemMap 0.1.10** obsługuje śledzenie zadań z dziennika. Najedź na aktywne zadanie i naciśnij **Shift + PPM**. Core sprawdza postęp, wybiera kolejny cel i pokazuje tytuł po zamknięciu dziennika. W trybie „Wszystkie” limit dla każdego rodzaju przedmiotu wynosi dwa najbliższe miejsca na brakującą sztukę.
- **F6 → Core → Ramki napisów HUD** zmienia tło i ramki wierszy FPS, diagnostyki, VobLocatora, zadania i AutoLoot. Widoczne wiersze układają się jeden pod drugim. Ustawienie zapisuje się w `AdanosCore.ini` jako `StatusFrames`.
- **VobLocator** rozróżnia żywe postacie i zwłoki na podstawie stanu postaci. Opróżnione ciała można ukryć w ustawieniach.

Przy zamkniętej grze podmień `AdanosCore.addon64` oraz odpowiednie DLL w `AdanosPlugins`. Do nowych funkcji mapy zainstaluj również [ItemMap 0.1.10](https://github.com/Bezimienny111/Adanos-ItemMap/releases/tag/v0.1.10). Zachowaj swoje INI i ReShade.

### Pełny ekran i cienie RT w Core 0.1.24

- **F6 i F7** pozostawiają grę na pierwszym planie. Otwarcie ustawień lub mapy na pełnym ekranie nie wymaga już przełączania gry w tryb okienkowy bez ramek.
- **VobLocator** rozpoznaje kamerę również przy włączonej opcji „Cienie z Ray Tracing”. Po wczytaniu świata wyświetla znaczniki zamiast stale pokazywać „Oczekiwanie na świat gry…”.

Obie poprawki sprawdzono w grze na Adanosie 1.3.1 (1e5bb572).

### Start VobLocatora w Core 0.1.23

W lewym górnym rogu widać, kiedy Core skanuje dane świata, wczytuje teren dla ItemMapy lub czeka na dane z gry. Jeśli znaczniki NPC są włączone, może się też pojawić „Wyszukiwanie NPC…”. Po zakończeniu wraca zwykły licznik. Komunikaty można wyłączyć razem z licznikiem w F6 → VobLocator → Licznik w rogu.

### Wykrywanie NPC w Core 0.1.22

VobLocator uwzględnia bieżące pozycje NPC również wtedy, gdy gra pokazuje postać z flagą `active=0`. Core korzysta z tej samej tabeli co pasek HP celu. Nadal obowiązują filtry kategorii, zasięg i zasłanianie. Pierwsze wykrycie takich żywych postaci w sesji zapisuje w `AdanosPlugins.log` jako `VobLocator | live NPCs with active=0 before filters`. Liczba dotyczy kandydatów przed filtrowaniem.

### Język w Core 0.1.21

Naciśnij **F6** i kliknij **Auto**, **PL** lub **EN** w nagłówku dowolnej zakładki. Język menu, mapy i komunikatów zmienia się od razu. Core zapisuje wybór w `AdanosCore.ini`. Zmiana dotyczy wtyczek. Język gry i dubbing pozostają bez zmian.

Przy starcie tryb `Auto` sprawdza kolejno ustawienie `text-language` w sekcji `[Audio]` pliku `Dokumenty/Adanos/Settings.ini`, `SubtitleLanguage` w sekcji `[Options.Audio]` pliku `Dokumenty/gothic3/UserOptions.ini` oraz `Text` w sekcji `[Language]` pliku `Gothic 3/Ini/ge3.ini`. Dla polskich tekstów wybiera język polski. W pozostałych przypadkach wybiera angielski. Ten sam wybór obowiązuje dla nazw przedmiotów z tabeli tekstów gry.

Jeśli wolisz ręczną konfigurację, w pliku `AdanosCore.ini` obok `adanos.exe` ustaw `Language=Polish` albo `Language=English` w sekcji `[General]` i uruchom grę ponownie. Wartość `Auto` przywraca wykrywanie. Wybrany język znajdziesz w `AdanosPlugins.log`. Dla pełnego tłumaczenia zaktualizuj również DLL używanych wtyczek.

Wspólna biblioteka dla Adanosa 1.3.1 (1e5bb572) na Windows x64. Wymaga ReShade 6.9.1 x64 z pełną obsługą dodatków i środowiska Microsoft Visual C++ 2015–2022 x64. Core sprawdza plik gry, ładuje dostępne DLL i udostępnia menu F6.

## Instalacja gracza

1. Zamknij grę. Wszystkie paczki rozpakowuj do folderu z `adanos.exe`. Zainstaluj tylko jeden wariant Core.
2. **Masz już zgodny ReShade?** Użyj zwykłego **Core**. **Nie masz ReShade ani innego pliku `dxgi.dll`?** Użyj **Core Full** i skopiuj `dxgi.dll` i `ReShade.ini` z podfolderu `ReShade` obok `adanos.exe`. Jeżeli chcesz korzystać z efektów graficznych, przeczytaj [ReShade i presety](#reshade-i-presety).
3. Przy przejściu z dawnego wydania wyłącz `VobLocator.addon64` i `AdanosFPS.addon64` przez dopisanie `.off` do nazw. Zachowaj `VobLocator.ini` oraz `VobLocator.dat`. Nie uruchamiaj dodatkowego programu VobLocator.exe.
4. Rozpakuj wybrane wtyczki. Powinny trafić do `AdanosPlugins`. Core obsługuje VobLocator, ItemMap, AdanosFPS, TimeMultiplier, ExperienceBar, UIUtilities i AutoQuickLoot. Instaluj DLL tylko z zaufanego źródła. Pliki z końcówką `.ini.example` pokazują wartości domyślne. F6 zapisuje zmiany obok pliku gry.
5. **ItemMapa i VobLocator** działają niezależnie od siebie. Core odczytuje dane przy starcie gry, bez Pythona i `VobLocator.dat`. Jeśli masz stary indeks, możesz go zachować na wypadek powrotu do wcześniejszej wersji. Od Core 0.1.14 i ItemMap 0.1.4 w F6 → ItemMapa możesz wyłączyć lub włączyć złoty ślad do celu wybranego PPM.
6. Uruchom grę jak zwykle. **F6** otwiera ustawienia, **Tab** zmienia zakładkę, **Esc** zamyka okno lub anuluje przypisywanie klawisza. Menu otwiera się przy co najmniej jednej zgodnej DLL. Menu i mapa proszą grę o pauzę. Potwierdzenie pojawia się w stopce. Ctrl+Shift+End zatrzymuje moduły do ponownego uruchomienia gry.

Aby wyłączyć moduł, przy zamkniętej grze zmień nazwę jego DLL, dopisując `.off`. Analogicznie wyłączysz cały zestaw przez zmianę nazwy `AdanosCore.addon64`. W razie problemów sprawdź `ReShade.log` i `AdanosPlugins.log`. Nieznany plik EXE blokuje uruchomienie modułów. Błąd weryfikacji interfejsu pojedynczej DLL pomija tylko ten moduł.

### ReShade i presety

1. **Zamknij grę** i zrób kopię plików ReShade, presetów i folderu `reshade-shaders` poza katalogiem gry.
2. **Masz już ReShade 6.9.1 x64 z pełną obsługą dodatków** (*full add-on support*)? Rozpakuj zwykły **Core** obok `adanos.exe`. Zachowaj własne efekty i konfigurację.
3. **Masz standardową wersję ReShade lub chcesz zacząć używać efektów?** Zainstaluj wariant *full add-on support* dla `adanos.exe` i DirectX 12, korzystając z [instalatora ReShade](https://reshade.me/). Zachowaj dotychczasowe ustawienia i wybierz potrzebne pakiety shaderów. Następnie użyj zwykłego **Core**. Sprawdziliśmy wersję 6.9.1 x64. Jeśli masz już tę wersję z Core Full, przejdź do punktu 4.
4. **Masz Core Full i nie widzisz efektów?** Dostarczony `ReShade.ini` ogranicza działanie ReShade do dodatków. Przy zamkniętej grze przywróć własny plik INI z kopii albo usuń tylko wpis `MaxEffectRuntimes=0` z sekcji `[INSTALL]`. Jeśli efekt wymaga głębi, sprawdź też, czy **Generic Depth** jest włączony w zakładce **Add-ons**. Sama paczka Core Full nie zawiera shaderów ani presetów.
5. Rozpakuj co najmniej jedną wtyczkę do folderu gry. Po restarcie otwórz menu ReShade (domyślnie **Home**), wybierz preset i sprawdź **Add-ons → Adanos Core**. **F6** otwiera ustawienia wtyczek. Jeśli masz ten sam skrót w ReShade, zmień go tam.

Jeśli Core się nie ładuje, sprawdź `ReShade.log` i `AdanosPlugins.log`. Przy własnej ścieżce **Add-on search path** umieść w niej tylko jedną kopię `AdanosCore.addon64`. Folder `AdanosPlugins` pozostaje obok `adanos.exe`.

## Mnożnik czasu i generowanie klatek w Core 0.1.12

Jeśli gra wyświetla klatki na innym wątku, Core może też obsłużyć TimeMultiplier podczas wysyłania poleceń graficznych z wątku gry. Zmiana działa automatycznie. Zachowaj dotychczasową DLL TimeMultiplier, skrót i ustawienia grafiki. W `AdanosPlugins.log` wpisy `TimeMultiplier` wskazują tryb `present` lub `submit` i wybrany mnożnik.

## AutoQuickLoot w Core 0.1.13

Użyj AutoQuickLoot 0.1.1. Moduł dostaje wywołania również przy generowaniu klatek. Zmiany stanu i przyczyny blokad trafiają do AdanosPlugins.log.

Po zainstalowaniu AutoQuickLoot wybierz **F6 → Loot**. Średnik zbiera raz, a Shift + średnik przełącza automat. Zbieranie zmienia ekwipunek i stan świata. Pierwszą próbę wykonaj na zapisie testowym. Pozostałe moduły API 1 zachowują dotychczasowe ustawienia.

## Rozmiar ikon i śladu w Core 0.1.19

Z ItemMap 0.1.7 w **F6 → ItemMapa** można ustawić rozmiar ikon mapy, wielkość złotych punktów i długość widocznego odcinka trasy. Wtyczka udostępnia ustawienia przez `GetAdanosMapDisplayV1`. Przy starszej DLL pozostaje dotychczasowe menu.

## Ramki VobLocator w Core 0.1.18

Z VobLocatorem 0.1.2 w **F6 → VobLocator → Styl ramek** wybierzesz cienką linię, narożniki lub ramki klasyczne. Wtyczka udostępnia opcję przez `GetAdanosFrameStyleV1`. Przy starszej wersji DLL Core ukrywa ten wiersz. Układ struktur API 1 pozostał bez zmian.

## Złoty ślad w Core 0.1.17

Z ItemMap 0.1.5 w DX12 wszystkie punkty śladu są rysowane razem według bieżącej kamery. Animacja korzysta z zegara o wysokiej rozdzielczości. W logu dostępność tej funkcji potwierdza wpis „ItemMap | DX12 trail projection available”. Nakładka okienkowa korzysta z GDI+. Widoczność śladu zmienisz w F6 → ItemMapa → Złoty ślad do celu.

## Płynność HUD i zdrowie celu w Core 0.1.16

W DX12 Core używa ponownie grafiki ikon, dopóki ich wygląd się nie zmieni. Pozycje nadal oblicza przy prezentacji każdej klatki w trybie Kamera. Gdy jednocześnie zmienią się HP celu i bohatera, Core przesyła osobno zmienione pasy obrazu. Po wyłączeniu Locatora statyczne liczby nie wymagają ciągłego odmalowywania.

Z UIUtilities 0.1.1 opcja **F6 → UI → HP wskazanej postaci** pokazuje bieżące i maksymalne HP na górnym pasku. Jest domyślnie włączona. W logu dostępność funkcji potwierdza wpis `UIUtilities | NPC health available`. Starsze UIUtilities zachowują trzy liczniki bohatera.

## Płynność ikon w Core 0.1.15

Z VobLocatorem 0.1.1 i opcją **Odświeżanie ikon → Kamera** Core przelicza współrzędne ikon w DirectX 12 tuż przed prezentacją klatki. Odczytuje wtedy widok i sprawdza aktualne pozycje postaci po identyfikatorze. Gdy odczyt jest niedostępny, korzysta z ostatniej poprawnej kamery i pozycji przygotowanych przez Locator. Tryb obsługuje do 256 ikon w kadrze. Dalsze ikony, opcja Monitor i nakładka okienkowa korzystają z poprzedniego sposobu rysowania.

W logu wpis `VobLocator | DX12 camera projection available` oznacza zgodność obu modułów. Sprawdź również `HUD | output D3D12`, aby potwierdzić aktywne wyjście. Przy generowaniu klatek położenie zależy od tego, jakie dane kamery udostępnia silnik w momencie prezentacji.

## Nagrywanie HUD-u w Core 0.1.10

Core domyślnie nakłada na klatkę Direct3D 12 ikony, cel podróży, XP, wartości pasków oraz panele F6 i F7. Do nagrywania licznika i statystyk sprzętu zainstaluj też **AdanosFPS 0.1.2**. Starsza DLL FPS wyświetla licznik we własnym oknie. Podczas pracy z menu Core zachowuje prawie przezroczyste okno do obsługi myszy i klawiatury.

W OBS wybierz [Przechwytywanie gry](https://obsproject.com/kb/game-capture-source) i wskaż `adanos.exe`. Nagraj krótki fragment z ikonami oraz otwartą mapą i obejrzyj plik. Jeśli widać tylko grę, sprawdź opcję przechwytywania nakładek innych firm. Kolejność przechwytywania zależy od konfiguracji. Wpis `HUD | D3D12 first frame submitted` w `AdanosPlugins.log` potwierdza przekazanie poleceń do kolejki GPU. Widoczność w OBS potwierdza nagranie.

Obsługiwane są bufory SDR RGBA8 i BGRA8 UNORM. Przy niedostępnym renderowaniu DX12, błędzie inicjalizacji lub dłuższej przerwie w prezentacji klatek Core może wrócić do okna Windows. Wtedy OBS może wymagać przechwytywania ekranu. Aby wymusić poprzedni tryb, w pliku `AdanosCore.ini` obok `adanos.exe` ustaw poniższą opcję i uruchom grę ponownie. Wartość `1` przywraca tryb domyślny.

```ini
[HUD]
DirectX12=0
```

## ItemMapa i VobLocator w wydaniu 0.1.9

Użyj ItemMap 0.1.2 lub VobLocator 0.1.0 albo obu wtyczek. Core odczytuje z katalogu `Data` szablony przedmiotów, polskie nazwy, położenie ikon w atlasie i pulpity. Dla Locatora przygotowuje też przybliżony kształt budynków. Po zmianie modów uruchom ponownie grę. W `AdanosPlugins.log` wpis `ItemMap | Data` lub `VobLocator | Data` podaje liczbę odczytanych danych i czas przygotowania. Klucze ikon i nazw obejmują też identyfikatory szablonów.

Przy aktywnej ItemMapie Core zapamiętuje granice fragmentów terenu z archiwów `_compiledMesh`. Po kliknięciu PPM na pustym miejscu czyta pasujące fragmenty i wybiera najwyższą powierzchnię terenu. Cel na przedmiocie zachowuje wysokość obiektu.

## UIUtilities w wydaniu 0.1.7

Z UIUtilities 0.1.0 wybierz **F6 → UI**. Każdy z trzech liczników HP, wytrzymałości i many możesz wyłączyć, umieścić w pasku lub nad nim. Układ poziomy odpowiada trzem paskom w rzędzie u dołu, pionowy odpowiada grupie po prawej. Zmienia się położenie napisów. Opcje zapisują się w `UIUtilities.ini`. Moduł nie wymaga indeksu ani ExperienceBar.

## Tryb licznika XP w wydaniu 0.1.6

Z ExperienceBar 0.1.2 w **F6 → XP → Tryb licznika XP** można wybrać „Łącznie” lub „Od awansu”. Przy braku klucza `PerLevel` w `ExperienceBar.ini` obowiązuje „Łącznie”. Opcja pojawia się po wykryciu eksportu `GetAdanosXpModeV1`.

## Długość paska XP w wydaniu 0.1.5

Z ExperienceBar 0.1.1 opcja **F6 → XP → Długość paska** reguluje szerokość od 25% do 200%. Domyślne 100% zachowuje poprzedni wygląd. Core wykrywa opcjonalny eksport `GetAdanosXpLengthV1`. Z ExperienceBar 0.1.0 menu zachowuje poprzedni zestaw opcji.

## ExperienceBar w wydaniu 0.1.4

Zainstaluj ExperienceBar 0.1.0, aby włączyć **F6 → XP**. Opcje paska, poziomu, PN, doświadczenia i położenia trafiają do `ExperienceBar.ini`. Do samego paska wystarczy Core z ReShade oraz ExperienceBar. Przełącznik Y dotyczy Locatora. Współrzędne X i Y określają pozycję całego zestawu w procentach dostępnego miejsca w oknie.

## ItemMapa w wydaniu 0.1.3

W **F6 → ItemMapa → Skrót otwierania mapy** możesz zmienić domyślny F7. Core zapisuje wybór w `ItemMap.ini`. Do filtrowania pulpitów z premią użyj ItemMap 0.1.1 lub nowszej.

## Kamera w wydaniu 0.1.2

Gdy renderer pozostawia zerowy wektor za macierzą kamery, Core potwierdza jej układ na podstawie kolejnego indeksu tekstury. Poprawka dotyczy wspólnego odczytu dla VobLocator i ItemMap. Wystarczy zaktualizować `AdanosCore.addon64` przy zamkniętej grze. Do sprawdzenia działającej sesji po kompilacji testów służy `.\build\Tests.exe --camera PID`. Ten tryb odczytuje 500 próbek z obsługiwanego Adanosa bez zmieniania jego stanu.

## Opcjonalne liczniki w F6

Od wersji 0.1.1 Core wykrywa dodatkowy eksport `GetAdanosMetricsV1` w AdanosFPS.dll. Odczytuje z AdanosFPS.ini ustawienia RAM, VRAM, CPU i GPU. Cztery najmłodsze bity maski odpowiadają tym opcjom w podanej kolejności. Maskę obsługuje wyłącznie wątek HUD. Z licznikiem 0.1.0 pozostaje dostępne przełączanie FPS. Układ struktur API 1 jest zachowany.

## Budowanie

Wymagany jest MSVC 2022 x64 z Windows SDK. Uruchom w PowerShell ` .\build.ps1` albo `.\release.ps1`. Pierwszy skrypt kompiluje Core i testy rejestracji, drugi przygotowuje też ZIP Core i SDK. Opcjonalny argument `-ReShade 'ścieżka\ReShade64.dll'` tworzy dodatkowy wariant Full po sprawdzeniu SHA-256. Wyniki trafiają do `dist`. Źródłem biblioteki jest [ReShade](https://reshade.me/). [Licencja ReShade](third_party/ReShade-LICENSE.md) dotyczy tej biblioteki.

Plik `sdk/Plugin.h` definiuje GetAdanosPluginV1. Eksport ma nazwę C, a przekazywane struktury używają ABI C++ MSVC x64, C++20 i /MD. Zgodność wymaga użycia tego samego wydania SDK. Przy niezgodnej zmianie struktur lub sygnatur zmień numer ABI i eksport, odśwież SDK oraz przebuduj moduły. Core rozpoznaje ustalone nazwy DLL w Modules.h. Dodanie nowego typu wymaga jego obsługi w Core. Moduły mogą dostawać niezależne poprawki w ramach zgodnego API i profilu EXE.

Pierwsza kompilacja pobiera [zlib 1.4](https://zlib.net/) i [nagłówki ReShade 6.9.1](https://github.com/crosire/reshade/tree/v6.9.1/include). Skrypty sprawdzają SHA-256 obu archiwów. Do kompilacji offline umieść w katalogu `build` pliki `zlib-1.4.tar.gz` oraz `reshade-6.9.1.zip` z tagu v6.9.1. Test DX12 korzysta z programowego urządzenia WARP i odczytuje piksele po nałożeniu HUD-u.

Testy poza grą wymagają siedmiu repozytoriów modułów DLL obok Core. Użyj `.\integration.ps1 -GameRoot 'D:\Gry\Gothic 3'`. Testy obejmują osobne uruchomienie Locatora i ItemMapy, mapę bez podkładu, wysokość terenu oraz współpracę modułów. Po zmianie silnika sprawdź [mapę funkcji](MAPA_ADANOSA.md).

## English

> [!WARNING]
> **Already using ReShade? Download Core without ReShade.** Keep your own `dxgi.dll`, `ReShade.ini`, presets and `reshade-shaders` folder. The INI supplied with Core Full disables graphics effects. If you don't know which program installed `dxgi.dll`, leave it in place.
>
> [**How to keep your presets and use effects with plugins →**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#reshade-and-custom-effects)

[**🐞 Report a bug on Discord**](https://discord.gg/hP2g4MQS5T) · Include your Adanos and Core versions, the plugin name and version, and steps to reproduce the issue.

### What's new in Core 0.1.25

- **ItemMap 0.1.10** supports journal tracking. Hover over a running quest and press **Shift + right-click**. Core checks progress, selects the next target and keeps the title on screen. All mode shows up to two nearby locations per missing unit of each item.
- **F6 → Core → HUD text frames** controls the background and border of FPS, metrics, VobLocator, quest and AutoLoot rows. Visible rows stack automatically. Core saves `StatusFrames` in `AdanosCore.ini`.
- **VobLocator** uses character state to distinguish living NPCs from corpses. You can hide looted bodies.

Close the game, replace `AdanosCore.addon64` and update the relevant DLLs in `AdanosPlugins`. Install [ItemMap 0.1.10](https://github.com/Bezimienny111/Adanos-ItemMap/releases/tag/v0.1.10) for the new map features. Keep your INI files and ReShade setup.

### Fullscreen and ray-traced shadows in Core 0.1.24

- **F6 and F7** keep the game in the foreground. You can open settings or the map in fullscreen without switching to borderless windowed mode.
- **VobLocator** now detects the camera with ray-traced shadows enabled. Once the world loads, markers appear instead of a persistent “Waiting for game world…” message.

Both fixes were verified in-game on Adanos 1.3.1 (1e5bb572).

### VobLocator startup in Core 0.1.23

The upper-left corner shows when Core is scanning world data, loading terrain for ItemMap or waiting for the game world. With NPC markers enabled, you may also see “Finding NPCs…”. The normal counter returns when the data is ready. To hide both, turn off F6 → VobLocator → Corner counter.

Core loads Adanos plugins and provides the **F6** settings menu. This build supports Adanos 1.3.1 (1e5bb572) for Windows x64, the Microsoft Visual C++ 2015–2022 x64 runtime and ReShade 6.9.1 x64 with full add-on support.

### Installation

1. Close the game. Open the folder containing `adanos.exe`. Install one edition of Core.
2. **Existing compatible ReShade** — use **Core** and keep your own `dxgi.dll`, `ReShade.ini`, shaders and presets. **Fresh install** — use **Core-Full**. If the game folder has no ReShade installation or other DXGI wrapper, copy `dxgi.dll` and `ReShade.ini` from its ReShade subfolder next to the executable. Never overwrite an existing graphics wrapper or configuration.
3. Check that `AdanosCore.addon64` is next to `adanos.exe`. Disable legacy `VobLocator.addon64` and `AdanosFPS.addon64` by appending `.off`. Keep your INI files. Extract each plugin so its DLL lands in `AdanosPlugins`. Install at least one plugin.
4. Start Adanos normally. Press **F6** to open settings, **Tab** to change plugins and **Esc** to close. Changes are saved beside the game. Check the footer for pause confirmation. **Ctrl + Shift + End** stops the plugins for this session.

### ReShade and custom effects

1. **Close the game** and back up your ReShade files, presets and `reshade-shaders` folder outside the game directory.
2. **Already using ReShade 6.9.1 x64 with full add-on support?** Extract **Core** next to `adanos.exe`. Keep your effects and settings.
3. **Using standard ReShade or setting up effects for the first time?** Use the [ReShade installer](https://reshade.me/) with *full add-on support* for `adanos.exe` and DirectX 12. Keep your settings and select the shader packages you need. Then install **Core**. We tested 6.9.1 x64. If you already have this version from Core Full, go to step 4.
4. **Installed Core Full and missing effects?** Its `ReShade.ini` runs add-ons only. With the game closed, restore your own INI from backup or remove just the `MaxEffectRuntimes=0` entry under `[INSTALL]`. For depth-based effects, also check that **Generic Depth** is enabled in **Add-ons**. Core Full does not include shaders or presets.
5. Extract at least one plugin into the game folder. Restart the game, open ReShade (default **Home**), select your preset and check **Add-ons → Adanos Core**. **F6** opens plugin settings. If ReShade uses the same shortcut, rebind it in ReShade.

If Core fails to load, check `ReShade.log` and `AdanosPlugins.log`. With a custom **Add-on search path**, put a single copy of `AdanosCore.addon64` there. Keep `AdanosPlugins` next to `adanos.exe`.

### NPC detection in Core 0.1.22

VobLocator includes NPCs with a current character pose even when the game reports `active=0`. Core uses the same actor table as the target HP display. Range, category and occlusion settings still apply. The first occurrence per session appears in `AdanosPlugins.log` as `VobLocator | live NPCs with active=0 before filters`. This counts candidates before filtering.

### Language

Press **F6** and click **Auto**, **PL** or **EN** at the top of any tab. The menu, map labels and messages switch immediately. Core saves your choice in `AdanosCore.ini`. This only affects plugins. Game text and voice settings stay unchanged.

Core reads the text language at startup. In **Auto** mode it checks `Documents/Adanos/Settings.ini` (`[Audio]` → `text-language`), then `Documents/gothic3/UserOptions.ini` (`[Options.Audio]` → `SubtitleLanguage`), then `Gothic 3/Ini/ge3.ini` (`[Language]` → `Text`). Polish selects Polish. Other languages and missing settings select English. This also selects the language column for item names in the game's string table.

For manual configuration, change the following setting in `AdanosCore.ini` next to `adanos.exe` and restart the game. The accepted values are `English`, `Polish` and `Auto`. Keep any existing sections.

```ini
[General]
Language=English
```

Update Core and the plugin DLLs together for a consistent translation. Check `AdanosPlugins.log` for the chosen language and each plugin's load status. If F6 does not open, check `ReShade.log` for `AdanosCore.addon64`. Core blocks unrecognized game binaries. To disable one plugin, close the game and append `.off` to its DLL name. To disable the whole set, do the same to `AdanosCore.addon64`.

### Building from source

Use Visual Studio 2022 with the x64 C++ tools and Windows SDK. Run `.\build.ps1` in PowerShell. The build downloads and verifies zlib and the ReShade SDK on first use. Place all seven plugin repositories beside Core and run `.\integration.ps1 -GameRoot 'D:\Games\Gothic 3'` for offline tests. The SDK build exports `SetAdanosLanguageV1` for plugins. Use `tr` for runtime strings and `Localized` for static menu entries.

## Licencja / License

Własny kod projektu udostępniamy na [Mozilla Public License 2.0](https://github.com/Bezimienny111/Adanos-Core/blob/main/LICENSE). [Kod źródłowy](https://github.com/Bezimienny111/Adanos-Core) jest dostępny na GitHubie. Wybierz tag zgodny z numerem wydania.

Original project code is licensed under the [Mozilla Public License 2.0](https://github.com/Bezimienny111/Adanos-Core/blob/main/LICENSE). Get the [source code](https://github.com/Bezimienny111/Adanos-Core) from the tag matching your release.

Zależności zachowują własne licencje. / Third-party components retain their own licenses.

- ReShade 6.9.1 · [BSD-3-Clause](https://github.com/Bezimienny111/Adanos-Core/blob/main/third_party/ReShade-LICENSE.md) · Copyright 2014 Patrick Mours
- ReShade SDK headers · BSD-3-Clause OR MIT · Copyright 2021 Patrick Mours
- zlib 1.4 · [Zlib](https://github.com/Bezimienny111/Adanos-Core/blob/main/third_party/zlib-LICENSE.txt) · Jean-loup Gailly, Mark Adler
