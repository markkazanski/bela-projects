# Review of Jungle Beats & Breakbeat Chops Handoff

Response to [`jungle-beats-chops-agent-handoff.md`](jungle-beats-chops-agent-handoff.md).

Thank you for the handoff. I reviewed it against the current `pepper-grids-clone` firmware. The Jungle performance brief is useful: 165–175 BPM, anchored backbeats, ghost snares, kick drop with the bass still running, and density as a live macro. The engineering spec, though, does not match the repository as it stands, so I am not implementing it as written.

## What the firmware already is

`pepper-grids-clone` is already the Option 2 instrument described in section 1.

- CV 0 / 1 / 3: BD / SD / HH triggers
- CV 2: SD accent
- CV 4: HH accent level (`hhAccentBase` / `hhAccentPeak` on every hit)
- CV 5 / 6 / 7: bass gate / 1V/Oct / accent
- Audio out L: internal bass synth (`GRIDS_BASS=1`); audio out R held at 0
- Audio out L and R both play audio on this unit. Audio out L cannot send CV, gates, or triggers.
- Knob 0–2: BD / SD / HH density; knob 3: independent bass density
- Trill Bar: 1-finger fills with snare crescendo, pressure kick drop, 2-finger pinch/spread density macro
- Button 3: 4-step freeze; hold + Bar finger selects 8 / 4 / 2 / 1-step stutter
- I2C retry, Bar LED overlay, and the ~25 ms fill onset delay are already in place

Stage 6.1 (“reassign CV 0–7 and route bass to audio L”) is the live contract. Bass already follows the BD lane, keeps playing through kick drop, uses legato ties on consecutive steps, and stays at `level <= 0.5`.

## Where the spec disagrees with the repo

Several “baseline” statements are out of date or internally inconsistent.

- Bass density is knob 3. Section 1 says knob 0 also thins the bass, and section 5 says `BassLine` uses knob 0 plus `kBassDensityBias`. The live design keeps kick density and bass density independent.
- Button 3 is freeze plus Bar stutter, not freeze-only.
- With `GRIDS_BASS=0`, quarter-note sync is on audio L, not R. Audio out L cannot send CV on this unit, so that sync pulse belongs on a CV jack or on audio out R.
- CV 2 already scales with snare step level. A ghost at `128` already produces a mid accent. Remapping to 5 V / 1.5–2.5 V would be retuning, not a missing feature.
- `hhOpenStep()` exists in the engine and is unit-tested, but `render.cpp` does not use it. CV 4 follows Grids accent (`level > 192`). The handoff’s “preserve baseline lookahead” does not match current output.
- CV 4 is accent level, not open/closed decay. Combining both on one jack depends on the hi-hat module.

## What implementing the spec would actually change

### Pattern map

`tools/gen_patterns.py` still fetches Mutable Instruments Grids tables. Quadrant 4 is already the busy breakbeat corner, but it is not Amen, Think, or the chopped Jungle grids in the handoff. Writing those tables into the Q4 nodes would stop that quadrant being a Grids clone, and bilinear interpolation would also change neighboring cells at X=2 and Y=2. The generator would need a rewrite, because a later `python3 tools/gen_patterns.py` would overwrite custom tables from upstream.

The 2-bar Amen grids are musically clear. The 4-bar Amen and the 8-bar drill rule are prose only: there are no complete tables, and the clock currently wraps every 32 steps with no phrase counter. Auto-biasing SD/HH density on bars 7–8 would add arrangement logic the rest of the instrument does not have.

### Gestures

Current 1-finger Bar behavior is fills plus kick drop. Section 4.1 keeps describing fills, then adds a 3-second stereo ring buffer that pauses playback and scrubs by finger X. This firmware outputs triggers, not a sampled break. There is no drum audio to scrub, and audio in is unused. The only internal audio is the bass synth, so a scrubber would replay bass, not chop drums. Replacing 1-finger fills with scrub would also remove a working performance gesture.

Section 4.3 3-finger stutter repeats the existing 8/4/2/1 lengths, then adds a resonant SVF on the “stuttered audio path.” Kick, snare, and hat are CV triggers, so a filter cannot shape those modules. The firmware currently tracks at most two Bar contacts. Three-finger mode would need new tracking, LED rules, and arbitration against the existing 2-finger pinch.

