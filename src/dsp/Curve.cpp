#include "Curve.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
static double clamp01 (double v) { return std::clamp (v, 0.0, 1.0); }

static double cubic (double a, double b, double c, double d, double t)
{
    const double u = 1.0 - t;
    return u * u * u * a + 3.0 * u * u * t * b + 3.0 * u * t * t * c + t * t * t * d;
}

// With both handles inside the segment x(t) never turns back, so bisection always finds the one answer.
static double solve (const CurveNode& a, const CurveNode& b, double x)
{
    double lo = 0.0, hi = 1.0;
    for (int i = 0; i < 40; ++i)
    {
        const double t = 0.5 * (lo + hi);
        if (cubic (a.x, a.x + a.outX, b.x + b.inX, b.x, t) < x) lo = t; else hi = t;
    }
    return 0.5 * (lo + hi);
}

Curve::Curve() : Curve (std::vector<CurveNode> { { 0.0, 0.5 }, { 1.0, 0.5 } }) {}

Curve::Curve (std::vector<CurveNode> n) : points (std::move (n)) { tidy(); }

void Curve::tidy()
{
    auto bad = [] (const CurveNode& n)
    {
        for (double v : { n.x, n.y, n.inX, n.inY, n.outX, n.outY }) if (! std::isfinite (v)) return true;
        return false;
    };
    points.erase (std::remove_if (points.begin(), points.end(), bad), points.end());
    if (points.size() > maxNodes) points.resize (maxNodes);
    for (auto& p : points) { p.x = clamp01 (p.x); p.y = clamp01 (p.y); }
    std::stable_sort (points.begin(), points.end(), [] (const CurveNode& a, const CurveNode& b) { return a.x < b.x; });
    if (points.empty()) points = { { 0.0, 0.5 }, { 1.0, 0.5 } };
    if (points.front().x > 0.0) points.insert (points.begin(), CurveNode { 0.0, points.front().y });
    if (points.back().x < 1.0 || points.size() < 2) points.push_back (CurveNode { 1.0, points.back().y });
    points.front().inX = points.front().inY = points.back().outX = points.back().outY = 0.0;

    for (size_t i = 0; i < points.size(); ++i)
    {
        auto& p = points[i];
        p.inX  = i > 0 ? std::clamp (p.inX, points[i - 1].x - p.x, 0.0) : 0.0;
        p.outX = i + 1 < points.size() ? std::clamp (p.outX, 0.0, points[i + 1].x - p.x) : 0.0;
        p.inY  = std::clamp (p.inY, -p.y, 1.0 - p.y);
        p.outY = std::clamp (p.outY, -p.y, 1.0 - p.y);
    }
}

size_t Curve::segmentAt (double x) const
{
    const auto it = std::upper_bound (points.begin(), points.end(), x, [] (double v, const CurveNode& n) { return v < n.x; });
    const auto i = static_cast<size_t> (std::distance (points.begin(), it));
    return std::clamp<size_t> (i, 1, points.size() - 1) - 1;
}

double Curve::evaluate (double x) const
{
    x = clamp01 (x);
    const auto& a = points[segmentAt (x)];
    const auto& b = points[segmentAt (x) + 1];
    if (x >= b.x) return b.y;
    if (x <= a.x) return a.y;
    return clamp01 (cubic (a.y, a.y + a.outY, b.y + b.inY, b.y, solve (a, b, x)));
}

CurveTable Curve::table() const
{
    CurveTable t;
    for (int i = 0; i <= curveTableSize; ++i) t[static_cast<size_t> (i)] = static_cast<float> (evaluate (static_cast<double> (i) / curveTableSize));
    return t;
}

int Curve::insert (double x)
{
    x = clamp01 (x);
    if (points.size() >= maxNodes) return -1;
    const size_t s = segmentAt (x);
    auto& a = points[s];
    auto& b = points[s + 1];
    if (x <= a.x) return static_cast<int> (s);
    if (x >= b.x) return static_cast<int> (s + 1);

    // de Casteljau: both halves trace exactly the old segment.
    const double t = solve (a, b, x);
    auto mix = [t] (double p, double q) { return p + t * (q - p); };
    const double x01 = mix (a.x, a.x + a.outX), y01 = mix (a.y, a.y + a.outY);
    const double x12 = mix (a.x + a.outX, b.x + b.inX), y12 = mix (a.y + a.outY, b.y + b.inY);
    const double x23 = mix (b.x + b.inX, b.x), y23 = mix (b.y + b.inY, b.y);
    const double xa = mix (x01, x12), ya = mix (y01, y12), xb = mix (x12, x23), yb = mix (y12, y23);
    CurveNode n;
    n.x = x;        // exactly where asked, not where rounding left it: draw() sorts against this
    n.y = mix (ya, yb);
    n.inX = xa - n.x;  n.inY = ya - n.y;
    n.outX = xb - n.x; n.outY = yb - n.y;
    a.outX = x01 - a.x; a.outY = y01 - a.y;
    b.inX = x23 - b.x;  b.inY = y23 - b.y;
    points.insert (points.begin() + static_cast<std::ptrdiff_t> (s) + 1, n);
    return static_cast<int> (s) + 1;
}

