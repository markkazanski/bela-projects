# Pepper Grids clone

Independent Bela + Pepper project: Grids-style sequencer (BD / SD / HH) plus a bass voice that follows the kick lane, with gate / 1V/Oct pitch / accent CVs and a built-in bass synth on audio out L. Control with Pepper knobs and buttons, Trill Square (pattern X/Y) and Trill Bar (fills). **Internal clock only** — CV input jacks are not used (Eurorack +12 V, knob-only mode).

## Deploy

```sh
./deploy.sh
```

(`rsync --delete` of `project/` only — do **not** sync the repo root onto Bela.)

Open `pepper-grids-clone` in the Bela IDE and run.

## Pattern view (browser)

While the project is running, open **http://bela.local/gui** (or use the **GUI** button in the Bela IDE). The view is read-only: a **5×5 map** with the current pattern position and a **4×32** grid (BD / SD / HH / BASS) showing step levels, density gating, accents, playhead, freeze/stutter loop (with its length), and Bar fill state. Set `GRIDS_GUI` to `0` in [PepperPins.h](project/PepperPins.h) to disable the GUI task.

## Hardware bring-up

### 1. I/O test mode

In [PepperPins.h](project/PepperPins.h) set `GRIDS_HW_TEST` to `1`, deploy, run.

- CV outs 0–7 pulse in order (~0.5 s each); the LED with the same index should flash. Wrong order → fix `kLedPins[]`.
- Adjust `trigHigh` in [PepperPins.h](project/PepperPins.h) if CV pulses are low.
- Console prints `k0..k7` each step; knobs should read ~0.00 CCW and ~1.00 CW on +12 V.
- Button lines show `button N raw=0|1`; if press appears as `low`, set `kButtonActiveHigh` to `false`.

Set `GRIDS_HW_TEST` back to `0` when done.

### 2. Trill calibration

In [TrillInput.h](project/TrillInput.h) set `GRIDS_TRILL_DEBUG` to `1`, deploy, run. Console shows raw Bar/Square values at ~1 Hz per sensor (still chatty—use only while calibrating).

Constants below reflect the Nov 2025 bring-up log (edit `namespace Cfg` in [TrillInput.cpp](project/TrillInput.cpp) if your sensors differ):

| Constant | Set from |
|----------|----------|
| `kBarSizeMin` / `kBarSizeMax` | Bar `size` light vs firm touch |
| `kKickDropOn` / `kKickDropOff` | Firm press vs release (0.70 / 0.50 norm; hysteresis) |
| `kSquareSizeMin` / `kSquareSizeMax` | Fingertip vs palm graze `sz` |
| `kSquareXMin` / `kSquareXMax` | Left vs right corner `xR` (unit: 0.13 / 0.91) |
| `kSquareYMin` / `kSquareYMax` | Top vs bottom corner `yR` (unit: 0.08 / 0.90) |
| `kSquareInvertX` / `kSquareInvertY` / `kSquareSwapXY` | Pad orientation vs `map` |

Set `GRIDS_TRILL_DEBUG` to `0` when done.

**Square corners:** Grids nodes sit on the pad corners. Slide into a corner — the firmware keeps the last good axis while the sensor drops to one dimension (`mode=edgeX` or `edgeY` in debug). A cold tap that only registers on one axis is ignored to avoid ghosts. While dragging, each axis follows the reading nearest the previous position (same idea as the Bar), so a resting hand or phantom blob does not pull the map away.

**Bar tracking:** With one finger held, the Bar follows the contact nearest the previous position (debug `fi=` index) instead of jumping to the largest blob. Two-finger pinch/spread enters density mode instead (see below).

**Bar density macro:** Two fingers on the Bar (minimum separation `kBarPinchMinSep` in [TrillInput.cpp](project/TrillInput.cpp)) enter **density mode**. Pinch (closer) thins all four voices evenly; spread (wider) makes them busier, relative to the finger distance at touchdown. Knob mix is preserved (silent voices stay silent). Lift both fingers to snap back to knob densities. One-finger holds still need ~25 ms (`kBarFillOnsetUs`) before fills engage so a quick second finger does not flicker a fill.

