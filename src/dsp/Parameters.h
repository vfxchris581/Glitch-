// Engine-facing parameters. No JUCE here: the DSP library must build and be tested on its own.
#pragma once
#include <algorithm>

namespace pllglitch
{
// Positions 1-6 multiply the input by 2^1 .. 2^6. A-D add the carrier (see docs/RESEARCH.md: the maker
// documents that these four modes exist and wander in pitch, not how they are wired).
enum class Frequency { oct1, oct2, oct3, oct4, oct5, oct6, modeA, modeB, modeC, modeD };
constexpr int numFrequencyPositions = 10;

inline bool usesCarrier (Frequency f)  { return static_cast<int> (f) >= 6; }
inline int octavesFor (Frequency f)
{
    const int i = static_cast<int> (f);
    return i < 6 ? i + 1 : i - 5;
}

// The two output paths the maker documents: pulses mixed with the guitar, or pulses chopping it in a VCA.
enum class Routing { mix, vca };

enum class CarrierSource { internal, sidechain };

struct Params
{
    // Pedal panel
    double glitch = 0.0, confusion = 0.0, lockUp = 0.0;     // 0..1
    Frequency frequency = Frequency::oct1;
    Routing routing = Routing::mix;
    double carrierHz = 110.0;
    CarrierSource carrierSource = CarrierSource::internal;

    // Levels: always active, also in Original Mode, because they only calibrate volts to dBFS.
    double inputGainDb = 0.0, outputGainDb = 0.0;

    // Advanced
    double mix = 0.5;            // 0 dry, 0.5 both at unity (the pedal), 1 wet
    double sensitivity = 0.5;    // preamp gain
    double tracking = 0.5;       // loop bandwidth
    double instability = 0.35;   // supply sag, drift, crosstalk
    double noise = 0.15;
    double width = 0.0;
    double shape = 0.0;          // -1..1
    double dynamics = 0.0;       // 0 = pulses at logic level, 1 = pulses follow the playing
    bool autoLevel = false;

    bool originalMode = true;
};

// Original Mode pins every advanced control to the value the pedal model was voiced at.
inline Params effective (Params p)
{
    if (p.originalMode)
    {
        const Params nominal;
        p.mix = nominal.mix;
        p.sensitivity = nominal.sensitivity;
        p.tracking = nominal.tracking;
        p.instability = nominal.instability;
        p.noise = nominal.noise;
        p.width = nominal.width;
        p.shape = nominal.shape;
        p.dynamics = nominal.dynamics;
        p.autoLevel = nominal.autoLevel;
    }
    return p;
}
} // namespace pllglitch
