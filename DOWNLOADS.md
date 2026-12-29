# Adanos · Pobieranie / Downloads

[Polski](#polski) · [English](#english)

## Polski

**Adanos 1.3.1 (1e5bb572) · Windows x64** · Zamknij grę przed instalacją. Każdy link poniżej pobiera bezpośrednio plik ZIP.

[**🐞 Zgłoś błąd na Discordzie**](https://discord.gg/hP2g4MQS5T) · Podaj nazwę wtyczki i numery wersji gry, Core oraz wtyczki. Opisz, jak odtworzyć problem.

## 1. Wybierz jeden wariant Core

**Aktualizacja do Core 0.1.25** · Przy zamkniętej grze podmień `AdanosCore.addon64` oraz używane DLL w `AdanosPlugins`. Do nowych funkcji zadań pobierz też **ItemMap 0.1.10**. Dla znaczników postaci zalecamy **VobLocator 0.1.5**. Zachowaj swoje ustawienia INI i dotychczasowe ReShade.

**F6 → Core → Ramki napisów HUD** przełącza ramki i tło dla FPS, diagnostyki, VobLocatora, śledzonego zadania oraz AutoLoot. Wyłączone wiersze zwalniają miejsce dla pozostałych.

> [!WARNING]
> **Masz już ReShade? Pobierz Core bez ReShade.** Zachowaj własne `dxgi.dll`, `ReShade.ini`, presety i folder `reshade-shaders`. Plik INI z Core Full wyłącza efekty graficzne. Jeśli nie wiesz, do czego należy istniejący `dxgi.dll`, nie zastępuj go.
>
> [**Jak zachować presety i włączyć efekty z wtyczkami →**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#reshade-i-presety)

### Core Full 0.1.25

Zawiera Core i ReShade 6.9.1 z obsługą dodatków dla graczy, którzy nie mają jeszcze ReShade ani innego pliku `dxgi.dll` przy grze.

[**Pobierz Adanos-Core-Full-0.1.25.zip**](https://github.com/Bezimienny111/Adanos-Core/releases/download/v0.1.25/Adanos-Core-Full-0.1.25.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#polski)

### Core 0.1.25

Zawiera sam Core dla graczy, którzy mają już ReShade 6.9.1 x64 z pełną obsługą dodatków i chcą zachować swoje ustawienia.

[**Pobierz Adanos-Core-0.1.25.zip**](https://github.com/Bezimienny111/Adanos-Core/releases/download/v0.1.25/Adanos-Core-0.1.25.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#polski)

Rozpakuj wybrany ZIP do folderu z `adanos.exe`. **Tylko dla Core Full przy braku ReShade i pliku `dxgi.dll`** skopiuj jeszcze `dxgi.dll` i `ReShade.ini` z podfolderu `ReShade` obok `adanos.exe`. Jeśli masz już własne pliki ReShade, zachowaj je.

## 2. Pobierz wybrane wtyczki

Wybierz co najmniej jedną wtyczkę. Każdy ZIP rozpakuj do tego samego folderu z `adanos.exe`. Biblioteki DLL trafią do `AdanosPlugins`.

### VobLocator 0.1.5

Pokazuje przedmioty, skrzynie, NPC i ciała w świecie gry. Core 0.1.25 poprawia rozpoznawanie zwłok oznaczanych wcześniej jak żywe postacie. W F6 ustawisz zasięg, wygląd ikon, zasłanianie oraz ukrywanie opróżnionych ciał.

[**Pobierz Adanos-VobLocator-0.1.5.zip**](https://github.com/Bezimienny111/Adanos-VobLocator/releases/download/v0.1.5/Adanos-VobLocator-0.1.5.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-VobLocator/blob/main/README.md#polski)

### ItemMap 0.1.10

Na mapie znajdziesz aktywne zadania, przedmioty misyjne, bossów i smoki, złoża oraz pirackie skarby. PPM wyznacza ręczny cel ze złotym śladem. Ikony przedmiotów na mapie są bez ramek.

**Śledzenie zadań** · Najedź na aktywne zadanie w dzienniku i użyj **Shift + PPM** lub dwukliku. **Shift + U** przełącza śledzenie otwartego wpisu. W **F6 → ItemMapa** zmienisz skrót i wybierzesz najbliższy cel lub wszystkie. Tytuł zostaje na HUD, a cel zmienia się wraz z postępem. Gdy brakuje 3 ziół, mapa pokaże do 6 najbliższych miejsc. Limit jest osobny dla każdego rodzaju przedmiotu.

[**Pobierz Adanos-ItemMap-0.1.10.zip**](https://github.com/Bezimienny111/Adanos-ItemMap/releases/download/v0.1.10/Adanos-ItemMap-0.1.10.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-ItemMap/blob/main/README.md#polski)

### ExperienceBar 0.1.3

Pokazuje poziom bohatera, punkty nauki i pasek postępu do następnego poziomu.

[**Pobierz Adanos-ExperienceBar-0.1.3.zip**](https://github.com/Bezimienny111/Adanos-ExperienceBar/releases/download/v0.1.3/Adanos-ExperienceBar-0.1.3.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-ExperienceBar/blob/main/README.md#polski)

### UIUtilities 0.1.2

Dodaje liczby na paskach zdrowia, many i wytrzymałości bohatera oraz na pasku zdrowia wskazanej postaci.

[**Pobierz Adanos-UIUtilities-0.1.2.zip**](https://github.com/Bezimienny111/Adanos-UIUtilities/releases/download/v0.1.2/Adanos-UIUtilities-0.1.2.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-UIUtilities/blob/main/README.md#polski)

### TimeMultiplier 0.1.1

Pozwala jednym skrótem przełączać tempo gry między normalnym a przyspieszonym do ×2.

[**Pobierz Adanos-TimeMultiplier-0.1.1.zip**](https://github.com/Bezimienny111/Adanos-TimeMultiplier/releases/download/v0.1.1/Adanos-TimeMultiplier-0.1.1.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-TimeMultiplier/blob/main/README.md#polski)

### FPS 0.1.3

Pokazuje FPS i opcjonalnie obciążenie CPU i GPU oraz zużycie RAM i VRAM. W F6 → Core możesz wyłączyć ramkę licznika razem z ramkami pozostałych napisów HUD.

[**Pobierz Adanos-FPS-0.1.3.zip**](https://github.com/Bezimienny111/Adanos-FPS/releases/download/v0.1.3/Adanos-FPS-0.1.3.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-FPS/blob/main/README.md#polski)

### AutoQuickLoot 0.1.2

Zbiera przedmioty z okolicy jednorazowo lub automatycznie według wybranych kategorii i zasięgu. Status AutoLoot pojawia się pod pozostałymi aktywnymi wierszami HUD.

[**Pobierz Adanos-AutoQuickLoot-0.1.2.zip**](https://github.com/Bezimienny111/Adanos-AutoQuickLoot/releases/download/v0.1.2/Adanos-AutoQuickLoot-0.1.2.zip)　·　[📖 **Pełny opis i ustawienia**](https://github.com/Bezimienny111/Adanos-AutoQuickLoot/blob/main/README.md#polski)

## 3. Uruchom grę

Uruchom Adanosa jak zwykle. **F6** otwiera ustawienia, gdzie możesz wybrać **Auto**, **PL** lub **EN**. Domyślnie **Y** przełącza znaczniki, a **F7** otwiera mapę.

## Dla twórców wtyczek

### Adanos SDK 0.1.25

Zawiera nagłówki i skrypty potrzebne wyłącznie do tworzenia własnych wtyczek.

[**Pobierz Adanos-SDK-0.1.25.zip**](https://github.com/Bezimienny111/Adanos-Core/releases/download/v0.1.25/Adanos-SDK-0.1.25.zip)　·　[📖 **Tworzenie wtyczek**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#budowanie)

---

## English

**Adanos 1.3.1 (1e5bb572) · Windows x64** · Close the game before installing. Each link below downloads a ZIP file directly.

[**🐞 Report a bug on Discord**](https://discord.gg/hP2g4MQS5T) · Include your Adanos and Core versions, the plugin name and version, and steps to reproduce the issue.

## 1. Choose one Core package

**Upgrading to Core 0.1.25** · Close the game, replace `AdanosCore.addon64` and update the DLLs you use in `AdanosPlugins`. Install **ItemMap 0.1.10** for quest tracking. We recommend **VobLocator 0.1.5** for character markers. Keep your existing INI files and ReShade setup.

**F6 → Core → HUD text frames** toggles the background and border of FPS, metrics, VobLocator, tracked quest and AutoLoot rows. Hidden rows leave no gaps.

> [!WARNING]
> **Already using ReShade? Download Core without ReShade.** Keep your own `dxgi.dll`, `ReShade.ini`, presets and `reshade-shaders` folder. The INI supplied with Core Full disables graphics effects. If you don't know which program installed `dxgi.dll`, leave it in place.
>
> [**How to keep your presets and use effects with plugins →**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#reshade-and-custom-effects)

### Core Full 0.1.25

Includes Core and ReShade 6.9.1 with full add-on support for players without ReShade or another `dxgi.dll` in the game folder.

[**Download Adanos-Core-Full-0.1.25.zip**](https://github.com/Bezimienny111/Adanos-Core/releases/download/v0.1.25/Adanos-Core-Full-0.1.25.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#english)

### Core 0.1.25

Includes Core alone for players who already use ReShade 6.9.1 x64 with full add-on support and want to keep their settings.

[**Download Adanos-Core-0.1.25.zip**](https://github.com/Bezimienny111/Adanos-Core/releases/download/v0.1.25/Adanos-Core-0.1.25.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#english)

Extract your chosen ZIP into the folder containing `adanos.exe`. **Only for a fresh Full installation with no existing ReShade or DXGI wrapper**, also copy `dxgi.dll` and `ReShade.ini` from the `ReShade` subfolder next to `adanos.exe`. Keep any existing ReShade files.

## 2. Download your plugins

Choose at least one plugin. Extract each ZIP into the same folder as `adanos.exe`. The DLLs go into `AdanosPlugins`.

### VobLocator 0.1.5

Marks items, chests, NPCs and bodies in the world. Core 0.1.25 fixes corpses incorrectly marked as living NPCs. Use F6 to adjust range, icon style and occlusion, or hide looted bodies.

[**Download Adanos-VobLocator-0.1.5.zip**](https://github.com/Bezimienny111/Adanos-VobLocator/releases/download/v0.1.5/Adanos-VobLocator-0.1.5.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-VobLocator/blob/main/README.md#english)

### ItemMap 0.1.10

Filter active quests, mission items, bosses and dragons, ore veins and pirate treasures. Right-click to set a custom destination with a golden trail. Map item icons are borderless.

**Quest tracking** · Hover over a running quest in the journal and press **Shift + right-click** or double-click it. **Shift + U** toggles the open entry. Use **F6 → ItemMap** to change the shortcut and choose Nearest or All. The title stays on the HUD and the target updates as you progress. If you need 3 more herbs, the map shows up to 6 nearby locations. Each item type has its own limit.

[**Download Adanos-ItemMap-0.1.10.zip**](https://github.com/Bezimienny111/Adanos-ItemMap/releases/download/v0.1.10/Adanos-ItemMap-0.1.10.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-ItemMap/blob/main/README.md#english)

### ExperienceBar 0.1.3

Shows your level, available learning points and progress towards the next level.

[**Download Adanos-ExperienceBar-0.1.3.zip**](https://github.com/Bezimienny111/Adanos-ExperienceBar/releases/download/v0.1.3/Adanos-ExperienceBar-0.1.3.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-ExperienceBar/blob/main/README.md#english)

### UIUtilities 0.1.2

Adds numbers to your health, mana and stamina bars and to the health bar of the selected NPC.

[**Download Adanos-UIUtilities-0.1.2.zip**](https://github.com/Bezimienny111/Adanos-UIUtilities/releases/download/v0.1.2/Adanos-UIUtilities-0.1.2.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-UIUtilities/blob/main/README.md#english)

### TimeMultiplier 0.1.1

Switches between normal speed and a custom speed up to ×2 with one shortcut.

[**Download Adanos-TimeMultiplier-0.1.1.zip**](https://github.com/Bezimienny111/Adanos-TimeMultiplier/releases/download/v0.1.1/Adanos-TimeMultiplier-0.1.1.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-TimeMultiplier/blob/main/README.md#english)

### FPS 0.1.3

Shows FPS and optional CPU, GPU, RAM and VRAM usage. F6 → Core lets you turn off the frame together with other HUD text frames.

[**Download Adanos-FPS-0.1.3.zip**](https://github.com/Bezimienny111/Adanos-FPS/releases/download/v0.1.3/Adanos-FPS-0.1.3.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-FPS/blob/main/README.md#english)

### AutoQuickLoot 0.1.2

Collects nearby items once or automatically using your chosen categories and radius. AutoLoot status appears below the other active HUD rows.

[**Download Adanos-AutoQuickLoot-0.1.2.zip**](https://github.com/Bezimienny111/Adanos-AutoQuickLoot/releases/download/v0.1.2/Adanos-AutoQuickLoot-0.1.2.zip)　·　[📖 **Full guide and settings**](https://github.com/Bezimienny111/Adanos-AutoQuickLoot/blob/main/README.md#english)

## 3. Start the game

Start Adanos as usual. **F6** opens settings where you can select **Auto**, **PL** or **EN**. By default, **Y** toggles markers and **F7** opens the map.

## For plugin developers

### Adanos SDK 0.1.25

Provides headers and build scripts for creating plugins and is optional for players.

[**Download Adanos-SDK-0.1.25.zip**](https://github.com/Bezimienny111/Adanos-Core/releases/download/v0.1.25/Adanos-SDK-0.1.25.zip)　·　[📖 **Building plugins**](https://github.com/Bezimienny111/Adanos-Core/blob/main/README.md#building-from-source)
