# OSHTRO — arhitektura instrumenta

Moderna digitalna reinkarnacija Yamaha CS-80: dva nezavisna sloja (I UPPER / II LOWER),
polifonija do 16 glasova, CS-80 filter sekcija (HPF → LPF sa IL/AL envelopom), touch response,
ring modulator, chorus/tremolo i panel isključivo sa rotacionim kontrolama.

Ovaj dokument pokriva tačke 1–5 iz poglavlja 13 specifikacije (arhitektura, signal flow,
organizacija GUI-ja, moduli i veze, tehnički rizici).

---

## 1. Princip arhitekture: jezgro bez frameworka + tanak JUCE omotač

```
 ┌──────────────────────────────── JUCE plugin (VST3 / AU / Standalone) ───────────────────────────────┐
 │  PluginProcessor          APVTS (iz ParameterDefs)     PluginEditor (FrontPanel 1100×760)              │
 │  MidiBuffer → MidiEvent   state XML + MIDI mapa        VintageKnob · BacklitButton · PresetBar · Lamp   │
 └───────────────┬──────────────────────────┬───────────────────────────────┬──────────────────────────────┘
                 │ float[120] + MidiEvent[]  │ PresetData                     │ LayoutSpec
 ┌───────────────▼──────────────────────────▼───────────────────────────────▼──────────────────────────────┐
 │                                oshtro_core  (čisti C++17, bez JUCE)                                       │
 │  Core/SynthEngine     DSP/*      Parameters/ParameterDefs     MIDI/MidiCCMap     Presets/*     GUI/LayoutSpec│
 └──────────────────────────────────────────────────────────────────────────────────────────────────────────┘
```

Zašto ovako:

* **Platformska nezavisnost** — jezgro koristi samo standardnu biblioteku (C++17, `std::filesystem`).
  Kompajlira se identično na Windows, macOS (Intel i Apple Silicon) i Linux.
* **Provjerljivost** — sav DSP, parametri, MIDI mapa i preset sistem testiraju se bez hosta i bez JUCE-a
  (`oshtro_tests`, 37 test slučajeva / 275 provjera, vidi `docs/TEST_REPORT.md`).
* **Jedan izvor istine** — `Parameters/ParameterDefs.h` definiše svih 120 parametara jednom. Iz te tabele
  nastaju: APVTS parametri hosta, DSP indeksi, preset format, MIDI CC konverzija, tekst vrijednosti,
  numerički unos i GUI kontrole. Nemoguće je dodati parametar koji nije povezan.

## 2. Struktura projekta

```
OSHTRO/
├── CMakeLists.txt                 univerzalni build (core, testovi, alat, JUCE plugin)
├── Source/
│   ├── Core/                      SynthEngine (glasovi, ruting, MIDI obrada), MidiEvent
│   ├── DSP/
│   │   ├── Oscillators/           AnalogOscillator (PolyBLEP saw/square/pulse/sub, BLAMP tri, sine, noise), AnalogDrift
│   │   ├── Filters/               AnalogSVF (12 dB ZDF/TPT, saturacija, stabilna samooscilacija)
│   │   ├── Envelopes/             Envelope (AEG / FEG IL-AL / PEG)
│   │   ├── Modulation/            LFO, SineLFO (PWM), RingModulator, ChorusTremolo
│   │   ├── Voices/                Voice (dva sloja po glasu), kontrolni kontekst
│   │   └── Utilities/             DspMath (smoother, DC blocker, RNG, softClip), Decimator (half-band 2x/4x)
│   ├── Parameters/                ParameterDefs — tabela parametara, opsezi, skew, formatiranje, parsiranje
│   ├── MIDI/                      MidiCCMap — CC mapiranje + MIDI Learn (lock-free)
│   ├── Presets/                   PresetManager + FactoryPresets (31 fabrički, 8 kategorija)
│   ├── GUI/                       LayoutSpec (bez JUCE), Palette, LookAndFeel, PluginEditor
│   │   └── Components/            VintageKnob, BacklitButton (+PilotLamp, VoiceMeter), PresetBar, PanelBackground
│   └── Plugin/                    PluginProcessor (APVTS, state, MIDI, preset most)
├── Tests/                         jedinični + integracioni testovi (vlastiti runner, radi offline)
├── Tools/                         DumpLayout (JSON panela), preview/ (HTML render panela)
└── docs/                          ova dokumentacija, BUILDING.md, TEST_REPORT.md, preview panela
```

