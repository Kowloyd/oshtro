# OSHTRO — uputstvo za buduće kompajliranje (Windows / macOS / Linux)

Kod je jedan, univerzalan; razlikuju se samo generator i alati. U ovoj fazi se ne prave instalacioni
paketi — ovo je recept za sljedeću fazu.

## Zajednički preduslovi

* CMake ≥ 3.22
* C++17 kompajler: MSVC 2019/2022, Apple Clang (Xcode 14+), GCC 10+ ili Clang 12+
* JUCE 8.0.4 — automatski preko `FetchContent` (potreban internet) **ili** lokalni checkout:
  `-DOSHTRO_JUCE_DIR=/putanja/do/JUCE`

## 1. Testovi jezgra (bez JUCE-a, svaka platforma)

```bash
cmake -S . -B build-tests -DOSHTRO_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --config Release
ctest --test-dir build-tests -C Release --output-on-failure   # ili: build-tests/oshtro_tests
```

Sa sanitizerima (GCC/Clang): dodati `-DOSHTRO_SANITIZERS=ON`.

## 2. Windows (VST3 + Standalone)

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target OSHTRO_VST3 OSHTRO_Standalone
```

Rezultat: `build\OSHTRO_artefacts\Release\VST3\OSHTRO.vst3` i `...\Standalone\OSHTRO.exe`.

## 3. macOS (Universal: Intel + Apple Silicon; AU + VST3 + Standalone)

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13
cmake --build build --config Release --target OSHTRO_AU OSHTRO_VST3 OSHTRO_Standalone
```

Za distribuciju kasnije: potpisivanje (Developer ID) i notarizacija; AU validacija `auval -v aumu Os80 Oshr`.

## 4. Linux (VST3 + Standalone)

Paketi (Debian/Ubuntu):

```bash
sudo apt install build-essential cmake ninja-build pkg-config libasound2-dev libjack-jackd2-dev \
     libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev \
     libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target OSHTRO_VST3 OSHTRO_Standalone
```

## Build preko GitHub Actions (bez ičega na svom računaru)

Commitovi označeni sa `[skip ci]` ne pokreću build. Ručno pokretanje: GitHub → **Actions** → **build** →
**Run workflow**. Rezultat su testovi na sva tri sistema, plugini za macOS (Universal), Windows i Linux,
`auval` i `pluginval` validacija, a gotovi fajlovi su pod **Artifacts** na stranici builda.

## Opcije CMake-a

| opcija | default | značenje |
|---|---|---|
| `OSHTRO_BUILD_PLUGIN` | ON | JUCE plugin targeti |
| `OSHTRO_BUILD_TESTS` | ON | testovi + `oshtro_layout` alat |
| `OSHTRO_SANITIZERS` | OFF | ASan/UBSan za testove |
| `OSHTRO_JUCE_DIR` | prazno | lokalni JUCE umjesto preuzimanja |
| `OSHTRO_JUCE_TAG` | 8.0.4 | verzija JUCE-a za FetchContent |

## Preview panela (bez JUCE-a)

```bash
build-tests/oshtro_layout "Blade Brass" > layout.json
python3 Tools/preview/make_preview.py layout.json PanelPreview.html [panel.png]   # PNG traži playwright
```

## Kontrolna lista za prvi JUCE build (sljedeća faza)

1. Build na sve tri platforme bez grešaka; pregledati upozorenja.
2. `pluginval --strictness-level 10` za VST3/AU.
3. Otvoriti Standalone: provjeriti oba sloja, LEARN, preset dijaloge, skaliranje prozora.
4. Host test: automatizacija, save/reload projekta (MIDI mapa i preset ime se vraćaju), offline render.
