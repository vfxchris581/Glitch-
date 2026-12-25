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

## Chop

On the **Chop + Plate** page. Chop cuts the whole output, guitar and circuit, into a 16-step rhythm.

| Control | What it does |
|---|---|
| **Pattern** | Twelve built in, plus *Custom* |
| **Step grid** | Click a step to switch it, drag to set its level. Editing a built-in pattern copies it to Custom |
| **Sync** | On: steps are note values, locked to the song position. Off: **Rate** in steps per second |
| **Step** | Length of one step, 1/1 to 1/64, with dotted and triplet values |
| **Depth** | How far the gaps drop |
| **Gate** | How much of each step sounds |
| **Shape** | Left: steps die away. Centre: square. Right: they swell |
| **Swing** | Delays every second step |
| **Smooth** | Softens the edges |

With Sync on and the song stopped, it runs at the song's tempo.

## Plate

| Control | What it does |
|---|---|
| **Decay** | Seconds for the tail to fall by 60 dB |
| **Pre-Delay** | Gap before the reverb starts |
| **Damping** | How much faster the highs die |
| **Diffusion** | Low: separate echoes. High: a dense wash |
| **Modulation** | Slow movement that breaks up ringing notes |
| **Width** | Stereo width |
| **Plate Send** | Feeds the plate from before the chop |
| **Chop Send** | Feeds the plate with the chopped signal only |
| **Level** | Level of the reverb |

For chops that leave a trail, turn Chop and Plate on, Plate Send to 0 and Chop Send up. The reverb is added after the chop,
so its tail is never cut.

## Designer

Draw a curve and connect it to something. There are four, A to D, and they can all run at once.

1. Pick a curve and switch it **On**.
2. Choose a **Destination**. The scale on the left changes to match.
3. Draw.

| Tool | How it works |
|---|---|
| **Draw** | Freehand with mouse, trackpad or pen. Drawing over a line replaces that part. Pen pressure is not used |
| **Bezier** | Click to set a point, drag before letting go to bend the line. Alt bends one side only |
| **Points** | Drag points and handles. Double-click adds a point, or switches one between smooth and corner. Delete removes, arrow keys nudge, right-click for more |

**Snap** locks to the grid and to whole steps: semitones, harmonics, note values or 5 %. Freehand strokes become staircases.
Zoom with **-** and **+**, by pinching, or with Ctrl/Cmd and the scroll wheel. Scroll to move along. **Fit** shows everything.
Each stroke is one undo step.

| Destination | What the drawing does |
|---|---|
| **PLL Reference** | Gives the loop a drawn pitch to lock to instead of your string, E1 to E6. Your playing still opens and closes it |
| **Multiplier** | Multiplies your note by any whole number from 2 to 64, not only octaves |
| **Pitch** | Bends the circuit's pitch up to two octaves either way. The middle is no change |
| **Glitch, Confusion, Lock-Up** | Moves that knob |
| **Chop Rate** | Moves the chop's speed, or its note value when Chop is synced |
| **Chop Depth** | Moves the chop's depth |

| Control | What it does |
|---|---|
| **Amount** | How far the drawing takes over. At 0 the knob or your guitar decides, at 100 the drawing does |
| **Sync** | On: length in bars, locked to the song. A bar is always four beats. Off: length in seconds |
| **Direction** | Forward, reverse, or ping-pong |
| **Loop** | On: repeats. Off: plays once each time you pick a note, then holds |

If two curves share a destination, the later letter wins. Pitch curves add up instead. PLL Reference, Multiplier and Pitch
move the circuit's sound, not the dry guitar.

**Shapes** holds ready-made shapes and your own. You can also import and export them as `.pllcurve` files, mirror, flip,
smooth, or copy a curve to another letter.

## Knobs and MIDI

Drag to turn. Double-click to reset. Click the value to type one. Right-click for **MIDI learn**, then move a control on
your hardware. The map is saved with your session. The DAW has to send MIDI to the plugin's track.

## Presets

Seventeen factory presets, plus your own through **Save**. They include your curves and custom chop pattern. Presets never
change Input or Bypass. Your files are in:

- macOS: `~/Library/Application Support/PLL Glitch`, in `Presets` and `Shapes`
- Windows: `%APPDATA%\PLL Glitch`, in `Presets` and `Shapes`
