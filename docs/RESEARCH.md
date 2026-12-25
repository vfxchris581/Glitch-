# The original pedal: what is known

## Documented by the maker

Source: [MWFX product page](https://mwfx.co.uk/product/glitch/), repeated in the
[PLLFuzz gallery](https://www.pllfuzz.com/gallery/mwfx-pedals-glitch). Read December 2026.

| Fact | In the plugin |
|---|---|
| Built around a "slightly outdated 1970's IC" | CD4046-style loop (assumption, see below) |
| Very sensitive input; result depends on pickup and playing | Input stage works on the actual waveform |
| Glitches are mixed with the guitar, or modulate it through a MOSFET VCA | Route: Mix / VCA |
| Glitch: depth of error | Glitch |
| Confusion: how easily the signal is tracked | Confusion |
| Lock-Up: modulation length of the error | Lock-Up |
| The three controls interact | They act on one shared loop |
| All at zero: a steady, reliable octave up | Tested, see VALIDATION.md |
| Frequency switch: 1 to 6 octaves up | Positions 1 to 6 |
| Four more modes, A to D, used with a carrier signal for a wandering pitch | Positions A to D |
| Clock input, reacts to a rising edge | Clock sidechain input |
| CV output, 0 to 5 V | Not possible in a VST3 effect. The pitch trace shows the same quantity |
| Input 500 kΩ, output 100 Ω, 9 V supply | Supply sets the clipping points. Input loading is not modelled: a DI recording already has the interface's loading in it |

## Not documented, so assumed

No schematic, component values, measurements or service notes were found. These are choices, not facts:

1. **The IC is a CD4046.** It fits the date, the behaviour and the function, and it is the usual chip in pedals of this
   kind. The maker does not name it.
2. **What each knob does inside the circuit.** The maker describes effects, not wiring.
3. **How modes A to D work.** Here they are octaves 1 to 4 with a carrier added at the comparator.
4. **All component values,** tuned so that zero settings hold a steady octave from low E on a bass to the 24th fret.
5. **The level of the pulses against the guitar.**
6. **What happens in silence.** Here the pulses are gated off.

## The loop

CD4046 behaviour follows the [HEF4046B data sheet](https://www.uv.es/~esanchis/cef/Caracteristicas/HEF4046.pdf) and the
[TI application note SCHA002A](https://www.ti.com/lit/an/scha002a/scha002a.pdf): 150 mV peak-to-peak input sensitivity;
comparator 1 is an XOR that can lock to harmonics; comparator 2 is edge-triggered, drives fully up or down when unlocked
and is high-impedance when locked.

## How to get closer to the hardware

Record a real pedal: a dry DI, then the same DI played into the pedal at known knob settings. Useful sets are all-zero at
each Frequency position, each knob swept alone, and A to D. `pllglitch-render` runs the same DI through the model for
comparison. Almost everything worth adjusting is in `src/dsp/GlitchBehaviour.cpp`.
