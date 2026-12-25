# User manual

Put PLL Glitch first in the chain, before amp and distortion. Play single notes to begin with: the circuit follows one
pitch at a time, and chords confuse it.

Set **Input** so that hard picking reaches about -6 dB on the IN meter. The circuit reacts to level, so this matters.

## The pedal

| Control | What it does |
|---|---|
| **Glitch** | Depth of the error. From a slight wobble to violent jumps. |
| **Confusion** | How hard it is to follow the guitar. Bright bridge pickups get confused sooner than neck pickups; hard picking sooner than soft. |
| **Lock-Up** | How long an error lasts. Notes hang on the wrong pitch and ring on after you stop. |
| **Frequency** | 1 to 6: octaves above your note. A to D: octaves 1 to 4 with a carrier mixed in, so the pitch wanders. |
| **Route** | Mix: the circuit's pulses play alongside the guitar. VCA: the pulses chop the guitar itself. |
| **Carrier** | Frequency of the carrier for A to D. With *Sidechain*, each rising edge on the Clock input flips it instead. |

With all three knobs at zero you get a steady octave up. The knobs work on one circuit, so each changes what the others
do. Lock-Up on its own only reacts when you change notes; add Confusion and it has more to catch.

Positions 5 and 6 reach above hearing on high notes. Use low strings.

The trace shows the pitch the loop is following: green is locked, amber is slipping, red is locked up.

## Advanced

Switch **Original Mode** off to use these. With it on they do nothing.

| Control | What it does |
|---|---|
| **Mix** | Left guitar only, centre both at full level, right circuit only |
| **Sensitivity** | Gain into the circuit. Higher catches quiet playing |
| **Tracking** | Loop speed. Higher is snappier, but less steady on low strings |
| **Instability** | Supply sag, drift and leakage |
| **Noise** | Hiss, oscillator bleed and comparator noise |
| **Dynamics** | 0: pulses at a fixed level. 100: they follow your picking |
| **Shape** | Left darker, right brighter |
| **Width** | A second, slightly different circuit on the right side |
| **Auto Level** | Matches the circuit's level to the guitar |

**Input** and **Output** always work.

## Knobs and MIDI

Drag to turn. Double-click to reset. Click the value to type one. Right-click for **MIDI learn**, then move a control on
your hardware. The map is saved with your session. The DAW has to send MIDI to the plugin's track.

## Presets

Ten factory presets, plus your own through **Save**. Presets never change Input or Bypass. Your presets are files in:

- macOS: `~/Library/Application Support/PLL Glitch/Presets`
- Windows: `%APPDATA%\PLL Glitch\Presets`
