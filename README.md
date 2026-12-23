# OSHTRO — CS-80 Reincarnation

Profesionalni, polifoni analog-modeling softverski sintisajzer inspirisan Yamaha CS-80:
dva nezavisna sloja (I UPPER / II LOWER), CS-80 filter sekcija (HPF → LPF, IL/AL filter envelope),
touch response (velocity, polifoni aftertouch i **MPE**), ring modulator, chorus/tremolo,
poly / mono / unison, portamento i glissando, MIDI Learn, 31 fabrički preset u 8 kategorija i
retro-industrijski panel sa isključivo rotacionim kontrolama u paleti referentne fotografije.

Verzija **1.0.0**: univerzalni C++17 / JUCE izvorni kod za Windows, macOS (Intel + Apple Silicon) i Linux
(VST3 / AU / Standalone). Šta je novo: [CHANGELOG.md](CHANGELOG.md).

| dokument | sadržaj |
|---|---|
| [docs/USER_GUIDE.md](docs/USER_GUIDE.md) | korisničko uputstvo: sve kontrole, MIDI, MPE, preseti, savjeti |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | arhitektura, DSP signal flow, moduli, GUI organizacija, paleta, rizici |
| [docs/TEST_REPORT.md](docs/TEST_REPORT.md) | rezultati testova sa izmjerenim dokazima (v0.1: 37 slučajeva / 275 provjera) |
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
