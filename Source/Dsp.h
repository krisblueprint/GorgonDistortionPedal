#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// De klankketen van de pedaal, los van JUCE. Draait op de overbemonsterde snelheid.
namespace gorgon
{
constexpr double kPi = 3.14159265358979323846;

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }

    void highpass (double fs, double f, double q)
    {
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void lowpass (double fs, double f, double q)
    {
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void peak (double fs, double f, double q, double dB)
    {
        const double A = std::pow (10.0, dB / 40), w = 2 * kPi * f / fs;
        const double c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    void highShelf (double fs, double f, double dB)
    {
        const double A = std::pow (10.0, dB / 40), w = 2 * kPi * f / fs;
        const double c = std::cos (w), k = 2 * std::sqrt (A) * std::sin (w) / (2 * 0.7071);
        set (A * ((A + 1) + (A - 1) * c + k), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - k),
             (A + 1) - (A - 1) * c + k, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - k);
    }
};

struct ToneSettings
{
    double gain = 0.7;      // 0..1
    double cutHz = 60;      // laagafsnijding voor de vervorming
    double lowDb = 0, grindDb = 0, midDb = 0, midHz = 400, presenceDb = 0;
    double modern = 0;      // 0 = classic, 1 = modern, ertussen tijdens het omschakelen
};

// Instellingen die voor beide kanalen gelijk zijn.
struct ToneCoeffs
{
    Biquad cut, push, dc, inter, fizz, voice, low, grindA, grindB, mid, presence;
    double drive1 = 1, drive2 = 1, dead = 0, makeup = 1;

    void update (double fs, const ToneSettings& s)
    {
        const double m = s.modern;
        cut.highpass (fs, s.cutHz, 0.7071);
        push.peak (fs, 800 + 150 * m, 0.6, 7 + 2 * m);
        dc.highpass (fs, 25, 0.7071);
        inter.lowpass (fs, 6500 + 1000 * m, 0.7071);
        fizz.lowpass (fs, 6500 + 700 * m, 0.75);
        voice.peak (fs, 620, 0.7, 5 * m);
        low.peak (fs, 90, 0.8, s.lowDb);
        // Twee pieken vlak bij elkaar: samen 16 dB bij volle uitslag.
        grindA.peak (fs, 1000, 1.7, s.grindDb * 0.62);
        grindB.peak (fs, 1300, 1.7, s.grindDb * 0.62);
        mid.peak (fs, s.midHz, 0.9, s.midDb);
        presence.highShelf (fs, 3000, s.presenceDb);
        drive1 = std::pow (10.0, (4 + 50 * s.gain + 6 * m) / 20);
        drive2 = std::pow (10.0, (20 + 3 * m) / 20);
        dead = 0.13 * (1 - m) + 0.004;
        makeup = std::pow (10.0, (-11 + 2.5 * m) / 20);
    }
};

class ToneChannel
{
public:
    void reset() { for (auto* f : all()) f->reset(); }

    // Neemt nieuwe coefficienten over en behoudt de filtergeheugens.
    void adopt (ToneCoeffs& src)
    {
        Biquad* from[] = { &src.cut, &src.push, &src.dc, &src.inter, &src.fizz, &src.voice,
                           &src.low, &src.grindA, &src.grindB, &src.mid, &src.presence };
        int i = 0;
        for (auto* f : all())
        {
            const double a = f->z1, b = f->z2;
            *f = *from[i++];
            f->z1 = a; f->z2 = b;
        }
        target1 = src.drive1; drive2 = src.drive2; dead = src.dead; makeup = src.makeup;
    }

    void snapDrive() { drive1 = target1; }

    void process (float* d, int n)
    {
        const double step = (target1 - drive1) / std::max (1, n);
        for (int i = 0; i < n; ++i)
        {
            drive1 += step;
            double x = c.push.process (c.cut.process (d[i]));

            // Trap 1: asymmetrische zachte versterking
            x = std::tanh (x * drive1 + 0.15) - bias;
            x = c.inter.process (c.dc.process (x));

            // Trap 2: harde clipping
            x = clip (x * drive2);

            // Diodes in serie: dode zone rond nul, het korrelige "kettingzaag"-randje
            x = x - dead * std::tanh (x / dead);

            // Toonregeling
            x = c.fizz.process (x);
            x = c.voice.process (x);
            x = c.low.process (x);
            x = c.grindB.process (c.grindA.process (x));
            x = c.mid.process (x);
            x = c.presence.process (x);

            // Voedingsgrens van de opamps
            d[i] = (float) (makeup * 3.5 * clip (x / 3.5));
        }
        drive1 = target1;
    }

private:
    static double clip (double x)
    {
        const double s = x * x;
        return x / std::sqrt (std::sqrt (1 + s * s));
    }

    std::array<Biquad*, 11> all()
    {
        return { &c.cut, &c.push, &c.dc, &c.inter, &c.fizz, &c.voice,
                 &c.low, &c.grindA, &c.grindB, &c.mid, &c.presence };
    }

    ToneCoeffs c;
    double drive1 = 1, target1 = 1, drive2 = 1, dead = 0.1, makeup = 1;
    const double bias = std::tanh (0.15);
};

// Noise gate: luistert naar de ingang, werkt op de uitgang (na de loop).
class Gate
{
public:
    void prepare (double fs)
    {
        hp.highpass (fs, 70, 0.7071);
        decay = std::exp (-1 / (0.012 * fs));
        open = 1 - std::exp (-1 / (0.0006 * fs));
        close = 1 - std::exp (-1 / (0.035 * fs));
        holdLen = (int) (0.03 * fs);
        reset();
    }

    void reset() { hp.reset(); env = 0; gain = 1; hold = 0; isOpen = true; }

    void setThresholdDb (double dB, bool on)
    {
        enabled = on;
        openAt = std::pow (10.0, dB / 20);
        closeAt = openAt * 0.6;
    }

    double process (double key)
    {
        env = std::max (std::abs (hp.process (key)), env * decay);
        if (env > openAt) { isOpen = true; hold = holdLen; }
        else if (env < closeAt) { if (hold > 0) --hold; else isOpen = false; }
        const double target = (! enabled || isOpen) ? 1.0 : 0.0;
        gain += (target > gain ? open : close) * (target - gain);
        return gain;
    }

private:
    Biquad hp;
    double env = 0, gain = 1, decay = 0, open = 1, close = 1, openAt = 0, closeAt = 0;
    int hold = 0, holdLen = 0;
    bool isOpen = true, enabled = false;
};
} // namespace gorgon
