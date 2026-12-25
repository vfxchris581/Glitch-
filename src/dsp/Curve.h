// A drawn control shape: Bezier nodes over 0..1 in both directions. Editing happens on the message thread; the audio
// thread only ever sees a rendered CurveTable.
#pragma once
#include <array>
#include <cstddef>
#include <vector>

namespace pllglitch
{
constexpr int curveTableSize = 2048;
using CurveTable = std::array<float, curveTableSize + 1>;

struct CurveNode
{
    double x = 0, y = 0;
    double inX = 0, inY = 0;        // handle towards the previous node, relative, inX <= 0
    double outX = 0, outY = 0;      // handle towards the next node, relative, outX >= 0
};

class Curve
{
public:
    static constexpr size_t maxNodes = 512;

    Curve();                                            // flat at 0.5
    explicit Curve (std::vector<CurveNode> n);          // sorts, clamps and drops anything unusable

    const std::vector<CurveNode>& nodes() const { return points; }
    double evaluate (double x) const;
    CurveTable table() const;

    // Editing. Indices refer to nodes(). The first and last node stay at x = 0 and x = 1.
    int  insert (double x);                             // adds a node on the curve without changing its shape
    int  insert (double x, double y);
    void remove (int index);
    void move (int index, double x, double y);          // cannot cross its neighbours
    void setHandle (int index, bool outgoing, double dx, double dy, bool mirror);
    void makeSmooth (int index);
    void makeCorner (int index);

    // Freehand: replaces the part between the first and last sample with nodes fitted to within `tolerance`. The rest
    // of the curve keeps its exact shape. Samples may come in any order, as strokes do.
    struct Sample { double x, y; };
    void draw (std::vector<Sample> samples, double tolerance = 0.006);

    void fill (double x0, double x1, double y);         // a flat step with straight sides, for drawing on a grid

    void reverse();
    void invert();
    void smoothOut();

    static std::vector<const char*> shapeNames();
    static Curve shape (int index);

    bool operator== (const Curve&) const;
    bool operator!= (const Curve& o) const { return ! (*this == o); }

private:
    size_t segmentAt (double x) const;
    void tidy();
    std::vector<CurveNode> points;
};
} // namespace pllglitch
