# Tranquility Bass — firmware for the M-VAVE FM-1

80s boom-bap drum machine + generative space ambient + playable keys.
Version 0.9.0: the HEAVY kit (deep sub kick with a sidechain pump) and five deep patterns. 0.8: ORBIT shaping and GRAVITY.

## What's in here

```
app/            the FM-1 firmware, as an fm1-base app
  fw/           the firmware itself: plain C, shared with the browser preview
    tqb_api.h     the contract (fw_init, fw_audio, fw_input, fw_draw_band, ...)
    engine.c      sound: drums, bass, drone, pads, pulse, comms, ignite, liftoff, keys, echo, reverb
    main.c        controls, pages
    ui.c          240x240 screens, drawn in bands
  app.c         board layer: FM-1 panel -> fw_input, audio -> 24-bit, screen bands -> LCD, LEDs
  fm1.toml      build settings
  tests/        host simulator script (screenshots, sound checks)
base/           fm1-base (submodule, with felucca-bsp in base/bsp)
web/            browser preview (WebAssembly)
test/           native engine harness
build.sh        ./build.sh (firmware), ./build.sh --host, ./build.sh --web
```

## Builds on GitHub

Every push to main builds the firmware on GitHub (Actions → "Build and attest firmware"). The `packages` artifact
holds `tqbass.fwsc`, the file to install. A tag `vX.Y` makes a signed release.

## Panel mapping (printed label → function)

| FM-1 | Tranquility Bass | | FM-1 | Tranquility Bass |
|---|---|---|---|---|
| MASTER | volume | | HOME | MISSION page |
| SELECT | DIAL (page-specific) | | SEQ | BEAT page |
| PRESETS | TEMPO | | FX | ORBIT page |
| ALGORITHM | SPACE (reverb) | | EDIT | KEYS page |
| KNOB1–4 | K1–K4 (page-specific) | | GLO | MIX page |
| PLAY/STOP | PLAY | | SEL | SHIFT |
| REC | FILL (hold) | | SAVE | save the mission (SEL+SAVE: restore the pattern) |
| ENV | IGNITE | | ARP | RESEED |
| LFO | LIFTOFF | | OCT−/OCT+ | octave |

Keybed F..G: the 16 lower keys are notes (steps 1–16 on the BEAT page). The 11 upper keys are sharps. On the BEAT page, OP1–OP6, PIT and GLO select BD SD CP CH OH LT CB RS, MONO clears the row, and POLY and the last key step through patterns.


### ORBIT: shaping the soundscape

On the ORBIT page, SELECT picks a layer and the screen frames it. K1 sets its level, K2–K4 shape it.
ALGORITHM turns into **GRAVITY** here: low is weightless (pulse up an octave, brighter, longer space, faster drift),
high is heavy (a sub under the drone, darker, slower, shorter tail). SAVE keeps all of it.

| Layer | K2 | K3 | K4 |
|---|---|---|---|
| DRONE | INTERVAL (5th, 4th, oct, unison, min3, min7) | COLOR dark–bright | BREATH depth and speed |
| PADS | TONE | DRIFT detune and filter wander | SWELL chord fade time |
| PULSE | DENSITY | RATE 1/4, 1/8, 1/16, 1/8T | TIMBRE soft–glass–metal |
| COMMS | STATIC | CHATTER voices and blips | TUNE the radio band |

## Platform contract

A port only has to call four functions:

| Call | From |
|---|---|
| `fw_init(sample_rate)` | once at boot |
| `fw_audio(L, R, frames)` | the audio DMA interrupt (I2S) |
| `fw_input(type, id, value)` | key-matrix / encoder scan (keys 0–26 from F, buttons, encoder deltas, MASTER pot 0–1000) |
| `fw_draw(fb)` | main loop, ~30 fps, fb = 240×240 RGB565 for the ST7789 |

Native cost: about 2 % of one x86 core. Estimate on the FM-1's 320 MHz pi32v2: 20–35 % of one core.
Measure on hardware before adding voices.

## Build locally

    git clone --recursive https://github.com/smogdog/tranquilitybass
    ./build.sh --host && app/build/host/tqbass_host app/tests/basic.txt app/build/host   # simulator
    ./build.sh            # firmware: needs JieLi's toolchain (base/tools/get_toolchain.sh; Docker on a Mac)
    cd web && ./build.sh  # browser preview

## Flashing (when the .fwsc exists)

1. **Back up first.** Use your presets/banks in the official app or the installer's backup tab.
2. Connect the FM-1 with a **USB data cable** (not a charge-only cable) to a Mac/PC with **Chrome or Edge**.
3. Open the web installer, click Connect and allow MIDI. The update runs over USB MIDI SysEx.
4. Choose the Tranquility Bass `.fwsc` and install. **Leave the cable connected until it says done.**
5. **Way back:** the installers offer "return to official V15/V16", or use M-VAVE's own updater.
6. **If it won't boot:** the FM-1 has a ROM recovery mode (USB device "WL82 UBOOT"). You reach it by holding OCT− and OCT+ while powering on, or after three failed boots. Unbrick tools: jl-uboot-tool / MvaveFM1Unbricker, M-Flasher, or an RP2040 "FM-1 Transporter".
7. Newer units have a different flash chip (UC25HQ80, shows as FLASH B36014). Check before using any optional bootloader.

## Licence

CC0 1.0 (public domain), see LICENSE. The hardware layer we'll build on, felucca-bsp, is MPL-2.0. Its files keep that licence.

## Try it

Browser preview: every push builds `web/index.html` (Actions → browser-preview → artifact). Open it in Chrome and press POWER ON.

## Sound bites

The 11 upper keys fire mission transmissions (quindar tone, radio voice). CAPCOM VOX (KEYS page, patch 5) plays the
last one pitched across the lower keys, and the COMMS layer lets them drift in by themselves. To change them, put
WAV/MP3 files in `clips/` (sorted by name, "03 eagle has landed.mp3" shows as EAGLE HAS LANDED) and run
`python3 tools/make_clips.py`. It writes `app/fw/clips_data.c`. All clips come from NASA's historical sounds (https://www.nasa.gov/historical-sounds/) and are public domain.

The clips in `clips/` are NASA mission audio (Mercury 6, Apollo 11, 12, 13), plus Sputnik 1's beacon and a Morse
"APOLLO 11". `clips/pad/` holds VAN-ALLEN CHORUS: "chorus" plasma waves in Earth's radiation belts, recorded by the
EMFISIS instrument on NASA's Van Allen Probes (University of Iowa). It loops as the 5th key sound.

## Print

- [Flight card](app/docs/print/tranquility-bass-card.pdf): four on an A4. Cut at the corner marks and fold in the middle for a 85.6 x 54 mm card.
- [Print sheet](app/docs/print/tranquility-bass-print.pdf): panel skin, stickers, flight manual (A4, 1:1).
- [Skin cut file](app/docs/print/tranquility-bass-skin-cut.svg) for a vinyl cutter or laser.

Made by `tools/make_card.py` and `tools/make_print.py`.