## 3. DSP signal flow

### 3.1 Jedan glas (= jedan taster) — dva kompletna sloja

```
                            ┌───────────── LAYER I (UPPER) ─────────────────────────────────────────────┐
 nota, velocity,            │  VCO (fazni akumulator, drift)                                              │
 aftertouch, glide ───────► │   ├─ saw ─┐                                                                │
                            │   ├─ square┤                                                               │
                            │   ├─ pulse (PW + PWM) ┤ mixer ─► HPF 12dB ─► LPF 12dB ─┐                    │
                            │   ├─ tri ─┤          (RES_H)      (RES_L)            │                      │
                            │   ├─ sub (-1 okt) ┤        ▲ FEG (IL→AL→S→IL)      (+)─► decimator ─► VCA ─► pan ─► UPPER bus
                            │   ├─ noise ┘        keytrack, brilliance, touch       ▲         (2x/4x)    ▲
                            │   └─ sine ───────────────── zaobilazi filtere (CS-80) ┘                   AEG · touch level · key level · LFO amp
                            │   pitch ◄─ PEG, LFO/vibrato, bend, glide, feet/tune/fine, detune           │
                            └────────────────────────────────────────────────────────────────────────────┘
                            ┌───────────── LAYER II (LOWER) — identična, potpuno nezavisna putanja ──────► LOWER bus
```

### 3.2 Globalni tok

```
 glasovi (do 16 + 4 rezervna za "steal" fade) ─► UPPER bus (stereo) ─┐
                                               ─► LOWER bus (stereo) ─┤─► RING MOD (balance I/II, mix, A/D env)
                                                                      │
                                                     LAYER MIXER (balance, on/off sa 8 ms fade) ─► CHORUS / TREMOLO
                                                                      ─► DC blocker ─► MASTER (smoothed) ─► izlaz L/R
 globalni modulatori (kontrolna stopa):  LFO (6 talasa, delay po glasu, key sync) · PWM LFO po sloju
 performance:  pitch bend · mod wheel → vibrato · channel/poly aftertouch → vibrato, brilliance, level
```

### 3.3 Dvije stope obrade

| stopa | šta radi | zašto |
|---|---|---|
| **audio × oversampling** (1x/2x/4x) | oscilatori, HPF, LPF | nelinearni filteri i PolyBLEP ivice — aliasing ostaje izvan opsega |
| **audio** | AEG, VCA, ring mod, mixer, chorus, master | precizna amplituda bez "zipper" šuma |
| **kontrolna** (host / 8) | pitch, cutoff, PEG, FEG, LFO, glide, aftertouch, smoothing parametara | ušteda CPU; ciljevi se **linearno interpoliraju po uzorku** pa nema stepenica |

Događaji su **sample-accurate**: blok se dijeli na poziciji svakog MIDI događaja, a kontrolna mreža
je nezavisna od veličine host bloka. Test potvrđuje da je izlaz **bit-identičan** za blokove 1, 7, 64,
333 i 4096 uzoraka.

### 3.4 Ključni DSP detalji

* **Oscilatori** — PolyBLEP za skokove (saw, square, pulse, sub), trougao je integral band-limitiranog
  kvadrata (BLAMP), DC kompenzacija pulsa pri PWM. Analogni karakter: statička greška kalibracije +
  spori random-walk drift po glasu i sloju (parametar *Drift*), slučajna početna faza (free-running VCO).
