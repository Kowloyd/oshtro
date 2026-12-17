# OSHTRO — CS-80 Reincarnation

Profesionalni, polifoni analog-modeling softverski sintisajzer inspirisan Yamaha CS-80:
dva nezavisna sloja (I UPPER / II LOWER), CS-80 filter sekcija (HPF → LPF, IL/AL filter envelope),
touch response (velocity i polifoni aftertouch), ring modulator, chorus/tremolo, poly / mono / unison,
portamento i glissando, MIDI Learn, preset sistem sa kategorijama i retro-industrijski panel sa
isključivo rotacionim kontrolama u paleti referentne fotografije.

Faza: **univerzalni C++17 / JUCE izvorni kod** (bez platformskih buildova i instalacija).

| dokument | sadržaj |
|---|---|
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | arhitektura, DSP signal flow, moduli, GUI organizacija, paleta, rizici |
| [docs/TEST_REPORT.md](docs/TEST_REPORT.md) | rezultati testova sa izmjerenim dokazima (37 slučajeva / 275 provjera) |
| [docs/BUILDING.md](docs/BUILDING.md) | kompajliranje za Windows, macOS (Intel + Apple Silicon) i Linux |
| [docs/panel_preview.png](docs/panel_preview.png) | izgled panela (render istog layouta) |
| [docs/PanelPreview.html](docs/PanelPreview.html) | interaktivni pregled panela u browseru |

Brzi start (testovi jezgra, bez JUCE-a):

```bash
cmake -S . -B build-tests -DOSHTRO_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests && build-tests/oshtro_tests
```

Plugin (VST3 / AU / Standalone): `cmake -S . -B build && cmake --build build --config Release`
(JUCE 8.0.4 se preuzima automatski ili se zadaje `-DOSHTRO_JUCE_DIR=...`).
