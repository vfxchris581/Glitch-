#include "Halfband.h"
#include <cmath>

namespace pllglitch
{
static constexpr double pi = 3.14159265358979323846;

std::vector<double> designHalfband (double attenuationDb, double transition)
{
    double k = std::tan ((1.0 - transition * 2.0) * pi / 4.0);
    k *= k;
    const double kk = std::pow (1.0 - k * k, 0.25);
    const double e = 0.5 * (1.0 - kk) / (1.0 + kk);
    const double e4 = e * e * e * e;
    const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));

    const double p2 = std::pow (10.0, -attenuationDb / 10.0);
    const double a = p2 / (1.0 - p2);
    int order = static_cast<int> (std::ceil (std::log (a * a / 16.0) / std::log (q)));
    if (order % 2 == 0) ++order;
    order = std::max (order, 3);

    std::vector<double> coefs;
    for (int c = 1; c <= (order - 1) / 2; ++c)
    {
        double num = 0.0, den = 0.5, term = 1.0;
        for (int i = 0, sign = 1; std::abs (term) > 1.0e-30 && i < 100; ++i, sign = -sign)
        {
            term = std::pow (q, i * (i + 1));
            num += term * std::sin ((2 * i + 1) * c * pi / order) * sign;
        }
        term = 1.0;
        for (int i = 1, sign = -1; std::abs (term) > 1.0e-30 && i < 100; ++i, sign = -sign)
        {
            term = std::pow (q, i * i);
            den += term * std::cos (2 * i * c * pi / order) * sign;
        }
        const double w = num * std::pow (q, 0.25) / den;
        const double ww = w * w;
        const double x = std::sqrt ((1.0 - ww * k) * (1.0 - ww / k)) / (1.0 + ww);
        coefs.push_back ((1.0 - x) / (1.0 + x));
    }
    return coefs;
}

void Resampler::prepare (int factorLog2)
{
    stages = factorLog2;
    // The stage next to the host rate has to be steep; the others only guard the audio band.
    const double transition[3] { 0.02, 0.13, 0.19 };
    for (int s = 0; s < stages; ++s)
    {
        const auto c = designHalfband (96.0, transition[s]);
        upStage[s].setCoefficients (c);
        downStage[s].setCoefficients (c);
    }
}

void Resampler::reset()
{
    for (int s = 0; s < stages; ++s) { upStage[s].reset(); downStage[s].reset(); }
}

void Resampler::up (double in, double* out) noexcept
{
    out[0] = in;
    for (int s = 0, n = 1; s < stages; ++s, n *= 2)
    {
        double tmp[maxFactor];
        for (int i = 0; i < n; ++i)
        {
            double a = out[i], b = out[i];
            upStage[s].process (a, b);
            tmp[2 * i] = a;
            tmp[2 * i + 1] = b;
        }
        for (int i = 0; i < 2 * n; ++i) out[i] = tmp[i];
    }
}

double Resampler::down (double* x) noexcept
{
    for (int s = stages - 1, n = 1 << stages; s >= 0; --s, n /= 2)
        for (int i = 0; i < n / 2; ++i)
        {
            double a = x[2 * i + 1], b = x[2 * i];
            downStage[s].process (a, b);
            x[i] = 0.5 * (a + b);
        }
    return x[0];
}
} // namespace pllglitch
