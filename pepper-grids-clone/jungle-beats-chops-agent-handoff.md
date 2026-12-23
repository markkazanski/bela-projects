# Agent Handoff Specification: Implementing Jungle Beats & Breakbeat Chops in `pepper-grids-clone`

This handoff specification defines the complete engineering requirements for implementing **Jungle beats**, **breakbeat pattern variations**, and **real-time gestural breakbeat chops** inside the `pepper-grids-clone` firmware on the **Bela Pepper (Rev2)** Eurorack platform. It synthesizes the baseline repository architecture—specifically `PepperPins.h`, `TrillInput.h`, `TrillInput.cpp`, `FillRamp.h`, `BassVoice.cpp`, `BassLine.cpp`, `BassConfig.h`, and `tools/gen_patterns.py`—with the **Option 2 (3 Drums + 1 Bass)** hardware output allocation and the multi-touch **Trill Bar** (`0x20`) performance gesture suite. Where features extend beyond the baseline repository (Option 2 CV/Audio routing, Quadrant 4 Jungle pattern tables, 8-bar drill turnaround logic, 1-finger ring-buffer scrubbing, and 3-finger quantized sub-loop stutter with resonant filtering), they are explicitly scoped for implementation.

---

## 1. System Architecture & Option 2 Hardware Contract

The baseline `pepper-grids-clone` project runs as an independent C++ Bela + Pepper sequencer operating on an internal clock (Eurorack +12V, knob-only mode, with CV input jacks unused). While the original repository assigns CV outputs 0–3 to four drum triggers (BD, SD, HH, FM) and Audio Out R to the internal bass synth, the **Option 2 Refactor** reallocates Pepper's 8 physical CV outputs and Audio Out Left to support three drum voices with snare/hi-hat accent expression alongside a full external/internal monophonic bass voice.

In this refactored architecture, the 4th FM mirrored drum lane is retired from physical CV output so that the bass voice receives dedicated Gate, 1V/Oct Pitch, and Accent CV jacks. The table below establishes the exact hardware port mapping that the firmware must target in `PepperPins.h` and `render()`.

| Hardware Port | Signal Name | Electrical Format | Sequencer / DSP Role |
| :--- | :--- | :--- | :--- |
| **CV Out 0** | **BD Trigger** | +5V pulse (~5 ms) | Triggers external kick drum module; muted during Bar kick drops. |
| **CV Out 1** | **SD Trigger** | +5V pulse (~5 ms) | Triggers external snare drum module for main backbeats and ghost notes. |
| **CV Out 2** | **SD Accent** | Gate / voltage (0–5V) | Separates main backbeat hits (`255`) from 30–50% velocity ghost snares (`128`). |
| **CV Out 3** | **HH Trigger** | +5V pulse (~5 ms) | Triggers external hi-hat or ride cymbal voice. |
| **CV Out 4** | **HH Accent / Decay** | Unipolar CV (0–5V) | Outputs `hhAccentBase` / `hhAccentPeak` or open/closed decay CV (~1 ms pre-trigger). |
| **CV Out 5** | **Bass Gate** | +5V gate / slide | Drives external bass envelope; stays high across tied steps for legato glide. |
| **CV Out 6** | **Bass Pitch** | Quantized 1V/Oct (0–5V) | Outputs scale-quantized pitch CV derived from `kBassDegrees` above `rootMidi`. |
| **CV Out 7** | **Bass Accent** | Unipolar CV (0–5V) | Drives external VCF cutoff / VCA accent depth on accented bass steps. |
| **Audio Out L** | **Synth Bass Audio** | DC-coupled audio | Internal monophonic DSP bass (`BassVoice.cpp`) tracking CV 5–7; keep `level <= 0.5`. |
| **Audio Out R** | **Unused / Sync** | Optional +5V sync | Available for quarter-note clock pulse (`step % 4`) when `GRIDS_BASS` is `0`. |

Front-panel controls remain mapped to Pepper's 8 potentiometers and 4 pushbuttons, supplemented by the **Trill Square** (`0x28`) for 2D map navigation and the **Trill Bar** (`0x20`) for real-time breakbeat chopping. The control assignments below govern live Jungle performance and pattern density gating.

