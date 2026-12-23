# OSHTRO — izvještaj o testiranju

## Verzija 1.0.0 (commit `24820cb`)

* **Jezgro, lokalno** (GCC 13, Release): 0 upozorenja uz `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`;
  **38 test slučajeva / 299 provjera — sve prolaze**, uključujući novi MPE test i pokrivenost svih
  **120 parametara** (svaki mijenja izlaz; MPE: +4,2 dB razlike).
* **Sanitizeri** (ASan + UBSan + LSan): svi testovi prolaze, 0 memorijskih grešaka, 0 curenja.
* **GitHub Actions**: testovi prolaze na Linux i Windows; plugin se kompajlira na **Linux** i **Windows**,
  a **`pluginval` na najstrožem nivou (10)** prolazi na oba (SUCCESS). Prvi `pluginval` prolaz je otkrio
  grešku u vraćanju stanja on/off parametara (MPE) — ispravljeno u `24820cb`.
* MPE dokazi: nota na kanalu 2 ostaje na 220 Hz dok se nota na kanalu 3 savija na 659 Hz; CC74 sa member
  kanala pomjera centroid 352 → 693 Hz; note-off na kanalu 2 ne gasi istu notu na kanalu 3.

## Verzija 0.1.0 (detaljni dokazi ispod)

**Rezultat:** 37 test slučajeva, 275 provjera — **sve prolaze** (Release, GCC 13.3, Linux x86-64, 48 kHz).
Isti testovi sa **AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer**: sve prolaze,
0 memorijskih grešaka, 0 curenja memorije, 0 nedefinisanog ponašanja (`test_log_sanitizers.txt`).
Kod jezgra se kompajlira bez ijednog upozorenja uz `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`.

Kompletan log v1.0 sa izmjerenim vrijednostima: [`test_log.txt`](test_log.txt) (sanitizeri: `test_log_sanitizers.txt`).
Zvučni dokaz: `factory_presets_demo.wav` (svih 31 fabričkih preseta v1.0, generisano testom).

> **JUCE plugin (GitHub Actions):** kompajlira se na macOS (Universal AU + VST3 + Standalone),
> Windows (VST3 + Standalone) i Linux (VST3 + Standalone). Apple `auval` validacija AU plugina:
> **AU VALIDATION SUCCEEDED**, svih 119 parametara prolazi. Testovi jezgra prolaze i na sva tri sistema.
> Još nije provjereno: rad u stvarnim DAW-ovima i izgled/zvuk na tvom računaru.

## Provjere iz specifikacije (§10) i dokazi

| # | zahtjev | test | izmjereni dokaz |
|---|---|---|---|
| 1 | DSP moduli se pravilno inicijalizuju | Engine / Initialisation | 44,1–192 kHz × blokovi 1–2048: tišina bez note = tačno 0, nota RMS 0,041, sve vrijednosti konačne |
| 2 | oba layera rade nezavisno | Engine / Both layers are independent | promjena 4 parametra donjeg sloja → gornji izlaz **bit-identičan** (razlika 0); obrnuto isto; I + II = zbir (greška 6,7·10⁻⁷) |
| 3 | signalni tok ispravan | Engine / Signal flow | saw kroz zatvoren LPF −46 dB; HPF 10 kHz guši C3; sine zaobilazi VCF kao na CS-80 |
| 4 | oscilatori proizvode signal | Oscillators (3 testa) | saw/square/pulse/tri/sine 220,02 Hz, sub 109,98 Hz; PolyBLEP 15,8 dB manje aliasinga od naivnog; PWM bez DC pomaka |
| 5 | filteri obrađuju signal | Filters (2 testa) | LPF 1 kHz: 125 Hz −0,07 dB, 8 kHz −36,6 dB (12 dB/okt); HPF simetrično; rezonanca +13 dB; stabilno 4 s ekstremnog signala |
| 6 | envelope rade | Envelopes (2 testa) | attack/decay/release tačno 0,1000/0,2000/0,3000 s na 44,1 i 96 kHz; FEG IL→AL→S→IL; retrigger bez skoka |
| 7 | LFO moduliše | LFO, Modulation | 6 talasa na 5,000 Hz; LFO→amp 97:1, LFO→filter centroid 356–3033 Hz; delay 1 s: vibrato 24 Hz → 148 Hz |
| 8 | Ring Modulator radi | Ring Modulator | bočni opsezi 800+1200 Hz, nosilac −85 dB; balance −1 ostavlja donji sloj netaknut |
| 9 | polifonija | Polyphony | 8/16 glasova; 12 tastera pri poly 8 → 8 glasova (4 ukradena bez klika); mono 1; unison 4; sustain pedala drži i otpušta |
| 10 | MIDI ulaz | MIDI (2 testa), Performance | nota na uzorku 300 → izlaz od uzorka 300; velocity −21 dB; aftertouch (kanalni i polifoni) mijenja ton; mod wheel vibrato; bend +2 st = 493,9 Hz; portamento i glissando |
| 11 | svi knobovi povezani sa DSP-om | GUI / Every parameter has exactly one panel control | 119/119 parametara ima tačno jednu kontrolu, 0 kontrola bez parametra |
| 12 | promjena svakog parametra se čuje | Coverage | **0 od 119** parametara bez efekta; za svaki je ispisana promjena izlaza u dB |
| 13 | preset sistem čuva i vraća stanje | Presets (3 testa) | save/load 119/119 tačno; rename, delete, zaštita fabričkih, kategorije, browse, ponovno skeniranje diska |
| 14 | kompletan state se vraća | Presets / Complete state round trip | 20 nasumičnih kompletnih stanja vraćeno bit-tačno; audio originala i vraćenog stanja identičan |
| 15 | memory leak, dropout, kritične greške | Realtime (3 testa) + sanitizeri | 0 alokacija u `process()` (2000 blokova); 16 glasova × 2 sloja: 6,7 % / 14,2 % / 29,6 % jednog jezgra (1x/2x/4x); nema denormal usporenja; 2 min nasumičnog sviranja pri max rezonanci stabilno; ASan/UBSan/LSan čisti |

## Dodatne provjere

* **Bit-identičan izlaz za bilo koju veličinu bloka** (1, 7, 64, 333, 4096) — dokaz sample-accurate obrade.
* **Visina tona** A4 = 440,01–440,04 Hz na 44,1 / 48 / 96 / 192 kHz.
* **Oversampling** (alias energija u čujnom opsegu, nota E7): 1x −31,0 dB, 2x −41,9 dB, 4x −48,7 dB;
  decimator potiskuje alias opseg −119 dB (2x) i −131 dB (4x).
* **Bez klikova**: skok cutoff 300 Hz → 12 kHz i volumena 20 → 100 % ne pravi veći korak signala od
  samog svijetlog tona; 10 ukradenih nota za 0,5 s ispod praga.
* **Stereo**: pan, unison raspored, chorus dekorelacija L/D 0,47, tremolo 4,8:1.
* **MIDI Learn**: rezervisani CC (64) se ignoriše, CC21 se uči, ponovni learn premješta, mapa se serijalizuje.
* **Geometrija GUI-ja**: 1100×760, 71 knob + 7 selektora + 4 dugmeta, 0 fadera, 0 preklapanja.

## Kako ponoviti

```bash
cmake -S . -B build-tests -DOSHTRO_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests && build-tests/oshtro_tests            # ~20 s
cmake -S . -B build-asan -DOSHTRO_BUILD_PLUGIN=OFF -DOSHTRO_SANITIZERS=ON && cmake --build build-asan && build-asan/oshtro_tests
```
