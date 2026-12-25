# Troubleshooting

**It does not show up in the DAW.** Check that the file is in the folder given in [INSTALL.md](INSTALL.md), then rescan.
In Ableton Live, turn on the system VST3 folder in Settings > Plug-Ins. The host must be 64-bit and support VST3.

**macOS says it is damaged or cannot be checked.** This affects copies downloaded by hand rather than installed. Use the
installer, or if you trust the file, run
`sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/PLL Glitch.vst3"`.

**I only hear the dry guitar.** Check that Bypass is off and the trace is moving. If the status says "Waiting for guitar",
raise Input. In positions 5 and 6, high notes are multiplied beyond hearing: try a low string or a lower position.

**It drones or chatters when I am not playing.** Hum from single coils is reaching the circuit. Lower Input, or put a gate
in front.

**It will not hold a steady note.** Set all three knobs to zero and play one note at a time, with the neck pickup. Chords
and ringing strings confuse the circuit by design. For tight low notes, try Original Mode off and Tracking slightly
*lower*.

**Notes slide into place.** That is the loop finding the pitch. Raise Tracking to shorten it.

**The advanced knobs do nothing.** Switch Original Mode off.

**MIDI learn does not react.** The DAW must route MIDI to the track with the plugin. Many need a separate MIDI track whose
output is PLL Glitch.

**The sidechain clock does nothing.** Choose A, B, C or D, set the carrier to Sidechain, and send audio to the Clock input
in your DAW. Edges need to rise above about -16 dBFS.

Still stuck? Open an issue with your DAW, system, sample rate and, if possible, a short DI recording.