* **Filteri** — Zavalishin TPT/ZDF state-variable 12 dB/okt, kao CS-80 (HPF→LPF). Meka saturacija ulaza
  i rezonantne petlje: topla kompresija pri jakom signalu, ograničena samooscilacija, stabilno pri
  audio-rate modulaciji (test: 4 s, +12 dB šum, rezonanca 100 %, sweep 76 Hz).
* **Envelope** — segmentni RC generator, tačno trajanje nezavisno od sample rate-a (test: 0,1000 s na
  44,1 i 96 kHz). FEG prati CS-80 putanju IL → AL → S → IL. AEG retrigger kreće od trenutne vrijednosti.
* **Oversampling** — oscilator i filteri po glasu rade na 2x/4x, half-band FIR (47 tapova, Blackman-Harris)
  decimira: −119 dB potiskivanje alias opsega.
* **Real-time sigurnost** — nula alokacija u `process()` (test broji svaki `new` tokom 2000 blokova),
  `ScopedNoDenormals` + eksplicitni flush stanja, DC blocker, smoothing svih kontinualnih parametara,
  3 ms fade pri krađi glasa, 8 ms fade pri gašenju sloja.

## 4. Polifonija i izražajnost

* **POLY** (1–16 glasova): ponovljena nota re-trigeruje svoj glas; krađa bira najtiši glas u release
  fazi, pa najstariji. Ukradeni glas se gasi 3 ms u rezervnom slotu dok novi već svira — bez klikova.
* **MONO**: last-note priority, legato bez retrigera, povratak na prethodni taster uz njegovu velocity.
* **UNISON**: N glasova na jednom tasteru, simetrični detune i stereo raspored.
* **Glide**: portamento (konstantno vrijeme) ili glissando (polutonski koraci), radi i u poly modu (CS-80).
* **Ekspresija**: velocity → Initial Brilliance/Level, channel i **polifoni** aftertouch → After
  Brilliance/Level i vibrato, mod wheel → vibrato, pitch bend (0–24 st), keyboard control (brilliance i
  nivo za niski/visoki dio klavijature), sustain pedala.
* **MPE** (prekidač MPE u zaglavlju, donja zona): kanal 1 je master kanal (globalni bend, mod wheel, CC),
  kanali 2–16 nose izraz po noti — **pitch bend po noti (±48 polutonova)**, **pritisak po noti** (isti put
  kao aftertouch → After Brilliance / After Level / vibrato) i **timbre CC74** (±1,5 oktave na LPF).
  Note-off otpušta samo notu na svom kanalu; CC74 sa member kanala ne pomjera globalni Brilliance.

## 5. Sistem parametara

* 120 parametara: 36 globalnih + 2 × 42 po sloju (`u_` gornji, `l_` donji).
* Svaki parametar ima: stabilan ID (automatizacija/preseti), ime, opseg, default, **skew za sredinu**
  (npr. LPF 20 Hz–20 kHz sa 1 kHz na 12 h), korak, jedinicu, tekstualni prikaz i parser.
* JUCE APVTS se gradi automatski (`AudioParameterFloat/Choice/Bool`), sa identičnom normalizacijom
  (test provjerava podudaranje sa `juce::NormalisableRange` formulom).
* **MIDI CC**: podrazumijevana mapa (CC7 master, CC74 brilliance, CC71 resonance, CC5 glide, CC8 balance,
  CC76–78 LFO, CC93 chorus depth). **MIDI Learn**: dugme LEARN → klik na knob → pomjeri kontroler.
  Desni klik u LEARN modu briše dodjelu. Mapa se čuva u stanju plugina.
* Svaka kontrola ima automatizaciju preko hosta; CC promjene se šalju hostu (`setValueNotifyingHost`).

## 6. GUI — organizacija i vizuelni identitet

### 6.1 Paleta (izvučena sa referentne fotografije)

Boje su uzorkovane direktno iz priložene fotografije (prosjek 5×5 piksela + kvantizacija na 10 boja):

