# Tranquility Bass — firmware for the M-VAVE FM-1

80s boom-bap drum machine + generative space ambient + playable keys.
Version 0.2.0, browser prototype stage.

## What's in here

```
fw/        the firmware, plain C, no libc, no libm
  tqb.h      state + the 4-function platform contract
  dsp.h      oscillators, filters, fast math
  engine.c   sound: drums, bass, drone, pads, pulse, comms, ignite, liftoff, keys, echo, reverb
  main.c     boot, controls, pages
  ui.c       240x240 RGB565 screens (MISSION, BEAT, ORBIT, KEYS, MIX)
web/       browser preview: web.c glue, build.sh (clang -> wasm), template.html
test/      native harness: renders a scripted mission to out.wav, dumps screens, measures CPU
```

## Panel mapping (printed label → function)

| FM-1 | Tranquility Bass | | FM-1 | Tranquility Bass |
|---|---|---|---|---|
| MASTER | volume | | HOME | MISSION page |
| SELECT | DIAL (page-specific) | | SEQ | BEAT page |
| PRESETS | TEMPO | | FX | ORBIT page |
| ALGORITHM | SPACE (reverb) | | EDIT | KEYS page |
| KNOB1–4 | K1–K4 (page-specific) | | GLO | MIX page |
| PLAY/STOP | PLAY | | SEL | SHIFT |
| REC | FILL (hold) | | SAVE | scale LOCK |
| ENV | IGNITE | | ARP | RESEED |
| LFO | LIFTOFF | | OCT−/OCT+ | octave |

Keybed F..G: the 16 lower keys are notes (steps 1–16 on the BEAT page). The 11 upper keys are sharps. On the BEAT page, OP1–OP6, PIT and GLO select BD SD CP CH OH LT CB RS, MONO clears the row, and POLY and the last key step through patterns.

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

## Build the browser preview

```
cd web && ./build.sh     # needs clang with the wasm32 target + wasm-ld
```
Then embed `tqb.wasm` as base64 into `template.html` at `__WASM__`.

## Path to hardware (next session)

1. **Base:** felucca-bsp (MPL-2.0, community board support for JieLi chips: clocks, flash, USB MIDI, I2S, OTA loader). It gives us the hardware and leaves the sound engine to us.
2. **Wire up:** the I2S callback goes to `fw_audio`, the matrix/encoder scan to `fw_input`, and the ST7789 SPI push to `fw_draw` (full frame or dirty rows).
3. **Map controls:** the real FM-1 key matrix (11×6) and its 7 encoders go to our IDs in `tqb.h`.
4. **Build:** JieLi's pi32v2 clang only runs on Linux x86-64. On a Mac, use Docker as in Felucca's BUILDING.md, or a GitHub Actions workflow on your repo. The output is a `.fwsc` package.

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