| Control | Parameter | Jungle Performance Function |
| :--- | :--- | :--- |
| **Knob 0** | **BD Density** | Gates kick triggers and proportionally thins/thickens the coupled bassline (`kBassDensityBias`). |
| **Knob 1** | **SD Density** | Controls snare threshold; higher settings (~70–90%) unmask syncopated ghost snares and rolls. |
| **Knob 2** | **HH Density** | Controls ride/hi-hat threshold; ~80–100% sustains continuous 16th-note ride momentum. |
| **Knob 3** | **Bass Density / Octave** | Scales bassline density bias and off-beat octave jump frequency. |
| **Knob 4** | **Map X** | Horizontal 5×5 matrix coordinate (3.5–4.0 selects high-syncopation Jungle/Amen nodes). |
| **Knob 5** | **Map Y** | Vertical 5×5 matrix coordinate (3.5–4.0 selects dense 16th/32nd breakbeat subdivisions). |
| **Knob 6** | **Tempo** | Master internal clock (40–240 BPM; center ~140 BPM; set past center for **160–175 BPM** Jungle). |
| **Knob 7** | **Feel** | CCW half (0–50%) applies swing to off-beat ghost notes; CW half (50–100%) adds looseness and chaos. |
| **Button 0** | **Run / Stop** | Toggles sequence playback and releases active bass notes. |
| **Button 1** | **Reset** | Resets pattern playhead to Step 0 and releases active bass notes. |
| **Button 2** | **Clear Square Latch** | Releases Trill Square map ownership back to Knobs 4 and 5. |
| **Button 3** | **Freeze Hold** | Momentarily loops a 4-step window across both drums and bass while held. |

---

## 2. Jungle & Breakbeat Pattern Specification (Quadrant 4 Matrix Nodes)

As documented in the *Jungle Beat Programming* source, Jungle beats are notated in **4/4 time at 160–175 BPM** on a 16th-note grid (`1 e & a 2 e & a 3 e & a 4 e & a`). Authentic rolling momentum depends on **anchor-and-mutate patterns** rather than random glitches: main kick and snare backbeats (beats 2 and 4) remain grounded while syncopated kicks, off-beat ghost snares at 30–50% velocity, and cymbal stutters wrap around them.

Inside the 5×5 pattern matrix, Jungle and Drum & Bass nodes occupy **Quadrant 4 (Top-Right: X = 3 to 4, Y = 3 to 4)**. The agent must encode three core breakbeat archetypes into `tools/gen_patterns.py` so that interpolating across Quadrant 4 transitions smoothly from the foundational 2-bar Amen groove into chopped 1-bar variations and rolling *Think*-break shuffles.

### 2.1 The Foundation: 2-Bar Amen Break (`X = 3.5, Y = 3.5`)

Derived from G. C. Coleman's 1969 performance on The Winstons' *"Amen, Brother"*, the 2-bar Amen loop anchors the snare backbeat on beats 2 and 4 while placing critical ghost snares (`s`, encoded at velocity `128`) on the `"a"` of beat 2 (step 8) and the `"&"` of beat 3 (step 10). Bar 1 pairs these ghost notes with an off-beat double kick (`K K`) on beat 3 `&`/`a` (steps 11–12), whereas Bar 2 shifts the final accented snare to beat `4 &` (step 15) as a syncopated turnaround.

The two tables below define the exact 16-step pattern encoding for Bar 1 and Bar 2, where `255` represents a full-accent hit (`K`, `S`, `R`), `128` represents a soft ghost hit (`s`), and `0` represents a rest (`.`).

**Amen Break — Bar 1 (Standard Groove):**

| Lane | 1 | e | & | a | 2 | e | & | a | 3 | e | & | a | 4 | e | & | a |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **HH / Ride (CV 3)** | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 |
| **SD (CV 1 / CV 2)** | 0 | 0 | 0 | 0 | 255 | 0 | 0 | 128 | 0 | 128 | 0 | 0 | 255 | 0 | 0 | 128 |
| **BD (CV 0)** | 255 | 0 | 255 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 255 | 255 | 0 | 0 | 0 | 0 |

**Amen Break — Bar 2 (Syncopated Turnaround):**

| Lane | 1 | e | & | a | 2 | e | & | a | 3 | e | & | a | 4 | e | & | a |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **HH / Ride (CV 3)** | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 0 |
| **SD (CV 1 / CV 2)** | 0 | 0 | 0 | 0 | 255 | 0 | 0 | 128 | 0 | 128 | 0 | 0 | 0 | 0 | 255 | 0 |
| **BD (CV 0)** | 255 | 0 | 255 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 255 | 0 | 0 | 0 | 0 | 0 |

When extending to the full 4-bar Amen phrase documented in the *Elephant Drums* transcription, Bar 3 omits the 4th-beat kick drop (`BD` on steps 1, 3, 11), and Bar 4 shifts the opening kick to `1 &` / `2` (steps 3–4), introduces a ghost snare pickup on step 2, and places a crash accent on beat 3 (step 11).