int Curve::insert (double x, double y)
{
    const int i = insert (x);
    if (i > 0 && i + 1 < static_cast<int> (points.size())) { move (i, x, y); }
    else if (i >= 0) points[static_cast<size_t> (i)].y = clamp01 (y);
    tidy();
    return i;
}

void Curve::remove (int index)
{
    if (index > 0 && index + 1 < static_cast<int> (points.size())) { points.erase (points.begin() + index); tidy(); }
}

void Curve::move (int index, double x, double y)
{
    if (index < 0 || index >= static_cast<int> (points.size())) return;
    const auto i = static_cast<size_t> (index);
    if (i == 0) x = 0.0;
    else if (i + 1 == points.size()) x = 1.0;
    else x = std::clamp (x, points[i - 1].x, points[i + 1].x);
    points[i].x = x;
    points[i].y = clamp01 (y);
    tidy();
}

void Curve::setHandle (int index, bool outgoing, double dx, double dy, bool mirror)
{
    if (index < 0 || index >= static_cast<int> (points.size())) return;
    auto& p = points[static_cast<size_t> (index)];
    if (outgoing) { p.outX = std::max (0.0, dx); p.outY = dy; if (mirror) { p.inX = -p.outX; p.inY = -dy; } }
    else          { p.inX = std::min (0.0, dx);  p.inY = dy;  if (mirror) { p.outX = -p.inX; p.outY = -dy; } }
    tidy();
}

void Curve::makeSmooth (int index)
{
    if (index < 0 || index >= static_cast<int> (points.size())) return;
    const auto i = static_cast<size_t> (index);
    auto& p = points[i];
    const auto& a = points[i > 0 ? i - 1 : i];
    const auto& b = points[i + 1 < points.size() ? i + 1 : i];
    const double slope = b.x > a.x ? (b.y - a.y) / (b.x - a.x) : 0.0;
    p.inX = (a.x - p.x) / 3.0;  p.inY = p.inX * slope;
    p.outX = (b.x - p.x) / 3.0; p.outY = p.outX * slope;
    tidy();
}

void Curve::makeCorner (int index)
{
    if (index < 0 || index >= static_cast<int> (points.size())) return;
    auto& p = points[static_cast<size_t> (index)];
    p.inX = p.inY = p.outX = p.outY = 0.0;
}

// Monotone cubic handles (Fritsch-Carlson): the fitted line passes every node and never overshoots between them.
static std::vector<CurveNode> withHandles (const std::vector<Curve::Sample>& s, const std::vector<size_t>& keep)
{
    std::vector<CurveNode> n;
    for (size_t k : keep) n.push_back ({ s[k].x, s[k].y });
    std::vector<double> slope (n.size(), 0.0);
    auto secant = [&n] (size_t i) { return (n[i + 1].y - n[i].y) / (n[i + 1].x - n[i].x); };
    for (size_t i = 0; i < n.size(); ++i)
    {
        if (i == 0) slope[i] = secant (0);
        else if (i + 1 == n.size()) slope[i] = secant (i - 1);
        else
        {
            const double a = secant (i - 1), b = secant (i), ha = n[i].x - n[i - 1].x, hb = n[i + 1].x - n[i].x;
            slope[i] = a * b <= 0.0 ? 0.0 : 3.0 * (ha + hb) / ((2.0 * hb + ha) / a + (hb + 2.0 * ha) / b);
        }
    }
    for (size_t i = 0; i < n.size(); ++i)
    {
        if (i > 0) { n[i].inX = (n[i - 1].x - n[i].x) / 3.0; n[i].inY = n[i].inX * slope[i]; }
        if (i + 1 < n.size()) { n[i].outX = (n[i + 1].x - n[i].x) / 3.0; n[i].outY = n[i].outX * slope[i]; }
    }
    return n;
}