| uloga | boja | izvor na fotografiji |
|---|---|---|
| primarna — panel | `#4E5658` | dominantna plavo-siva emajl površina (najčešća boja) |
| sekundarna — sjenka panela | `#3E4344` | udubljenja, ivice |
| pozadina / staklo displeja | `#2E3132` / `#1B1D1D` | tamni tonovi oko knobova |
| metal (šrafovi, prekidači) | `#9C9E9E` (svjetlo `#C9CBCC`) | šrafovi i toggle prekidač |
| knob — crni bakelit | `#1E1E1E` / vrh `#30302E` | tijelo knobova |
| tekst i oznake | `#E9E7E0` | bijele legende skala |
| akcent | `#D56D6D` (tijelo `#9C2F29`) | crvena kontrolna lampica |
| dugmad (po zahtjevu) | krem `#EFE6CF`, pozadinsko svjetlo `#FFE3A3` | — |

### 6.2 Kontrole

* **Knobovi kao na fotografiji**: crni bakelitni knob sa nazubljenim (fluted) obodom koji se rotira,
  bijela linija-pokazivač, štampana skala 0–10 na panelu (veliki: svi brojevi; srednji: 0/5/10; mali:
  podioci). Centrirani parametri imaju skalu "− 0 +".
* **Selektori** za parametre sa koracima: "chicken-head" knob kao CPS/KCS prekidači na fotografiji,
  sa oznakama pozicija (aktivna pozicija osvijetljena).
* **Dugmad**: bijelo-krem kapice sa pozadinskim osvjetljenjem — uključeno stanje svijetli toplim
  svjetlom i baca oreol na panel (LAYER I/II, I ON / II ON, LEARN, preset dugmad).
* **Crvena lampica** sa hromiranim prstenom = MIDI aktivnost; red od 16 krem ćelija = aktivni glasovi.
* Tri veličine knobova: veliki (HPF, LPF, BRILLIANCE, RESONANCE, MASTER), srednji, mali.
* **Animacija**: pokazivač knoba glatko klizi (~100 ms) do nove vrijednosti pri učitavanju preseta,
  automatizaciji ili MIDI CC-u; direktno prevlačenje mišem nikad nema kašnjenja.
* **Interakcija**: prevlačenje, točkić, **dupli klik = default**, **desni klik = numerički unos**
  ("1.2k", "350 ms", "−6 dB", "4'"), Ctrl/Cmd/Alt = fino podešavanje, hover prikazuje vrijednost,
  tooltip prikazuje puno ime. Nema fadera ni slidera.

### 6.3 Raspored (1100 × 760, skalira se proporcionalno)

```
┌ rack uho ┬──────────────────────────── HEADER ────────────────────────────────────────┬ rack uho ┐
│  šraf    │ OSHTRO emblem │ ◄ [ BRASS / FACTORY · Blade Brass ] ► SAVE REN DEL │ MPE │ LEARN │ VOICES │ MIDI ● │
│          ├───────┬─────────────────── UPPER / LOWER LAYER (prikaz izabranog sloja) ─────────┤          │
│  slot    │ LAYER │ OSCILLATOR (feet, tune, fine, drift, PW, PWM)  │ WAVE MIXER (7 talasa)        │  slot    │
│          │ [ I ] │ FILTERS (HPF, RES H, LPF, RES L, KEY TRK)      │ FILTER ENVELOPE (IL AL A D S R AMT)│      │
│          │ I ON  │ PITCH ENVELOPE        │ AMP ENVELOPE           │ TOUCH RESPONSE               │          │
│  šraf    │ [ II ]│                                                                               │  šraf    │
│          │ II ON │                                                                               │          │
│          ├───────┴──────────── GLOBALNE SEKCIJE ────────────────────────────────────────────┤          │
│  slot    │ LFO │ RING MODULATOR │ CHORUS / TREMOLO │ KEYBOARD CONTROL                            │  slot    │
│  šraf    │ PERFORMANCE │ LAYER MIXER │ OUTPUT (BRILLIANCE, RESONANCE, QUALITY, MASTER)            │  šraf    │
└──────────┴──────────────────────────────────────────────────────────────────────────────┴──────────┘
```

