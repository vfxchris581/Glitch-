// Everything the circuit needs, in volts, seconds and hertz. GlitchBehaviour turns knobs into these.
#pragma once

namespace pllglitch
{
struct CircuitValues
{
    // Input stage
    double preGain = 40.0;          // V/V
    double headroom = 60.0;         // V before the preamp clips; large = levelled by the conditioning stage
    double conditionerHz = 400.0;   // low-pass ahead of the peak comparator
    double peakRatio = 0.8;         // comparator trips at this fraction of the tracked peak
    double peakDecay = 0.03;        // s
    double minHysteresis = 0.075;   // V, half of the CD4046's 150 mVpp AC-coupled sensitivity
    double noiseVolts = 0.001;      // V rms at the comparator
    double crosstalk = 0.0;         // divider square leaking into the comparator, fraction of the peak

    // Loop
    int    divider = 2;             // 2^octaves
    double tau1 = 0.27;             // s, (R3 + R4) C2
    double tau2 = 0.033;            // s, R4 C2: the damping zero
    double pc1Weight = 0.0;         // 0 = edge comparator (PC2), 1 = XOR comparator (PC1)
    double drive = 1.0;             // < 1 while a lock-up starves the loop filter
    double leakage = 0.0;           // current bled from the loop capacitor, as a fraction of a full-on comparator
    double ripple = 0.0;            // V of raw phase-comparator error reaching the VCO pin
    double vcoTrim = 1.0;           // component tolerance and drift
    double sag = 0.0;               // supply sag per volt of input envelope

    double errorShape = 0.0;        // 0 = VCO square, 1 = VCO XOR error pulses

    // Carrier
    double carrierHz = 0.0, carrierLevel = 0.0;
    bool   carrierExternal = false;

    // Pulse gate
    double gateOpen = 0.12;         // V at the preamp output
    double gateRelease = 0.006;     // s
};
} // namespace pllglitch