void Curve::draw (std::vector<Sample> raw, double tolerance)
{
    // Put the stroke on a fine grid. Where it doubles back over itself the later pass wins, as ink would.
    constexpr int grid = 1024;
    std::vector<double> ink (grid + 1, -1.0);
    raw.erase (std::remove_if (raw.begin(), raw.end(), [] (const Sample& s) { return ! std::isfinite (s.x) || ! std::isfinite (s.y); }), raw.end());
    if (raw.empty()) return;
    for (auto& s : raw) { s.x = clamp01 (s.x); s.y = clamp01 (s.y); }
    for (size_t i = 0; i < raw.size(); ++i)
    {
        const auto& a = raw[i > 0 ? i - 1 : 0];
        const auto& b = raw[i];
        const int from = static_cast<int> (std::lround (a.x * grid)), to = static_cast<int> (std::lround (b.x * grid)), step = to >= from ? 1 : -1;
        for (int g = from;; g += step)
        {
            const double t = to == from ? 1.0 : static_cast<double> (g - from) / (to - from);
            ink[static_cast<size_t> (g)] = a.y + t * (b.y - a.y);
            if (g == to) break;
        }
    }
    std::vector<Sample> s;
    for (int g = 0; g <= grid; ++g) if (ink[static_cast<size_t> (g)] >= 0.0) s.push_back ({ static_cast<double> (g) / grid, ink[static_cast<size_t> (g)] });

    if (s.size() == 1) { insert (s[0].x, s[0].y); return; }

    // Add nodes where the fit is worst until everything is within tolerance.
    std::vector<size_t> keep { 0, s.size() - 1 };
    std::vector<CurveNode> fitted;
    for (int pass = 0; pass < 200; ++pass)
    {
        fitted = withHandles (s, keep);
        std::vector<size_t> extra;
        for (size_t k = 0; k + 1 < keep.size(); ++k)
        {
            size_t worst = 0;
            double error = tolerance;
            for (size_t i = keep[k] + 1; i < keep[k + 1]; ++i)
            {
                // Handles sit at thirds, so x is linear in t here.
                const double t = (s[i].x - fitted[k].x) / (fitted[k + 1].x - fitted[k].x);
                const double y = cubic (fitted[k].y, fitted[k].y + fitted[k].outY, fitted[k + 1].y + fitted[k + 1].inY, fitted[k + 1].y, t);
                if (std::abs (y - s[i].y) > error) { error = std::abs (y - s[i].y); worst = i; }
            }
            if (worst > 0) extra.push_back (worst);
        }
        if (extra.empty() || keep.size() + extra.size() > maxNodes / 2) break;
        keep.insert (keep.end(), extra.begin(), extra.end());
        std::sort (keep.begin(), keep.end());
    }

    // Cut the old curve at both ends of the stroke, drop what was drawn over, and join the pieces.
    const double x0 = s.front().x, x1 = s.back().x;
    if (x0 > 0.0) insert (x0);
    if (x1 < 1.0) insert (x1);
    std::vector<CurveNode> joined;
    for (auto& p : points) if (p.x < x0) joined.push_back (p);
    auto edge = [this] (double x, bool last) { const CurveNode* f = nullptr; for (auto& p : points) if (p.x == x) { f = &p; if (! last) break; } return f; };
    const CurveNode* before = x0 > 0.0 ? edge (x0, false) : nullptr;
    const CurveNode* after = x1 < 1.0 ? edge (x1, true) : nullptr;
    if (before != nullptr)
    {
        // A jump stays a jump; a stroke that starts on the old line continues it with one node.
        if (std::abs (before->y - fitted.front().y) < 0.01) { fitted.front().inX = before->inX; fitted.front().inY = before->inY; }
        else { auto n = *before; n.outX = n.outY = 0.0; joined.push_back (n); }
    }
    CurveNode tail;
    bool jump = false;
    if (after != nullptr)
    {
        if (std::abs (after->y - fitted.back().y) < 0.01) { fitted.back().outX = after->outX; fitted.back().outY = after->outY; }
        else { tail = *after; tail.inX = tail.inY = 0.0; jump = true; }
    }
    joined.insert (joined.end(), fitted.begin(), fitted.end());
    if (jump) joined.push_back (tail);
    for (auto& p : points) if (p.x > x1) joined.push_back (p);
    if (joined.size() > maxNodes) return;       // the curve is full; keep what was there
    points = std::move (joined);
    tidy();
}

void Curve::fill (double x0, double x1, double y)
{
    x0 = clamp01 (x0);
    x1 = clamp01 (x1);
    y = clamp01 (y);
    if (! (x1 > x0) || points.size() + 6 > maxNodes) return;
    if (x0 > 0.0) insert (x0);
    if (x1 < 1.0) insert (x1);

    std::vector<CurveNode> n;
    const CurveNode* left = nullptr;
    const CurveNode* right = nullptr;
    for (auto& p : points)
    {
        if (p.x < x0) n.push_back (p);
        if (p.x == x0 && left == nullptr) left = &p;        // the value the curve arrives with
        if (p.x == x1) right = &p;                          // the value it leaves with
    }
    if (x0 > 0.0 && left != nullptr) { auto l = *left; l.outX = l.outY = 0.0; n.push_back (l); }
    n.push_back ({ x0, y });
    n.push_back ({ x1, y });
    if (x1 < 1.0 && right != nullptr) { auto r = *right; r.inX = r.inY = 0.0; n.push_back (r); }
    for (auto& p : points) if (p.x > x1) n.push_back (p);

    // Neighbouring steps at the same height leave stacks of identical nodes.
    n.erase (std::unique (n.begin(), n.end(), [] (const CurveNode& a, const CurveNode& b) { return a.x == b.x && a.y == b.y && b.outX == 0.0 && a.outX == 0.0; }), n.end());
    points = std::move (n);
    tidy();
}