**Bar LED display:** While any finger is on the Bar, all ten Pepper LEDs show touch position instead of run/fill/status: one finger lights a single LED that tracks left/right along the row; two fingers light two LEDs at each contact so the gap between lit LEDs matches finger spacing. The display follows live touch (not the fill release tail). If the LED direction is opposite the Bar, set `kBarLedInvert` to `true` in `namespace Cfg` in [TrillInput.cpp](project/TrillInput.cpp).

**Square LED display:** While the Bar is idle, touching the Square replaces the step-quarter LEDs (indices 4–7) with a **2×2 map**: one lit LED tracks which quadrant of the pad you are in (low/high X and Y). LED 8 stays solid while the Square owns the map after you lift your finger (latched); Bar fill still wins LED 8 while the Bar is held. If the Square drops off I2C, LED 8 blinks (~2 Hz) until it recovers. Bar touch still overrides all LEDs.

**Bar fills:** While the Bar is held with one finger, alternating snare and hi-hat hits fire at the zone rate. Snare loudness **crescendos** over about one bar (`kFillRampSteps` in [FillRamp.h](project/FillRamp.h)) with a slight end-weighted curve; light pressure adds a small boost on top. Fill hi-hats stay at `hhAccentBase` (no ramp) so the snare build stays forward. Releasing the Bar resets the ramp. Firm pressure still triggers kick drop (BD muted).

**Bar stutter (button 3):** Holding button 3 freezes a 4-step loop starting at the current step. Touch the Bar while holding and the first finger's position picks the loop length by quarter, left to right: **8, 4, 2, 1** steps (`kStutterLens` in [Stutter.h](project/Stutter.h), with a small hysteresis band at each edge). Slide to change the length live; lift the finger to go back to 4 steps. While button 3 is held the Bar only sets the length — no fills, kick drop, SD/HH mute, density macro or Bar chaos — so every voice, including the bass and its CVs, replays the looped steps. The clock keeps running underneath, so releasing button 3 drops back into the pattern in time.

### I2C errors

A single failed read (`errno 121`, Remote I/O error) usually means the sensor did not ACK: polling too fast while a scan is in progress, a stale I2C file descriptor, or wiring/noise. Square and Bar run in **separate aux tasks** at **12 ms** and **10 ms** (`kSquarePollUs` / `kBarPollUs` in [TrillInput.cpp](project/TrillInput.cpp)), matching Bela’s Trill examples instead of the old 5 ms shared loop.

At **startup**, each sensor is initialised up to **5** times (`kSetupAttempts`, 300 ms apart). If one still fails, the project runs anyway: knobs 4/5 drive the map until the Square comes up; the aux task keeps retrying until `Trill … recovered` appears. `printDetails()` runs only on the **first** successful init, not on later recoveries.

On **read failure** while running, the firmware clears touch state, may print `Trill … read error, retrying` (rate-limited ~2 s per device), closes the I2C fd, and calls `setup()` again (500 ms between attempts; after 3 failed attempts, 2 s until the device comes back). Keep fingers off the sensor briefly after recovery so baseline settles. Short recovery logs avoid Bela’s “printing too quickly” IDE warning during flaky I2C.

On **firmware 2** (Bar/Square), `reset` / `setScanTrigger` “failed to write” lines during setup are normal library noise. Treat **`Unable to identify device`** as the real failure (sensor did not answer).

If errors persist:

- Run `i2cdetect -y -r 1` several times; `0x20` and `0x28` should always appear.
- Shorten Hub cabling, reseat connectors, route away from the Eurorack ribbon/PSU.
- Try raising `kSquarePollUs` to `20000` to rule out timing vs. hardware.

### 3. Normal run checklist

