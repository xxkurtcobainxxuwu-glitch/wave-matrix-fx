#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

// -----------------------------------------------------------------------------
//  Model of an early-80s analog flanger / chorus: bucket-brigade delay (two 512-stage BBD chips)
//  clocked by a swept oscillator, with a feedback path.
//    RATE      triangle LFO speed (off in FILTER MATRIX and DOUBLE TRACK)
//    WIDTH     how far the LFO sweeps the clock (octaves)
//    TUNE      delay time / comb position - reversed like the original: fully clockwise = shortest delay
//    FEEDBACK  regeneration (comb intensity; number of repeats in CHORUS / DOUBLE TRACK); can self-oscillate at max
//    MODE      FILTER MATRIX (manual comb), FLANGE, CHORUS, DOUBLE TRACK (slapback, no sweep)
//    BLEND     on: dry + delayed signal mixed (chorus / flange); off: delayed signal only (pure vibrato in CHORUS)
//  Delay ranges per mode and the BLEND behaviour are my estimates (no published schematic values used).
//  BBD bandwidth follows the clock: long delays get darker and grainier, as on the hardware.
// -----------------------------------------------------------------------------
namespace wm
{
constexpr double kPi = 3.14159265358979323846;
enum Mode { FilterMatrix = 0, Flange, Chorus, DoubleTrack };

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void setLP (double fs, double f, double q)
    {
        const double w0 = 2.0 * kPi * std::min (f, fs * 0.45) / fs, cs = std::cos (w0), sn = std::sin (w0), al = sn / (2.0 * q);
        const double a0 = 1 + al;
        b0 = (1 - cs) / 2 / a0; b1 = (1 - cs) / a0; b2 = b0; a1 = -2 * cs / a0; a2 = (1 - al) / a0;
    }
    double operator() (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0.0; }
};

struct OnePole
{
    double g = 0.0, s = 0.0;
    void set (double fc, double fs) { const double w = std::tan (kPi * std::min (fc, fs * 0.45) / fs); g = w / (1.0 + w); }
    double lp (double x) noexcept { const double v = (x - s) * g, y = v + s; s = y + v; return y; }
    double hp (double x) noexcept { return x - lp (x); }
    void reset() { s = 0.0; }
};

class Pedal
{
public:
    struct Settings { float rate = 0.4f, width = 0.6f, tune = 0.5f, feedback = 0.4f; int mode = Flange; bool blend = true; };

