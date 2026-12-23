# OSHTRO — korisničko uputstvo (v1.0)

OSHTRO je polifoni sintisajzer sa dva sloja, inspirisan Yamaha CS-80. Svaki taster svira oba sloja
odjednom: **I UPPER** i **II LOWER**. Slojevi imaju potpuno nezavisne oscilatore, filtere i envelope,
a spajaju se u miksetu, ring modulatoru i chorusu.

## 1. Brzi početak

1. Učitaj preset: klikni na displej u zaglavlju (meni po kategorijama) ili koristi strelice ◄ ►.
2. Sviraj. Jače udaranje tastera otvara filter i pojačava ton (*Initial Brilliance / Level*), a
   pritisak na taster poslije udara (aftertouch) dodaje sjaj i vibrato.
3. Biraj sloj za uređivanje krem dugmadima **I** i **II** lijevo. Gornji dio panela uvijek
   prikazuje izabrani sloj; donji dio panela je zajednički.
4. Snimi zvuk dugmetom **SAVE** (ime + kategorija).

## 2. Rukovanje kontrolama

| radnja | efekat |
|---|---|
| prevlačenje gore/dolje (ili u krug) | mijenja vrijednost |
| točkić miša | mijenja vrijednost |
| Ctrl / Cmd / Alt + prevlačenje | fino podešavanje |
| dupli klik | vraća podrazumijevanu vrijednost |
| desni klik | unos broja: `1.2k`, `350 ms`, `-6 dB`, `4'`, `35 %`, `hold` |
| prelazak mišem | ispod knoba se prikazuje tačna vrijednost; tooltip daje puno ime |

Krem dugmad svijetle kad su uključena. Crvena lampica treperi na svaku MIDI poruku, a red od 16
ćelija pokazuje koliko glasova trenutno zvuči.

## 3. Sekcije sloja (I UPPER / II LOWER)

**OSCILLATOR**
* **FEET**: oktava 16' / 8' / 4' / 2'. **TUNE**: ±12 polutonova. **FINE**: ±50 centi.
* **DRIFT**: analogna nestabilnost visine, od 0 = savršeno stabilno do 100 % = staro, toplo kolo.
* **PW**: širina pulsa (5–95 %). **PWM RATE / PWM DEPTH**: automatska modulacija širine pulsa.

**WAVE MIXER**: SAW, SQUARE, PULSE, TRIANGLE, SINE, SUB (oktavu niže) i NOISE se slobodno miješaju.
Kao na CS-80, **SINE zaobilazi filtere**, pa daje čist ton i kad je filter zatvoren.

**FILTERS**: HPF pa LPF, oba 12 dB/okt. **RES H / RES L**: rezonanca, a pri maksimumu filter
samooscilira. **KEY TRK**: koliko filter prati visinu tona (100 % = jedna oktava po oktavi).

**FILTER ENVELOPE** (CS-80 stil): kreće od **IL** (initial level), ide do **AL** (attack level) za
vrijeme ATTACK, pada na SUSTAIN za vrijeme DECAY, a poslije otpuštanja tastera se vraća na IL za
vrijeme RELEASE. **AMOUNT** određuje koliko oktava envelope pomjera filter. IL i AL mogu biti
negativni (filter se tada zatvara).

**PITCH ENVELOPE**: **AMOUNT** ±24 polutona; envelope ide 0 → vrh → SUSTAIN → 0. Kratak DECAY i mali
AMOUNT daju "udar" na početku tona.

**AMP ENVELOPE**: klasični ADSR jačine tona.

**TOUCH RESPONSE**
* **INIT BRIL / INIT LVL**: koliko velocity mijenja sjaj i jačinu.
* **AFTER BRIL / AFTER LVL**: koliko pritisak (aftertouch) dodaje sjaj i jačinu.

**I ON / II ON** (lijevo): uključuje i isključuje sloj, uz kratak fade bez klika.

## 4. Zajedničke sekcije

**LFO**: WAVE (sine, tri, saw up, saw down, square, S&H), RATE, DELAY (vibrato se postepeno
uključuje poslije udara tastera), DEPTH (glavna dubina), PITCH / FILTER / AMP (koliko LFO pomjera
visinu, filter i jačinu), SYNC (FREE = slobodan, KEY = kreće ispočetka sa svakom frazom).

