#pragma once

namespace pllglitch
{
// The host's musical position at the first sample of a block. Quarter notes throughout.
struct Transport
{
    bool   playing = false;
    double bpm = 120.0;
    double ppq = 0.0;
};
} // namespace pllglitch