    /** delay range (ms) of TUNE for each mode: [shortest (TUNE fully CW), longest (fully CCW)] */
    static void tuneRange (int mode, double& lo, double& hi)
    {
        switch (mode)
        {
            case FilterMatrix: lo = 0.35; hi = 9.0;  break;
            case Flange:       lo = 0.35; hi = 9.0;  break;
            case Chorus:       lo = 4.0;  hi = 28.0; break;
            default:           lo = 18.0; hi = 110.0; break;     // double track / slapback
        }
    }
    static double rateHz (double r) { return 0.04 * std::pow (12.0 / 0.04, std::clamp (r, 0.0, 1.0)); }
    /** centre delay in ms for a TUNE position (reversed: 1 = shortest) */
    static double centreMs (int mode, double tune)
    {
        double lo, hi; tuneRange (mode, lo, hi);
        return hi * std::pow (lo / hi, std::clamp (tune, 0.0, 1.0));
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        buf.assign ((size_t) (0.25 * fs) + 16, 0.0f);
        pos = 0;
        inHp.set (18.0, fs);
        fbHp.set (40.0, fs);
        wetHp.set (35.0, fs);
        envRel = std::exp (-1.0 / (0.3 * fs));
        smooth = 1.0 - std::exp (-1.0 / (0.03 * fs));
        delayS = -1.0;
        reset();
    }
    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        aa1.reset(); aa2.reset(); rc1.reset(); rc2.reset(); inHp.reset(); fbHp.reset(); wetHp.reset();
        fbSample = 0.0; sigEnv = 0.0; phase = 0.25;
        lastBw = -1.0; updateFilters (fs * 0.005);
    }
    void set (const Settings& s) { st = s; }
    double lfoValue() const { return lfo; }

    void process (float* x, int n)
    {
        const int L = (int) buf.size();
        const int mode = st.mode;
        const bool sweep = mode == Flange || mode == Chorus;
        const double rate = rateHz (st.rate);
        // WIDTH = clock sweep in octaves (flange sweeps much wider than chorus)
        const double widthOct = st.width * (mode == Flange ? 3.0 : (mode == Chorus ? 0.9 : 0.0));
        const double centre = centreMs (mode, st.tune) * 0.001 * fs;
        // feedback: a little above unity at the top so the comb can squeal / roar like the pedal (soft-clipped in the loop)
        const double fbAmt = (mode == FilterMatrix || mode == Flange) ? 1.04 * std::pow (st.feedback, 0.8) : 0.88 * st.feedback;
        const double wetGain = st.blend ? 1.0 : 1.35;
        const double dryGain = st.blend ? 1.0 : 0.0;
        for (int i = 0; i < n; ++i)
        {
            if (++blk >= 16) { blk = 0; updateFilters (centre); }
            // triangle LFO (rounded), parked in FILTER MATRIX / DOUBLE TRACK
            if (sweep) { phase += rate / fs; if (phase >= 1.0) phase -= 1.0; }
            const double tri = phase < 0.5 ? 4.0 * phase - 1.0 : 3.0 - 4.0 * phase;
            lfo = sweep ? tri - 0.12 * tri * tri * tri : 0.0;
            // swept clock: delay = centre * 2^(-width/2 * lfo)
            double target = centre * std::exp2 (-0.5 * widthOct * lfo);
            if (delayS < 0.0) delayS = target;
            delayS += (target - delayS) * smooth * (sweep ? 40.0 : 1.0);   // TUNE moves glide like a turned pot; the LFO is followed exactly
            const double d = std::clamp (delayS, 2.0, (double) L - 4.0);

            const double dry = inHp.hp (x[i]);
            // into the bucket brigade: dry + feedback, anti-alias filter, charge-transfer compression
            double v = dry + fbSample;
            v = std::tanh (v * 0.9) / 0.9;
            v = aa2 (aa1 (v));
            buf[(size_t) pos] = (float) v;
            double rp = pos - d; while (rp < 0) rp += L;
            const int i1 = (int) rp; const double t = rp - i1;
            const double y0 = buf[(size_t) ((i1 - 1 + L) % L)], y1 = buf[(size_t) i1], y2 = buf[(size_t) ((i1 + 1) % L)], y3 = buf[(size_t) ((i1 + 2) % L)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            double wet = ((c3 * t + c2) * t + c1) * t + y1;
            pos = (pos + 1) % L;
            // BBD hiss: follows the guitar (fully silent once you stop playing), louder when the clock is slow
            const double a = std::abs (dry);
            sigEnv = a > sigEnv ? a : sigEnv * envRel;
            const double hissAmt = std::min (1.0, sigEnv * 300.0);
            if (hissAmt > 1.0e-3) { rnd = rnd * 1664525u + 1013904223u; wet += ((double) (rnd >> 8) / 16777216.0 - 0.5) * hissLevel * hissAmt; }
            wet = rc2 (rc1 (wet));
            fbSample = fbHp.hp (wet) * fbAmt;
            wet = wetHp.hp (wet);
            x[i] = (float) (0.7 * (dry * dryGain + wet * wetGain));
        }
    }
private:
    void updateFilters (double centreSamples)
    {
        // clock of a 1024-stage BBD: f = 512 / delay ; usable bandwidth about a third of it
        const double dSec = std::max (1.0e-4, (delayS > 0 ? delayS : centreSamples) / fs);
        const double fclk = 512.0 / dSec;
        const double bw = std::clamp (fclk * 0.33, 1400.0, 9500.0);
        if (std::abs (bw - lastBw) > lastBw * 0.03)
        {
            lastBw = bw;
            aa1.setLP (fs, bw, 0.62); aa2.setLP (fs, bw * 1.35, 0.55);
            rc1.setLP (fs, bw * 0.95, 0.66); rc2.setLP (fs, bw * 1.4, 0.54);
        }
        hissLevel = 1.0e-4 * std::sqrt (std::max (1.0, 20000.0 / fclk));
    }
    double fs = 48000.0, smooth = 0.001, delayS = -1.0, phase = 0.25, lfo = 0.0, fbSample = 0.0, sigEnv = 0.0, envRel = 0.9999;
    double lastBw = -1.0, hissLevel = 1.0e-4;
    int blk = 0;
    Settings st;
    std::vector<float> buf;
    int pos = 0;
    unsigned rnd = 13579u;
    OnePole inHp, fbHp, wetHp;
    Biquad aa1, aa2, rc1, rc2;
};
} // namespace wm