- [ ] Knob 6 centre ≈ 140 BPM
- [ ] Knobs 0–2: BD / SD / HH density; knob 3: bass density; knobs 4/5: map X/Y
- [ ] Knob 7: Feel (CCW half = swing; CW half = looseness + chaos)
- [ ] Buttons: run/stop, reset, clear Square latch, hold freeze
- [ ] Stutter: hold button 3 and slide one finger along the Bar — 8 / 4 / 2 / 1-step loops left to right, no fills or kick drop while held, lift the finger for 4 steps, release button 3 to rejoin the running pattern
- [ ] Bar: all rate zones; light touch keeps BD; hard press kick drop
- [ ] Bar: one finger — one LED tracks along the row; two fingers — two LEDs show spacing
- [ ] Bar: two-finger pinch thins, spread fattens; release restores knob densities
- [ ] Square: latch, knob takeover, palm ignored; LEDs 4–7 track quadrant while touching; LED 8 latched or blinks on I2C loss
- [ ] Drums: **CV 0 / 1 / 3** → BD / SD / HH triggers; **CV 2** → snare accent
- [ ] Hi-hat: **CV 4** level on every hit (`hhAccentBase` / `hhAccentPeak`)
- [ ] Bass synth: **audio out L** → mixer/line in; follows the kick lane, knob 3 thins/fattens it, keeps playing during Bar kick drop, stops on run/stop and reset
- [ ] Bass CV: **CV 5** gate, **CV 6** pitch (1V/Oct, see calibration below), **CV 7** accent → external mono voice; matches the audio out L line
- [ ] Audio out R: quarter-note sync (~5 ms pulse every 4 steps, not swung; same with bass on L)
- [ ] Jungle nodes (map knobs 4/5 or Square): snap to **Amen** `(192,192)`, **Chopped** `(192,128)`, **Think** `(128,192)` within ~±2; with Feel CCW half (≤50%), chaos off there even if the Bar is touched — exact breaks including SD ghosts at `128` when SD density is high enough
- [ ] No underruns; CPU stable

Record any pin or polarity changes in the `PepperPins.h` comment block.

## Control map

| Knob | Function |
|------|----------|
| 0 / 1 / 2 | BD / SD / HH density (CCW = silent) |
| 3 | Bass density (CCW = silent) |
| 4 / 5 | Map X / Y |
| 6 | Tempo 40–240 BPM |
| 7 | Feel: 0–50% swing; 50–100% looseness + chaos (Trill Bar adds chaos on touch, except on snapped Jungle nodes with Feel CCW half) |

| Button | Function |
|--------|----------|
| 0 | Run / stop (toggle) |
| 1 | Reset pattern |
| 2 | Clear Square latch |
| 3 | Hold: freeze 4-step loop; touch the Bar while holding for an 8/4/2/1-step stutter (see below) |

| Audio out | Signal |
|-----------|--------|
| L | Bass line synth when `GRIDS_BASS=1` (see below); silent when `GRIDS_BASS=0` |
| R | Quarter-note sync always (1 pulse/beat on step % 4; ~5 ms at `trigHigh`; not swung), including while bass plays on L |

### Jungle nodes (Scope 1)

Three corners of the 5×5 map use fixed break transcriptions (nodes at grid `(3,3)`, `(3,2)`, `(2,3)`). Map coordinates **192,192** (Amen), **192,128** (Chopped), and **128,192** (Think) snap when both axes are within about ±2 of those values. With **Feel** in the CCW half (swing only, knob 7 ≤ centre), **chaos is forced off** on those snapped points even if the Trill Bar is touched, so patterns match the tables. Past 50% Feel or away from those snaps, chaos behaves as before. Ghost snares at level `128` only fire when SD density is high enough to pass them through the Grids threshold.

| CV out | Signal |
|--------|--------|
| 0 | BD trigger (~5 ms) |
| 1 | SD trigger (~5 ms) |
| 2 | SD accent (gate-style, high with accented snare triggers) |
| 3 | HH trigger (~5 ms) |
| 4 | HH accent level (every hit, `hhAccentBase` / `hhAccentPeak`) |
| 5 | Bass gate |
| 6 | Bass pitch, 1V/Oct relative to `rootMidi` |
| 7 | Bass accent (high with the gate on accented bass notes) |