void Curve::reverse()
{
    std::reverse (points.begin(), points.end());
    for (auto& p : points)
    {
        const CurveNode o = p;
        p.x = 1.0 - o.x;
        p.inX = -o.outX;  p.inY = o.outY;
        p.outX = -o.inX;  p.outY = o.inY;
    }
    tidy();
}

void Curve::invert()
{
    for (auto& p : points) { p.y = 1.0 - p.y; p.inY = -p.inY; p.outY = -p.outY; }
    tidy();
}

void Curve::smoothOut()
{
    const auto t = table();
    constexpr int radius = curveTableSize / 40;
    std::vector<Sample> s;
    for (int i = 0; i <= curveTableSize; i += 4)
    {
        double sum = 0, weight = 0;
        for (int k = -radius; k <= radius; ++k)
        {
            const double w = radius + 1 - std::abs (k);
            sum += w * static_cast<double> (t[static_cast<size_t> (std::clamp (i + k, 0, curveTableSize))]);
            weight += w;
        }
        s.push_back ({ static_cast<double> (i) / curveTableSize, sum / weight });
    }
    draw (std::move (s), 0.004);
}

std::vector<const char*> Curve::shapeNames()
{
    return { "Flat", "Ramp Up", "Ramp Down", "Triangle", "Sine", "Swell", "Drop", "Stairs Up 4", "Stairs Up 6", "Stairs Down 8", "Square", "Siren", "Dive and Return" };
}

Curve Curve::shape (int index)
{
    auto stairs = [] (int n, bool up)
    {
        std::vector<CurveNode> v;
        for (int i = 0; i < n; ++i)
        {
            const double y = static_cast<double> (up ? i : n - 1 - i) / (n - 1);
            v.push_back ({ static_cast<double> (i) / n, y });
            v.push_back ({ static_cast<double> (i + 1) / n, y });
        }
        return Curve (v);
    };
    auto wave = [] (int cycles)
    {
        // Half-waves with handles at 0.3642 of the half period follow a sine to within 0.1 %.
        std::vector<CurveNode> v;
        const double half = 0.5 / cycles, h = 0.3642 * half;
        for (int i = 0; i <= 2 * cycles; ++i) v.push_back ({ i * half, i % 2 ? 1.0 : 0.0, -h, 0.0, h, 0.0 });
        return Curve (v);
    };
    switch (index)
    {
        case 1:  return Curve ({ { 0, 0 }, { 1, 1 } });
        case 2:  return Curve ({ { 0, 1 }, { 1, 0 } });
        case 3:  return Curve ({ { 0, 0 }, { 0.5, 1 }, { 1, 0 } });
        case 4:  return wave (1);
        case 5:  return Curve ({ { 0, 0, 0, 0, 0.6, 0.0 }, { 1, 1, -0.15, -0.6 } });
        case 6:  return Curve ({ { 0, 1, 0, 0, 0.1, -0.7 }, { 1, 0, -0.6, 0.0 } });
        case 7:  return stairs (4, true);
        case 8:  return stairs (6, true);
        case 9:  return stairs (8, false);
        case 10: return Curve ({ { 0, 1 }, { 0.5, 1 }, { 0.5, 0 }, { 1, 0 } });
        case 11: return wave (4);
        case 12: return Curve ({ { 0, 0.5 }, { 0.15, 0.5, 0, 0, 0.15, 0.0 }, { 0.6, 0.0, -0.2, 0.0, 0.1, 0.0 }, { 1, 0.5, -0.2, 0.0 } });
        default: return {};
    }
}

bool Curve::operator== (const Curve& o) const
{
    if (points.size() != o.points.size()) return false;
    for (size_t i = 0; i < points.size(); ++i)
    {
        const auto& a = points[i];
        const auto& b = o.points[i];
        for (double d : { a.x - b.x, a.y - b.y, a.inX - b.inX, a.inY - b.inY, a.outX - b.outX, a.outY - b.outY })
            if (std::abs (d) > 1.0e-9) return false;
    }
    return true;
}
} // namespace pllglitch