**RING MODULATOR**: AMOUNT (0 = bez modulacije, 50 % = AM, 100 % = pravi ring mod), FREQ (0,1 Hz –
2 kHz), BALANCE (lijevo = samo sloj I, desno = samo sloj II), MIX, ATTACK i DECAY (envelope dubine
modulacije; DECAY na maksimumu = HOLD).

**CHORUS / TREMOLO**: MODE (OFF / CHORUS / TREM), SPEED, DEPTH. Chorus širi zvuk u stereo, a
tremolo naizmjenično pulsira lijevo i desno.

**KEYBOARD CONTROL**: BRIL LO / HI i LVL LO / HI zatamnjuju ili posvjetljuju, odnosno utišavaju ili
pojačavaju niski i visoki dio klavijature (sredina je C4).

**PERFORMANCE**
* **MODE**: POLY, MONO (legato, posljednja nota ima prednost) ili UNI (svi glasovi na jednom tasteru).
* **VOICES**: broj glasova (1–16), a u UNI modu broj naslaganih glasova. **UNI DET**: razdešenost unisona.
* **GLIDE** + **GLIDE MODE**: PORTA (klizanje) ili GLISS (polutonski koraci). Radi i u POLY modu.
* **BEND**: opseg pitch bend-a. **AT VIB / MW VIB**: vibrato od aftertoucha i mod wheela.

**LAYER MIXER**: I VOL, I PAN, II VOL, II PAN, BALANCE (odnos slojeva), DETUNE (slojevi se
razdešavaju jedan od drugog za CS-80 širinu).

**OUTPUT**: BRILLIANCE i RESONANCE pomjeraju filtere oba sloja odjednom. QUALITY bira oversampling:
1x štedi procesor, 2x je preporučeno, a 4x daje najčistiji zvuk pri visokim notama i jakoj rezonanci.
MASTER je ukupna jačina.

## 5. MIDI

* **Pitch bend, mod wheel (CC1), sustain pedala (CC64)**, channel i **polifoni aftertouch**.
* **Podrazumijevani CC-ovi**: CC7 master, CC74 brilliance, CC71 resonance, CC5 glide, CC8 balance,
  CC76 LFO rate, CC77 LFO pitch, CC78 LFO delay, CC93 chorus depth.
* **MIDI Learn**: uključi **LEARN** (svijetli), klikni knob (žuti prsten), pomjeri kontroler na
  klavijaturi i dodjela je gotova. U LEARN modu desni klik na knob briše dodjelu, a pored knoba
  piše broj CC-a. Dodjele se čuvaju u projektu.
* **MPE** (dugme MPE u zaglavlju): za Roli Seaboard, Linnstrument, Osmose i druge MPE kontrolere.
  Kanal 1 je master kanal, a kanali 2–16 nose izraz za svaku notu posebno: pitch bend po noti
  (±48 polutonova), pritisak po noti (sjaj, jačina i vibrato prema TOUCH RESPONSE i AT VIB) i
  timbre CC74 (otvara i zatvara filter te note). Na kontroleru izaberi MPE *lower zone*. Fabrički
  preseti sa "(MPE)" u imenu već imaju MPE uključen.

## 6. Preseti

* **Fabrički** (31, zaštićeni): Init, Brass, Strings, Pads, Leads, Bass, Keys, FX.
* **Korisnički**: SAVE (ime + kategorija), REN (preimenovanje), DEL (brisanje uz potvrdu). Zvjezdica
  `*` iza imena znači da je zvuk mijenjan poslije učitavanja.
* Preset čuva sve: oba sloja i sve zajedničke sekcije. Fajlovi `.oshtro` su običan tekst i nalaze se
  u folderu:
  * macOS: `~/Library/Application Support/OSHTRO/Presets`
  * Windows: `%APPDATA%\OSHTRO\Presets`
  * Linux: `~/.config/OSHTRO/Presets`

## 7. Savjeti za CS-80 zvuk

* **Brass "Blade" stil**: saw, LPF oko 500 Hz, FEG sa AL = 100 % i ATTACK 0,2 s, AFTER BRIL visoko.
  Sviraj sa pritiskom.
* **Širina**: uključi oba sloja, LAYER DETUNE 8–12 centi i CHORUS.
* **Zvona**: sine + triangle na 4', kratak AMP DECAY, ring modulator sa MIX 60–80 % i FREQ 300–600 Hz.
* **Ekspresivni lead**: MONO, GLIDE 0,1–0,2 s, AT VIB 50–80 %.