**Hi-hat accent (CV 4):** Every HH trigger sends a voltage in a narrow range—unaccented steps use `hhAccentBase`, accented steps use `hhAccentPeak` (defaults 0.35 / 0.55). Trill Bar fill hats are fixed at `hhAccentBase`. Set `hhAccentBase` to `0` if your module needs a gate-only accent input.

**Bass CV (CV 5–7):** Driven by [BassCvOut.cpp](project/BassCvOut.cpp) from the same notes as the audio out L synth (and still driven with `GRIDS_BASS` set to `0`). The gate opens with the note (same swing/looseness delay as the kick) and stays high for `gateFrac` of a step (default half). When the next step also plays, the gate is held into it (legato) so an external envelope does not re-trigger; otherwise a back-to-back note drops the gate ~1 ms first. Pitch updates at the note start and holds between notes. Accent follows the gate on accented notes.

**1V/Oct calibration (CV 6):** Pitch DAC value = `pitchOffset + semitones / 12 × pitchPerOct`, in `BassCvCalib` in [BassConfig.h](project/BassConfig.h) (`gCalib.bassCv`). The default `pitchPerOct = 0.2` assumes DAC 0..1 = 0..5 V. Measure CV 6 on the root and the octave with a multimeter or tuner, set `pitchPerOct` so the difference is exactly 1 V, then use `pitchOffset` to move the root. Check across at least three octaves by temporarily adding wider intervals to `kBassDegrees`. `gateHigh` sets the gate/accent level.

## Bass line (audio out L, CV 5–7)

A mono synth in [BassVoice.cpp](project/BassVoice.cpp) (PolyBLEP saw or square → resonant lowpass → decaying amp and filter envelopes, with glide) plays a line generated by [BassLine.cpp](project/BassLine.cpp):

- **Rhythm:** reads the Grids **BD** lane at the current map position, with the kick's chaos perturbation. Its density is **knob 3** plus `kBassDensityBias`: with knobs 0 and 3 at the same position it plays on every kick and also on near-threshold "ghost kick" steps; turn knob 3 down for a sparser bass, or up for a busier one, independent of the kick. The Bar density macro scales both. Swing and looseness use the kick's timing.
- **Pitch:** Grids gives each step a level (0–255); the bass quantizes it to `kBassDegrees` (default minor pentatonic + octave, in semitones above `rootMidi`). The first step of each 16-step bar plays the root. Accented steps (level > 192) play the root, or the octave on odd beats. Lower levels walk down the table, so strong beats anchor the root and ghost steps become passing notes. Moving the Square changes the rhythm and the melody together.
- **Feel:** accents open the filter further and play louder. When the next step also plays, the note is tied and glides into it.
- **Interaction:** a hard Bar press (kick drop) mutes the kick but **not** the bass. Freeze loops the bass with the drums. Run/stop and reset release the note.

Tune in [BassConfig.h](project/BassConfig.h): `BassParams` (`rootMidi`, `wave`, `cutoffHz`, `resonance`, `envAmountOct`, `accentBoost`, `decayMs`, `filterDecayMs`, `glideMs`, `level`), `kBassDegrees` and `kBassDensityBias`. The jack is DC-coupled; keep `level` ≤ 0.5 (about ±2.5 V) for line/mixer inputs.

## Trill Hub

Bus 1: Bar `0x20`, Square `0x28`.

```sh
i2cdetect -y -r 1
```

## Host tests

```sh
cmake -S test -B build && cmake --build build && ctest --test-dir build
```

Covers the Grids engine, the bass line pattern logic, the bass gate/pitch/accent CV timing, and a bass voice sanity check.

Regenerate patterns: `python3 tools/gen_patterns.py` (upstream Grids, then Jungle overrides on nodes 1, 21, and 5)

## Licence

GPLv3 — see [LICENSE](LICENSE). Pattern tables from Mutable Instruments Grids.