Gornji dio prati signalni tok sloja s lijeva na desno i odozgo nadolje (izvor → filter → envelope →
izražajnost); donji dio sadrži globalne module i izlaz. Sloj se bira krem dugmadima I/II — oba sloja
imaju sopstvene knobove, a prikazan je jedan, pa panel nije pretrpan (spec. §6). Test provjerava da
svaki od 120 parametara ima tačno jednu kontrolu i da se kontrole ne preklapaju.

Pregled panela bez JUCE builda: `docs/PanelPreview.html` (interaktivno) i `docs/panel_preview.png`.
Preview crta isti `LayoutSpec` istim algoritmima kao JUCE kod.

## 7. Preset sistem

* 31 fabrički preset u 8 kategorija (Init, Brass, Strings, Pads, Leads, Bass, Keys, FX), ugrađeni u kod.
* Korisnički preseti: tekstualni `.oshtro` fajlovi u
  Windows `%APPDATA%\OSHTRO\Presets`, macOS `~/Library/Application Support/OSHTRO/Presets`,
  Linux `~/.config/OSHTRO/Presets`.
* Save / Load / Rename / Delete / kategorije / prev-next / meni po kategorijama; fabrički su zaštićeni.
* Preset čuva **kompletno stanje** (oba sloja + sve globalne sekcije). Nepoznati ID-jevi se ignorišu,
  nedostajući dobijaju default → preseti ostaju kompatibilni kad se dodaju parametri.
* Stanje plugina (host projekat) dodatno čuva MIDI mapu, ime preseta, "modified" zastavicu i izabrani sloj.

## 8. Identifikovani tehnički rizici i rješenja

| rizik | rješenje u kodu | status |
|---|---|---|
| aliasing oscilatora i nelinearnih filtera | PolyBLEP/BLAMP + oversampling 2x/4x + half-band decimator | izmjereno: −31 / −42 / −49 dB (1x/2x/4x) |
| nestabilnost filtera pri modulaciji i max rezonanci | TPT/ZDF struktura + ograničena saturacija | test 4 s ekstremnog signala prolazi |
| denormali u repovima | ScopedNoDenormals, flush u filterima/smootherima/decimatoru | test: cijena praznog bloka stabilna |
| klikovi (stealing, on/off sloja, skokovi parametara) | fade 3 ms / 8 ms, smoothing, interpolacija koeficijenata | test mjeri max skok signala |
| alokacije na audio niti | sve u `prepare()`, rezervisani bafer događaja | test: 0 alokacija u 2000 blokova |
| CPU sa 32 sloj-glasa | kontrolna stopa, preskakanje neaktivnih talasa i ugašenih slojeva | 8 % / 15 % / 33 % jednog jezgra (1x/2x/4x) |
| latencija decimatora | 11,5 uzoraka pri 2x (0,24 ms) — fiksna; u ECO 1x nula | dokumentovano, test |
| promjena Quality tokom sviranja | izlaz se utišava 4 ms, glasovi se rekonfigurišu u tišini, pa se vraća | bez klika |
| CC iz audio niti → host | `setValueNotifyingHost` (uobičajena praksa u JUCE pluginima) | provjeriti u hostovima u fazi testiranja |
| kompajliranje JUCE sloja | v0.1 kompajliran na GitHub Actions (macOS/Windows/Linux), `auval` prošao | v1.0 izmjene još nisu kompajlirane |

## 9. Šta je u ovoj fazi namjerno izostavljeno

Prema §12 specifikacije: nema instalacionih paketa, AU/VST3/AAX buildova ni platform-specifičnih
optimizacija. MPE gornja zona (master kanal 16) i MPE konfiguracione poruke (RPN 6 / RPN 0) nisu
podržane: koristi se donja zona sa fiksnim opsegom bend-a po noti od 48 polutonova.