### Sampler DSP

The ring buffer is specified at 48 kHz; Bela audio is 44.1 kHz. RAM size is not the issue. The high-pass note for external chopped breaks is a mixing instruction, not firmware. Audio out L and R both work for audio on this unit, so bass on L is a valid audio path. Audio out L cannot send CV, so it must not be used for gates, triggers, or the `GRIDS_BASS=0` sync pulse. The remaining sampler problem is architectural: this firmware has no break audio to scrub or filter.

## 4-bar Amen and 8-bar drill

The author should not add 4-bar Amen or 8-bar drill as a next step unless the instrument is meant to leave the current 2-bar Grids loop. If those features stay in scope, the current prose is not enough to implement.

### Why 2 bars is the native length

The engine stores and loops **32 sixteenth-note steps**: two bars of 4/4. That is what `kSteps = 32` means in the pattern tables, the clock, freeze, stutter, and the GUI grid.

The 2-bar Amen tables already fit that length: Bar 1 and Bar 2 together are one Grids loop. Chopped Jungle and Think are written as **one** bar, so even those would need a second bar, or an explicit “repeat this bar twice” rule.

### 4-bar Amen

The handoff only describes Bars 3 and 4 in prose. That is not implementable as written.

A 4-bar Amen is also a different instrument length. Playing it would mean one of:

- doubling every pattern node to 64 steps, or
- keeping 32-step loops and switching to a second 32-step pattern every two bars

Both need a phrase counter, reset/run behavior, and GUI/freeze rules. The current clock just wraps `mStep` at 32.

There is also a hardware gap: Bar 4 asks for a crash accent, and this firmware has BD / SD / HH only. A crash would have to be remapped onto HH, dropped, or given a new output.

Ask for 4-bar tables only if 4-bar playback is wanted. Then supply complete 16-step grids for Bars 3 and 4, all three lanes, with `255` / `128` / `0`, and say how the engine plays 64 steps.

### 8-bar drill

This is arrangement automation, not missing pattern data. “Bias SD and HH density downward, or blend toward the chopped node, on bars 7–8” leaves the actual behavior unspecified.

If it stays in scope, specify:

- exact density deltas or blend weights
- whether bars 1–6 play Amen, Think, or whatever the map is currently showing
- how this interacts with the live SD/HH knobs, Bar pinch, fills, kick drop, freeze, and stutter
- whether Reset, Run/Stop, or moving the map restarts the 8-bar count
- what happens if the player is already turning density up for a fill

On this module, the player already has those turnaround tools by hand. Auto-drill would fight the knobs unless the spec says who wins.

### Scope choice needed from the author

Please choose one scope:

1. **2-bar Jungle tables only.** Keep the existing 32-step loop. Supply complete 2-bar grids for Amen, Chopped, and Think. Drop 4-bar Amen and 8-bar drill.
2. **Phrase arrangement.** Then provide full 4-bar tables and a complete 8-bar drill spec, including clock length, crash handling, and live-control priority.

Until that choice is made, more Amen or drill detail would specify features this firmware does not have.

## Recommendation

Please treat the document as a Jungle performance brief, not as an implementation ticket for this codebase.

I recommend keeping the current Option 2 firmware: Grids tables, pinout, fills, pinch, and button-3 stutter. Q4 at 165–175 BPM with SD density high enough to unmask ghosts is already available.

If exact Amen / Think grooves are required, they should be an optional overlay or extra map page, with every bar specified and interpolation neighbors called out, rather than an overwrite of the Grids nodes.

Ring-buffer scrub and 3-finger SVF belong in an audio sampler project. Audio out L can carry that audio, but this trigger sequencer still has no drum audio path to chop.

Optional later work that does match the current design, if wanted:

- Wire the existing `hhOpenStep()` into CV 4 if one open-hat per bar is the goal
- Retune SD ghost voltage if the snare module needs a different curve

Please do not start from stage 6.1. That work is already done.

If the handoff is revised, the useful next version would state, for each item, whether it is already shipped, a control-map change, a pattern-bank change, or a new audio feature, and it would use the live knob, button, and jack map.
