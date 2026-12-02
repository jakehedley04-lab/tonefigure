#pragma once
#include <cmath>
#include <complex>
#include <algorithm>

namespace tf
{
/** Coefficients for a 2nd order IIR filter (RBJ "Audio EQ cookbook" designs).
    Computed without any memory allocation, so they may be designed on the
    audio thread. */
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static constexpr double pi = 3.14159265358979323846;

    static double clampFreq (double fs, double f) { return std::clamp (f, 1.0, fs * 0.49); }

    static BiquadCoeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        BiquadCoeffs c;
        c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0;
        c.a1 = a1 / a0; c.a2 = a2 / a0;
        return c;
    }

    static BiquadCoeffs lowPass (double fs, double f, double q)
    {
        const double w = 2 * pi * clampFreq (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return normalise ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al);
    }

    static BiquadCoeffs highPass (double fs, double f, double q)
    {
        const double w = 2 * pi * clampFreq (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return normalise ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
    }

    static BiquadCoeffs allPass (double fs, double f, double q)
    {
        const double w = 2 * pi * clampFreq (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return normalise (1 - al, -2 * cs, 1 + al, 1 + al, -2 * cs, 1 - al);
    }

    static BiquadCoeffs peak (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2 * pi * clampFreq (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return normalise (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
    }

    static BiquadCoeffs lowShelf (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A);
        const double w = 2 * pi * clampFreq (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return normalise (A * ((A + 1) - (A - 1) * cs + 2 * sA * al),
                          2 * A * ((A - 1) - (A + 1) * cs),
                          A * ((A + 1) - (A - 1) * cs - 2 * sA * al),
                          (A + 1) + (A - 1) * cs + 2 * sA * al,
                          -2 * ((A - 1) + (A + 1) * cs),
                          (A + 1) + (A - 1) * cs - 2 * sA * al);
    }

    static BiquadCoeffs highShelf (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), sA = std::sqrt (A);
        const double w = 2 * pi * clampFreq (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return normalise (A * ((A + 1) + (A - 1) * cs + 2 * sA * al),
                          -2 * A * ((A - 1) + (A + 1) * cs),
                          A * ((A + 1) + (A - 1) * cs - 2 * sA * al),
                          (A + 1) - (A - 1) * cs + 2 * sA * al,
                          2 * ((A - 1) - (A + 1) * cs),
                          (A + 1) - (A - 1) * cs - 2 * sA * al);
    }

    /** Magnitude response in dB at frequency f. */
    double magnitudeDb (double fs, double f) const
    {
        const double w = 2 * pi * f / fs;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        const auto num = b0 + b1 * z1 + b2 * z2;
        const auto den = 1.0 + a1 * z1 + a2 * z2;
        return 20.0 * std::log10 (std::max (1e-12, std::abs (num / den)));
    }
};

/** Transposed direct form II biquad with double precision state. */
struct Biquad
{
    BiquadCoeffs c;
    double z1 = 0, z2 = 0;

    inline float process (float xf) noexcept
    {
        const double x = xf;
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }

    void reset() noexcept { z1 = z2 = 0; }
};

/** ITU-R BS.1770-4 K-weighting (pre-filter shelf + RLB high-pass) for any sample rate. */
struct KWeighting
{
    Biquad shelf, hp;

    void prepare (double fs)
    {
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (BiquadCoeffs::pi * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.c.b0 = (Vh + Vb * K / Q + K * K) / a0;
            shelf.c.b1 = 2.0 * (K * K - Vh) / a0;
            shelf.c.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.c.a1 = 2.0 * (K * K - 1.0) / a0;
            shelf.c.a2 = (1.0 - K / Q + K * K) / a0;
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (BiquadCoeffs::pi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            hp.c.b0 = 1.0; hp.c.b1 = -2.0; hp.c.b2 = 1.0;
            hp.c.a1 = 2.0 * (K * K - 1.0) / a0;
            hp.c.a2 = (1.0 - K / Q + K * K) / a0;
        }
        reset();
    }

    void reset() noexcept { shelf.reset(); hp.reset(); }
    inline float process (float x) noexcept { return hp.process (shelf.process (x)); }
};

/**
    4-band Linkwitz-Riley (24 dB/oct) crossover at 120 Hz, 800 Hz and 5 kHz.
    The branches are all-pass compensated so the four bands add back up to a
    flat (all-pass) signal - important for the width processor.
*/
struct Crossover4
{
    static constexpr float f1 = 120.0f, f2 = 800.0f, f3 = 5000.0f;

    void prepare (double fs)
    {
        const double q = 0.70710678118654752;
        auto lp = [&] (double f) { return BiquadCoeffs::lowPass (fs, f, q); };
        auto hp = [&] (double f) { return BiquadCoeffs::highPass (fs, f, q); };
        lp2a.c = lp2b.c = lp (f2);  hp2a.c = hp2b.c = hp (f2);
        lp1a.c = lp1b.c = lp (f1);  hp1a.c = hp1b.c = hp (f1);
        lp3a.c = lp3b.c = lp (f3);  hp3a.c = hp3b.c = hp (f3);
        ap1.c = BiquadCoeffs::allPass (fs, f1, q);
        ap3.c = BiquadCoeffs::allPass (fs, f3, q);
        reset();
    }

    void reset() noexcept
    {
        for (auto* b : { &lp2a, &lp2b, &hp2a, &hp2b, &lp1a, &lp1b, &hp1a, &hp1b,
                         &lp3a, &lp3b, &hp3a, &hp3b, &ap1, &ap3 })
            b->reset();
    }

    inline void process (float x, float* out4) noexcept
    {
        const float lo = ap3.process (lp2b.process (lp2a.process (x)));
        const float hi = ap1.process (hp2b.process (hp2a.process (x)));
        out4[0] = lp1b.process (lp1a.process (lo));
        out4[1] = hp1b.process (hp1a.process (lo));
        out4[2] = lp3b.process (lp3a.process (hi));
        out4[3] = hp3b.process (hp3a.process (hi));
    }

    Biquad lp2a, lp2b, hp2a, hp2b, lp1a, lp1b, hp1a, hp1b, lp3a, lp3b, hp3a, hp3b, ap1, ap3;
};
} // namespace tf