### 2.2 Chopped Jungle Variation (`X = 4.0, Y = 3.8`)

To emulate sampler-style break slicing directly inside the matrix, the Chopped Jungle node applies the **Anchor Beats 1 & 2, Chop 3 & 4** principle. The kick hits on `1` and `1 a` (steps 1 and 4) before dropping out entirely after beat 3 (step 9), while the snare doubles around beat 2 (`S . s S`), triggers early on beat `3 &` (step 11), and closes with a rapid 16th-note snare roll (`S s S`) on beat 4 (steps 14–16) accompanied by stuttered ride hits.

| Lane | 1 | e | & | a | 2 | e | & | a | 3 | e | & | a | 4 | e | & | a |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **HH / Ride (CV 3)** | 255 | 0 | 255 | 0 | 255 | 255 | 0 | 255 | 0 | 255 | 0 | 255 | 255 | 255 | 0 | 255 |
| **SD (CV 1 / CV 2)** | 0 | 0 | 0 | 0 | 255 | 0 | 128 | 255 | 0 | 0 | 255 | 0 | 0 | 255 | 128 | 255 |
| **BD (CV 0)** | 255 | 0 | 0 | 255 | 0 | 0 | 0 | 0 | 255 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

### 2.3 "Think" Break Shuffle (`X = 3.0, Y = 4.0`)

For smoother, atmospheric Jungle grooves in the style of LTJ Bukem, the *Think* Break node replaces the 8th-note ride pulse with a continuous 16th-note tambourine/shaker stream (`T`) on **CV Out 3**, using **CV Out 4** to modulate accent contrast across off-beats. The kick shifts to `1`, `2 &`, and `3 &` (steps 1, 7, 11) while retaining the signature ghost snares on steps 8, 10, and 16.

| Lane | 1 | e | & | a | 2 | e | & | a | 3 | e | & | a | 4 | e | & | a |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **HH / Tamb (CV 3)** | 255 | 128 | 255 | 128 | 255 | 128 | 255 | 128 | 255 | 128 | 255 | 128 | 255 | 128 | 255 | 128 |
| **SD (CV 1 / CV 2)** | 0 | 0 | 0 | 0 | 255 | 0 | 0 | 128 | 0 | 128 | 0 | 0 | 255 | 0 | 0 | 128 |
| **BD (CV 0)** | 255 | 0 | 0 | 0 | 0 | 0 | 255 | 0 | 0 | 0 | 255 | 0 | 0 | 0 | 0 | 0 |

### 2.4 Phrase-Level Turnaround Logic (8-Bar "Drill" Rule)

To prevent Jungle patterns from sounding like random noise, the sequencer should track a phrase counter across 8-bar cycles. Following the **8-Bar "Drill" Rule** from *Jungle Beat Programming*, bars 1 through 6 play the clean 2-bar Amen or *Think* groove, while bars 7 and 8 automatically bias **SD** and **HH** density thresholds downward (or blend toward the Chopped Variation node) to unleash fast snare rolls and stutters strictly as a turnaround into the next phrase.

---

## 3. Ghost-Note Dynamics, Envelope Tightening & Hi-Hat Articulation

Without quiet ghost snares (`128`) sitting between main backbeats (`255`), a Jungle pattern sounds stiff and mechanical. Under Option 2, **CV Out 2 (SD Accent)** and **CV Out 4 (HH Accent / Decay)** provide the voltage separation required to articulate these dynamics on external Eurorack drum modules.

1. **Snare Accent Scaling (CV Out 2):** Map step velocity levels above `192` to full accent voltage (`5.0V` / `trigHigh`), and ghost-note levels (`100–191`) to scaled unipolar voltage (`~1.5V–2.5V`, representing 30–50% velocity) or `0V` when driving a gate-only accent input.
2. **Hi-Hat Accent & Open-Hat Selection (CV Out 4):** Preserve the baseline `pepper-grids-clone` lookahead behavior: at the start of each 16-step bar (steps 0 and 16), scan for at most one hi-hat step with `gap >= 2` to the next hit (preferring off-beat `"&"` positions) to receive `hhAccentPeak` (`0.55` default) or `hhDecayOpen`, while all rapid 16th-note tambourine/ride hits receive `hhAccentBase` (`0.35` default) or `hhDecayClosed`. Updating CV Out 4 approximately `1 ms` before the CV Out 3 trigger ensures clean transient envelope tightening on fast 16th- and 32nd-note rolls so room tails do not turn into mud.

---

## 4. Real-Time Breakbeat Chops via Trill Bar (`0x20`)

