# Adanos Core

Wspólna biblioteka dla Adanosa 1.3.1 (1e5bb572) na Windows x64. Wymaga ReShade 6.9.1 x64 z pełną obsługą dodatków i środowiska Microsoft Visual C++ 2015–2022 x64. Core sprawdza plik gry, ładuje dostępne DLL i udostępnia menu F6. Sam nie zawiera funkcji żadnej z czterech wtyczek.

## Instalacja gracza

1. Zamknij grę. Wszystkie paczki rozpakowuj do folderu z `adanos.exe`. Zainstaluj tylko jeden wariant Core.
2. Przy pierwszej instalacji wybierz **Core-Full**. Jeśli przy grze nie ma jeszcze ReShade ani innego pliku `dxgi.dll`, skopiuj z rozpakowanego folderu `ReShade` pliki `dxgi.dll` i `ReShade.ini` obok `adanos.exe`. Ustawienia ograniczają ReShade do ładowania dodatków. Gdy masz już zgodny ReShade, użyj **Core**. Zachowaj swoje ustawienia. W razie konfliktu z inną biblioteką DXGI przerwij instalację i sprawdź jej pochodzenie.
3. Przy przejściu z dawnego wydania wyłącz `VobLocator.addon64` i `AdanosFPS.addon64` przez dopisanie `.off` do nazw. Zachowaj `VobLocator.ini` oraz `VobLocator.dat`. Nie uruchamiaj dodatkowego programu VobLocator.exe.
4. Rozpakuj wybrane wtyczki. Powinny trafić do `AdanosPlugins`. Core obsługuje VobLocator, ItemMap, AdanosFPS i TimeMultiplier. Instaluj DLL tylko z zaufanego źródła. Pliki z końcówką `.ini.example` pokazują wartości domyślne. F6 zapisuje zmiany obok pliku gry.
5. Przy pierwszej instalacji mapy lub Locatora oraz po zmianach modów uruchom `Prepare-Index.cmd`. Ten jednorazowy etap wymaga Pythona 3.10+ i NumPy (`python -m pip install numpy`). Indeks powstaje lokalnie z katalogu Data. Gra nie wymaga uruchomionego Pythona.
6. Uruchom grę jak zwykle. **F6** otwiera ustawienia, **Tab** zmienia zakładkę, **Esc** zamyka okno lub anuluje przypisywanie klawisza. Menu otwiera się przy co najmniej jednej zgodnej DLL. Menu i mapa proszą grę o pauzę. Potwierdzenie pojawia się w stopce. Ctrl+Shift+End zatrzymuje moduły do ponownego uruchomienia gry.

Aby wyłączyć moduł, przy zamkniętej grze zmień nazwę jego DLL, dopisując `.off`. Analogicznie wyłączysz cały zestaw przez zmianę nazwy `AdanosCore.addon64`. W razie problemów sprawdź `ReShade.log` i `AdanosPlugins.log`. Nieznany plik EXE blokuje uruchomienie modułów. Błąd weryfikacji interfejsu pojedynczej DLL pomija tylko ten moduł.

## ItemMapa w wydaniu 0.1.3

W **F6 → ItemMapa → Skrót otwierania mapy** możesz zmienić domyślny F7. Core zapisuje wybór w `ItemMap.ini`. Do filtrowania pulpitów z premią użyj ItemMap 0.1.1 lub nowszej.

## Kamera w wydaniu 0.1.2

Gdy renderer pozostawia zerowy wektor za macierzą kamery, Core potwierdza jej układ na podstawie kolejnego indeksu tekstury. Poprawka dotyczy wspólnego odczytu dla VobLocator i ItemMap. Wystarczy zaktualizować `AdanosCore.addon64` przy zamkniętej grze. Do sprawdzenia działającej sesji po kompilacji testów służy `.\build\Tests.exe --camera PID`. Ten tryb odczytuje 500 próbek z obsługiwanego Adanosa bez zmieniania jego stanu.

## Opcjonalne liczniki w F6

Od wersji 0.1.1 Core wykrywa dodatkowy eksport `GetAdanosMetricsV1` w AdanosFPS.dll. Odczytuje z AdanosFPS.ini ustawienia RAM, VRAM, CPU i GPU. Cztery najmłodsze bity maski odpowiadają tym opcjom w podanej kolejności. Maskę obsługuje wyłącznie wątek HUD. Z licznikiem 0.1.0 pozostaje dostępne przełączanie FPS. Układ struktur API 1 jest zachowany.

## Budowanie

Wymagany jest MSVC 2022 x64 z Windows SDK. Uruchom w PowerShell ` .\build.ps1` albo `.\release.ps1`. Pierwszy skrypt kompiluje Core i testy rejestracji, drugi przygotowuje też ZIP Core i SDK. Opcjonalny argument `-ReShade 'ścieżka\ReShade64.dll'` tworzy dodatkowy wariant Full po sprawdzeniu SHA-256. Wyniki trafiają do `dist`. Źródłem biblioteki jest [ReShade](https://reshade.me/). [Licencja ReShade](ReShade-LICENSE.md) dotyczy tej biblioteki.

Plik `sdk/Plugin.h` definiuje GetAdanosPluginV1. Eksport ma nazwę C, a przekazywane struktury używają ABI C++ MSVC x64, C++20 i /MD. Zgodność wymaga użycia tego samego wydania SDK. Przy niezgodnej zmianie struktur lub sygnatur zmień numer ABI i eksport, odśwież SDK oraz przebuduj moduły. Core rozpoznaje ustalone nazwy DLL w Modules.h. Dodanie nowego typu wymaga jego obsługi w Core. Moduły mogą dostawać niezależne poprawki w ramach zgodnego API i profilu EXE.

Pełne testy poza grą wymagają czterech repozytoriów obok Core i gotowego lokalnego indeksu. Użyj `.\integration.ps1 -GameRoot 'D:\Gry\Gothic 3'`. Po zmianie silnika sprawdź [mapę funkcji](MAPA_ADANOSA.md).
