# PLL Glitch

A VST3 guitar effect built around a simulated analog phase-locked loop, inspired by the MWFX Glitch pedal. The guitar
drives a CD4046-style loop that multiplies its pitch by one to six octaves. The Glitch, Confusion and Lock-Up controls
make that loop fail in different ways. Nothing is random: every glitch comes from what you play.

**Status: 0.10, beta.** It is a behavioural model, not a component-level copy. The pedal's schematic is not public and no
unit has been measured. [docs/RESEARCH.md](docs/RESEARCH.md) lists what is documented and what is assumed.

- Chop, a rhythmic gate locked to the song, and a plate reverb whose tails ring through its gaps
- Designer: draw up to four curves by hand and let them steer the loop, the glitches or the chop
- VST3 for macOS 10.13 or later (one universal file for Intel and Apple Silicon) and 64-bit Windows 10 / 11
- 44.1 to 192 kHz, mono or stereo, 0.1 ms latency, reported to the host
- Every parameter automatable, MIDI learn, presets, undo and redo, resizable window

## Install

Download the installer from [Releases](../../releases). See [docs/INSTALL.md](docs/INSTALL.md), including the security
prompt that appears because the installers are not signed yet.

## Documentation

| | |
|---|---|
| [User manual](docs/USER_MANUAL.md) | Every control, presets, MIDI |
| [Troubleshooting](docs/TROUBLESHOOTING.md) | Not showing up, no sound, tracking problems |
| [Building](docs/BUILDING.md) | From a clean clone to an installer |
| [Research](docs/RESEARCH.md) | What is known about the pedal |
| [DSP design](docs/DSP_DESIGN.md) | How the circuit is modelled |
| [Validation](docs/VALIDATION.md) | What was measured, and what was not |

## Licence

[AGPL-3.0](LICENSE), which is what JUCE requires of projects without a commercial JUCE licence. If you want to sell this
or keep the source closed, you need a [JUCE licence](https://juce.com/get-juce/) and can then relicense your own code.
The Steinberg VST3 SDK, which comes with JUCE, is under the MIT licence. VST is a trademark of Steinberg Media
Technologies GmbH.

Not affiliated with or endorsed by MWFX. The pedal's name is used only to say what inspired this project. No MWFX
artwork, schematics or code were used.