Static pattern tables alone cannot replicate the live sampler chopping of 1990s Jungle. The **Trill Bar** (`0x20`), polled in a dedicated I2C auxiliary task at `10 ms` (`kBarPollUs = 10000`) alongside the **Trill Square** at `12 ms` (`kSquarePollUs = 12000`), implements three distinct multi-touch chop modes. Note that the baseline `pepper-grids-clone` enforces a `~25 ms` onset delay (`kBarFillOnsetUs`) before 1-finger actions engage so that a rapid 2- or 3-finger landing does not falsely trigger a fill.

### 4.1 1-Finger Gesture: Performance Fills, Kick Drop & Live Buffer Scrubbing

The baseline `pepper-grids-clone` maps a single finger on the Trill Bar to **zone-rated alternating Snare/Hi-Hat fills** with an end-weighted snare crescendo over one bar (`kFillRampSteps` in `FillRamp.h`), while fill hi-hats stay fixed at `hhAccentBase`. Touch size/pressure controls a hysteresis-gated **Kick Drop** (`kKickDropOn = 0.70`, `kKickDropOff = 0.50` normalized): light touch keeps **CV Out 0 (BD)** active, whereas firm pressure mutes **CV Out 0** for tension-building drum drops while keeping the bassline running.

To extend 1-finger control into true **sampler-style breakbeat scrubbing** when processing internal or external audio, configure a **3-second stereo circular ring buffer** in `render()` (requiring ~1.15 MB of RAM at 48 kHz) that continuously records the master DSP output. When 1-finger scrub mode is active, normal audio playback pauses and the normalized touch position `x` (`0.0` to `1.0`) drives a lag-filtered, linearly interpolated read head across the ring buffer, wrapped in a `5 ms` equal-power crossfade on touch-down and release to eliminate clicks.

### 4.2 2-Finger Gesture: Relative Density Macro (Pinch / Spread)

Already present in `TrillInput.cpp`, when two fingers touch the Trill Bar separated by at least `kBarPinchMinSep`, the firmware enters **relative density mode**. Pinching fingers closer together thins all active drum and bass voices evenly (for instant breakdown strips), while spreading fingers wider thickens the breakbeat toward continuous 16th-note rolls—strictly preserving the relative mix of Knobs 0–3 (voices turned fully CCW remain silent). Lifting both fingers immediately snaps densities back to the physical knob positions.

### 4.3 3-Finger Gesture: Quantized Sub-Loop Stutter & Resonant Filter Sweep

To deliver instant **beat-repeat glitch chops** without losing phase lock with the master tempo, the agent should implement a **non-blocking quantized sub-loop stutter** triggered whenever `numTouches >= 3`. The underlying 32-step master playhead continues advancing in the background while audio and trigger output lock onto a repeating sub-loop whose length is selected by the horizontal centroid (`X_avg`) of the three fingers. Simultaneously, the normalized span between the outermost fingers (`X_max - X_min`, clamped between `0.15` and `0.70`) sweeps a 2-pole **State Variable Filter (SVF)** placed in-line on the stuttered audio path.

The table below specifies the four centroid zones and their corresponding beat-repeat divisions.

| Trill Bar Zone | Centroid Range (`X_avg`) | Stutter Loop Size | Subdivision | Jungle Chop Character |
| :--- | :--- | :--- | :--- | :--- |
| **Zone 1 (Far Left)** | `0.00 – 0.25` | 8 sixteenth steps | 1/2 Bar Repeat | Half-bar break phrase repeat / tension loop. |
| **Zone 2 (Center Left)** | `0.25 – 0.50` | 4 sixteenth steps | 1/4 Bar Repeat | Quarter-note beat freeze. |
| **Zone 3 (Center Right)** | `0.50 – 0.75` | 2 sixteenth steps | 1/8 Bar Repeat | Rapid 8th-note snare/ride stutter roll. |
| **Zone 4 (Far Right)** | `0.75 – 1.00` | 1 sixteenth step | 1/16 Bar Repeat | High-speed 16th/32nd micro-glitch buzz. |

For the resonant SVF sweep, map the normalized finger spread `s` (`0.0` to `1.0`) exponentially to cutoff frequency from `200 Hz` to `12,000 Hz` and quadratically to resonance `Q` from `0.707` to `4.5`, smoothing both parameters with a single-pole lag (`alpha = 0.05`) at audio rate to prevent zipper noise. When `numTouches` drops below `3`, apply a `5 ms` equal-power crossfade back to the live running master playhead and reset the filter to neutral (`20,000 Hz`, `Q = 0.707`).

### 4.4 LED Bargraph Priority & I2C Fault Tolerance

