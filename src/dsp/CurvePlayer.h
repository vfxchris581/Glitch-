// Plays one drawn curve against the host's clock or its own, and says what it is connected to.
#pragma once
#include "Curve.h"
#include "Transport.h"
#include <atomic>

namespace pllglitch
{
enum class Destination { reference, multiplier, pitch, glitch, confusion, lockUp, chopRate, chopDepth };
constexpr int numDestinations = 8;
enum class Direction { forward, reverse, pingPong };

constexpr int numCurveLengths = 10;
struct CurveLength { const char* name; double beats; };
extern const CurveLength curveLengths[numCurveLengths];

struct CurveParams
{
    bool on = false;
    Destination destination = Destination::pitch;
    double amount = 1.0;            // 0 = the knob or the guitar, 1 = the drawing
    bool sync = true;
    int length = 5;                 // index into curveLengths
    double seconds = 2.0;
    Direction direction = Direction::forward;
    bool loop = true;               // off: one pass per picked note
};

// Single writer, single reader, no locks: the writer never waits for the audio thread and the audio thread never
// sees half a table.
class TableExchange
{
public:
    TableExchange() { for (auto& t : tables) t.fill (0.5f); }
    void publish (const CurveTable& t)
    {
        tables[static_cast<size_t> (writing)] = t;
        writing = middle.exchange (writing | fresh, std::memory_order_acq_rel) & 3;
    }
    const CurveTable& read() noexcept
    {
        if (middle.load (std::memory_order_acquire) & fresh) reading = middle.exchange (reading, std::memory_order_acq_rel) & 3;
        return tables[static_cast<size_t> (reading)];
    }

private:
    static constexpr int fresh = 4;
    std::array<CurveTable, 3> tables;
    std::atomic<int> middle { 1 };
    int writing = 0, reading = 2;
};

class CurvePlayer
{
public:
    void setCurve (const Curve& c) { exchange.publish (c.table()); }        // message thread

    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { phase = 0.0; }

    // Once per control tick. picked: a note started in the last tick. started: the transport did.
    double tick (const CurveParams&, const Transport&, int samples, bool picked, bool started) noexcept;
    double position() const noexcept { return x; }      // 0..1 across the drawing

private:
    TableExchange exchange;
    double fs = 48000.0, phase = 0.0, x = 0.0;
};
} // namespace pllglitch
