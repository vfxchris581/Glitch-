// Zero-latency 2x resampling with elliptic half-band filters built from two all-pass chains
// (Valenzuela & Constantinides, 1983).
#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>

namespace pllglitch
{
std::vector<double> designHalfband (double attenuationDb, double transitionWidth);

class AllpassPair
{
public:
    void setCoefficients (const std::vector<double>& c) { coefs = c; x1.assign (c.size() + 2, 0.0); }
    void reset() { std::fill (x1.begin(), x1.end(), 0.0); }

    // Runs a through the even-indexed sections and b through the odd ones.
    void process (double& a, double& b) noexcept
    {
        // x1[i] is the previous input of section i and, equally, the previous output of section i - 2.
        const size_t n = coefs.size();
        double in[2] { a, b };
        for (size_t i = 0; i < n; ++i)
        {
            double& s = in[i & 1];
            const double y = (s - x1[i + 2]) * coefs[i] + x1[i];
            x1[i] = s;
            s = y;
        }
        x1[n]     = in[n & 1];
        x1[n + 1] = in[(n + 1) & 1];
        a = in[0];
        b = in[1];
    }

private:
    std::vector<double> coefs, x1;
};

// Cascade of up to three 2x stages.
class Resampler
{
public:
    static constexpr int maxFactor = 8;
    void prepare (int factorLog2);
    void reset();
    void up (double in, double* out) noexcept;     // writes `factor` samples
    double down (double* inOut) noexcept;          // reads `factor` samples, destroys them

private:
    int stages = 0;
    AllpassPair upStage[3], downStage[3];
};
} // namespace pllglitch
