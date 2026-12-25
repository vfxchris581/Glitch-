# DSP design

```
guitar -> [2x-8x up] -> input stage -> comparator edges -> phase-locked loop -> pulses -> gate -+-> Mix  -> [down] -> tone -> out
                |          (InputStage)                    (PhaseLockedLoop)                    |
                +--------------------------------------------------------------------------- VCA-+
                               GlitchBehaviour: knobs and lock-up timer -> circuit values
```

| File (`src/dsp`) | Role |
|---|---|
| `InputStage` | Frequency tracking: coupling caps, preamp clipping, conditioning filter, peak-relative comparator |
| `PhaseLockedLoop` | Phase comparators 1 and 2, loop filter, VCO, divider, band-limited output edges |
| `GlitchBehaviour` | Converts the panel to volts, seconds and hertz; runs lock-up |
| `CircuitModel` | One complete circuit, with carrier and gate |
| `GlitchEngine` | Stereo, oversampling, routing, levels, smoothing |
| `Halfband` | Elliptic half-band resampling |

| `EffectChain` | Puts chop, plate and curves around the engine |
| `Chop` | Step position, pattern, step shape, smoothing |
| `PlateReverb` | Dattorro's plate |
| `Curve`, `CurvePlayer` | Editing and playing drawn shapes |

The library has no JUCE dependency.

```
GlitchEngine -> Chop --------------+-> out
      |           +- Chop Send -+  |
      +- Plate Send ------------+-> PlateReverb
```

## Why event-driven

The loop's character is in the timing of its edges. A comparator that reacts on the next sample instead of at the right
moment adds jitter, and six octaves up that jitter is multiplied by 64. Each input, divider and VCO edge is therefore
placed inside the internal sample (at least 352.8 kHz) where it happens, and the loop is integrated between edges.
The same edge times drive a band-limited step, so the pulses do not alias.

## What the knobs do

**Confusion** removes the conditioning in front of the comparator: the low-pass opens from 600 Hz to 6.5 kHz, thresholds
fall from 80 % to 6 % of the tracked peak, and the preamp starts to clip. Harmonics then cross the threshold as well as
the fundamental. In the upper half, comparator 1 joins in, which will lock to harmonics.

**Glitch** acts on the loop. The comparator's error leaks into the VCO pin, damping falls, the loop speeds up, and the
capacitor leaks, so even a held note carries an error pulse in every cycle. The output is also XORed with those pulses.

**Lock-Up** waits for the loop to lose the note. Then it starves the loop filter for up to 2.2 s, so the VCO hangs where
the error left it. It also enlarges the capacitor and lets the pulses ring on after the string stops.

They depend on each other: Lock-Up has nothing to hold without errors, Glitch amplifies whatever errors Confusion causes,
and Confusion's errors depend on the pickup, the note and how hard it is played.

## Curves inside the loop

A curve cannot simply retune the VCO: a locked loop would pull it straight back. So the loop's *reference* is changed.
While a pitch curve is active, `CircuitModel` replaces the comparator's edges with an oscillator running at the period the
comparator last measured, moved by the curve. Harmonics, chords and Confusion upset that measurement as before, so the
circuit still glitches on what you play.

For **Pitch**, the VCO is scaled by the same ratio at the same moment (two-point modulation, as in radio synthesisers).
The loop stays locked, and a jump is heard at once instead of at the loop's own speed. **PLL Reference** does not get this
treatment: the loop has to chase the drawing, and you hear it do so. **Multiplier** changes the feedback divider.

Glitch, Confusion, Lock-Up and the chop's controls are moved exactly as their knobs would be. A flat drawing gives
bit-identical output to the knob at that value.

When no curve needs it, none of this runs, and the output is bit-identical to version 0.9.

## Chop

Locked to the host, the step is calculated from the song position on every sample rather than counted, so it cannot drift.
The 5 samples of latency are allowed for. All level changes pass through a two-pole smoother.

## Plate

J. Dattorro, "Effect Design, Part 1", JAES 45 (1997), with the delay lengths scaled to the host rate and cubic interpolation
in the modulated all-passes. The loop gain is calculated from the decay time in seconds.

## Threads

Drawing happens on the message thread. A finished curve is rendered to a 2049-point table and handed over through a
lock-free triple buffer. The audio thread never waits, locks or allocates.

## Original Mode

Pins every advanced control to the value the model was voiced at. Input and Output stay active because they only match
the plugin to your interface: 0 dBFS is taken as 2 V peak at the jack.

## Latency

The anti-aliasing filters delay the signal by about 5 samples at 44.1 to 96 kHz and 3 at 176.4 and 192 kHz. This is
reported to the host, and bypass is delayed to match.

The loop itself needs time to reach a new note, as a real one does. An octave jump takes about 90 ms. That glide is part
of the sound. Tracking shortens it.
