# Validation

Version 0.10.0. The numbers below come from the programs in `tests/`; run them yourself with the commands shown.

## Not validated

- **Against a real MWFX Glitch.** No unit and no matched dry/wet recordings were available. Nothing here shows that the
  plugin sounds like the hardware.
- **In commercial DAWs.** The plugin passes pluginval, a VST3 test host, at its strictest level. Nobody has yet used it
  in Live, Cubase, Reaper or Studio One. `pllglitch-host-tests` loads the finished plugin through the VST3 interface with a
  moving transport, which is close to what a DAW does but is not one.
- **With a pen or a real trackpad.** Drawing was tested with simulated pointer events.
- **With live guitar input,** or by ear. All testing was by measurement on recordings.
- **On macOS versions older than the CI machines,** or on Windows 10 itself. The build targets macOS 10.13.

## Engine: `pllglitch-dsp-tests`, 93 checks

| | Result |
|---|---|
| Tracking, 41 Hz to 1319 Hz, knobs at zero | within 1.1 cents |
| Octave jump, 110 to 220 Hz | settled after 90 ms |
| Octave positions 1 to 6 | spectral peak on the exact multiple |
| Worst alias, 5274 Hz pulse, 44.1 to 192 kHz | -97 dB |
| 1 to 4096 sample buffers | bit-identical output |
| 44.1 to 192 kHz | tuning within 2 cents, level within 0.01 dB |
| Confusion 0.3, time off pitch | bridge pickups 52 to 56 %, neck pickups 0 % |
| CPU, stereo, two circuits, 48 kHz | 6 % of one 2020s server core |

Pickup results use synthesised strings with modelled pickup position and resonance.

## Chop, plate and curves: `pllglitch-chain-tests`, 111 checks

| | Result |
|---|---|
| All new sections off, against the 0.9 engine | bit-identical |
| Chop against the song position | steps start within 0.5 ms |
| Chop levels, 13 patterns | exact in every step |
| Plate decay set to 1, 3 and 10 s, 44.1 to 192 kHz | within 14 % |
| Chop Send at 0 | gaps silent |
| Tail after a single chop, decay 2 s | falls 29 dB per second (30 expected) |
| Freehand fit | within 0.6 % of the stroke; the rest of the curve does not move |
| Drawn reference, multiplier and pitch, measured in the output | on the drawn pitch, to the 2 cent resolution of the measurement |
| Drawn pitch jump of an octave | under 3 ms |
| Five-octave sweep of the reference in 4 s | loop lags by up to 53 cents |
| Memory allocations while processing | none |
| CPU, everything on, 48 kHz | 8 % of one server core |

## Real guitar: `pllglitch-di-report take.wav`

Four DI recordings, compared with an independent pitch detector (YIN) on sustained single notes. They come from
[PedalNetRT](https://github.com/GuitarML/PedalNetRT) and
[Automated-GuitarAmpModelling](https://github.com/Alec-Wright/Automated-GuitarAmpModelling) and are not included here.
The figure is the share of time within 50 cents of the played note.

| Glitch / Confusion / Lock-Up | Take 1 | Take 2 | Take 3 | Take 4 |
|---|---|---|---|---|
| 0 / 0 / 0 | 83 % | 83 % | 87 % | 89 % |
| 0.5 / 0 / 0 | 78 % | 55 % | 64 % | 29 % |
| 1 / 0 / 0 | 46 % | 20 % | 17 % | 5 % |
| 0 / 0.5 / 0 | 38 % | 86 % | 54 % | 45 % |
| 0 / 1 / 0 | 4 % | 39 % | 16 % | 8 % |
| 0 / 0 / 1 | 65 % | 20 % | 9 % | 15 % |

At zero, most of the remaining time is the loop gliding between notes. The takes hold only 3 to 11 s of sustained single
notes each, so treat single figures as rough.

Power chords usually lock to the root for part of the time and slip for the rest.

## Plugin: `pllglitch-plugin-tests`

Instantiation, bypass, automation of all 72 parameters, state, opening 0.9 sessions, presets on audio, shape files, undo,
MIDI learn, song position, and drawing in the editor with simulated pointer events. Every factory preset was also rendered
on real takes: two for the first ten, one for the seven added in 0.10.

## Continuous integration

Every push builds on Windows and macOS, runs all four test programs, installs the actual installers and runs pluginval at
strictness 10. macOS is checked on an Intel and an Apple Silicon machine. A release is published only if all of it passes.
