# Changelog

## 1.0.0 — 2026-12-23

Dodato
* **MPE** (donja zona): pitch bend po noti (±48 st), pritisak po noti, timbre CC74 po noti; note-off
  po kanalu; CC-ovi sa member kanala ne mijenjaju globalne parametre. Novi parametar `mpe` i
  dugme MPE u zaglavlju (ukupno 120 parametara).
* **19 novih fabričkih preseta** (ukupno 31), uključujući dva MPE preseta.
* Glatka **animacija knobova** pri učitavanju preseta, automatizaciji i MIDI CC-u (osvježavanje 60 Hz).
* **Quality bez klika**: promjena oversamplinga tokom sviranja ide preko kratkog fade out/in.
* CI: `pluginval` (strictness 10) za VST3 na macOS, Windows i Linux.
* Dokumentacija: `docs/USER_GUIDE.md`, ovaj changelog.

Ispravljeno
* Vraćanje stanja on/off parametara (pronašao `pluginval`): poslije `setStateInformation` svaki parametar
  se postavlja na tačnu logičku vrijednost.
* CI: `pluginval` se na Windowsu raspakuje sa 7z.

Provjereno
* 38 testova / 299 provjera, ASan/UBSan/LSan čisto; plugin + `pluginval` (nivo 10) SUCCESS na Linux i Windows.

## 0.1.0 — 2026-12-17

* Univerzalni C++17 / JUCE kod: DSP jezgro bez JUCE-a, dva sloja, CS-80 filteri i envelope, LFO,
  ring mod, chorus/tremolo, poly/mono/unison, glide, touch response, MIDI CC + Learn, preset sistem,
  GUI 1100 × 760 sa paletom referentne fotografije.
* 37 test slučajeva / 275 provjera, ASan/UBSan čisto.
* GitHub Actions: plugin se kompajlira na macOS (Universal AU + VST3 + Standalone), Windows i Linux;
  `auval` validacija prošla.