While any finger touches the Trill Bar, all 10 Pepper LEDs override sequencer status and Trill Square 2×2 quadrant displays: 1 finger lights a single tracking LED, 2 fingers light two LEDs showing finger spacing, and 3 fingers light three LEDs tracking each contact. If either Trill sensor returns an `errno 121` I2C read error, the auxiliary task must clear touch state, rate-limit log output (~2 s), close the I2C file descriptor, and retry `setup()` (`500 ms` between attempts, `2 s` after 3 failures) while Knobs 4 and 5 seamlessly retain map control.

---

## 5. Bassline Coupling & Low-End Synchronization

In Jungle, sub-bass and Reese basslines must lock tightly to syncopated kick placements without muddying fast snare rolls. Under Option 2, `BassLine.cpp` and `BassVoice.cpp` drive both **CV Outs 5–7** and **Audio Out Left** (PolyBLEP saw/square into a resonant lowpass filter with decaying amp and filter envelopes).

1. **Rhythm & Kick-Drop Independence:** `BassLine.cpp` reads the **BD** lane at the current 5×5 map position using Knob 0's density plus `kBassDensityBias`, inheriting the kick's swing and looseness. Crucially, a 1-finger Trill Bar **Kick Drop** mutes **CV Out 0 (BD)** but **never** mutes the bassline, allowing the sub-bass to drop cleanly underneath soloed snare breaks.
2. **Quantized Pitch & Legato Slides:** Step `0` of every 16-step bar anchors to `rootMidi`. Accented steps (`level > 192`) play the root or octave (`+12` semitones) on odd beats, while lower-level ghost steps walk through `kBassDegrees` (default minor pentatonic + octave). Whenever two consecutive steps are active, **CV Out 5 (Bass Gate)** remains high across the step boundary to trigger a legato glide (`glideMs`) on both the internal `BassVoice` and external 1V/Oct VCOs via **CV Out 6**.
3. **Sub-Kick Reinforcement & Voltage Safety:** When layering external chopped breaks alongside the internal monophonic bass voice, high-pass the chopped drum break around `100–120 Hz` to clear low-end rumble so the sub-bass remains clean. Keep `BassParams::level <= 0.5` (~±2.5 V) on the DC-coupled Audio Out Left jack to prevent clipping downstream Eurorack mixers or resonant SVF stages.

---

## 6. Agent Implementation Sequence & Verification Protocol

The implementing agent should execute changes sequentially across five stages, verifying hardware I/O, generated pattern tables, multi-touch calibration, and host unit tests before flashing the Bela Pepper.

### 6.1 Pinout & Config Refactor (`PepperPins.h`, `BassConfig.h`)

Reassign CV outputs 0–7 to the Option 2 table and route `BassVoice` output to Audio Out Left (`audioWrite(context, n, 0, ...)`). Verify hardware I/O by setting `GRIDS_HW_TEST` to `1` in `PepperPins.h`, deploying, and confirming sequential 0.5 s pulses on CV 0–7 with matching LED flashes; reset `GRIDS_HW_TEST` to `0` when complete.

### 6.2 Pattern Table Generation (`tools/gen_patterns.py`)

Encode the 2-Bar Amen Break, Chopped Jungle Variation, and *Think* Break Shuffle into Quadrant 4 (`X = 3–4, Y = 3–4`), then run the generator script to update the C++ pattern headers:

```bash
python3 tools/gen_patterns.py
```

### 6.3 Multi-Touch Chop Engine (`TrillInput.cpp`, `FillRamp.h`, `render.cpp`)

Implement the 3-finger centroid/spread stutter engine with 2-pole SVF sweep and (if enabled) the 3-second ring-buffer scrubber for 1-finger mode. Calibrate `kBarSizeMin`/`Max` and `kKickDropOn`/`Off` using `GRIDS_TRILL_DEBUG = 1` in `TrillInput.h`, then reset to `0`.

### 6.4 Host Unit Tests & Deployment

Run the CMake host test suite covering the Grids engine, `BassLine` pattern logic, and `BassVoice` sanity checks, verify I2C sensors (`0x20` Bar, `0x28` Square) on bus 1, and deploy only `project/` to Bela:

```bash
cmake -S test -B build && cmake --build build && ctest --test-dir build
i2cdetect -y -r 1
./deploy.sh
```

### 6.5 Live Browser Verification

Open `http://bela.local/gui` while running at 165–175 BPM, sweep the Trill Square into Quadrant 4, and confirm on the 4×32 grid that ghost snares (`128`), open-hat decay selections, 1-finger kick drops, 2-finger density pinches, and 3-finger stutter slices all execute without audio underruns.
