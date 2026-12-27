// Offline checks for Wave Matrix (BBD flanger / chorus model).
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets.h"

static int failures = 0;
static void check (bool ok, const juce::String& what) { std::cout << (ok ? "  ok    " : "  FAIL  ") << what << "\n"; if (! ok) ++failures; }

static juce::AudioBuffer<float> makeGuitar (double sr, double seconds, double playSeconds = 1e9)
{
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    b.clear();
    juce::Random rnd (42);
    const double notes[][3] = { { 82.41, 123.47, 164.81 }, { 110.0, 164.81, 220.0 }, { 98.0, 146.83, 196.0 }, { 329.63, 0, 0 }, { 392.0, 0, 0 } };
    for (int k = 0; k < 40; ++k)
    {
        const int start = (int) (k * 0.6 * sr);
        if (start > std::min ((double) n, playSeconds * sr)) break;
        for (double f : notes[k % 5])
        {
            if (f <= 0) continue;
            const int period = (int) (sr / f);
            std::vector<float> line ((size_t) period);
            for (auto& s : line) s = rnd.nextFloat() * 2.0f - 1.0f;
            int idx = 0;
            const int end = (int) std::min ((double) n, std::min (start + 1.2 * sr, playSeconds * sr));
            for (int i = start; i < end; ++i)
            {
                const int nxt = (idx + 1) % period;
                const float out = line[(size_t) idx];
                line[(size_t) idx] = 0.4985f * (line[(size_t) idx] + line[(size_t) nxt]);
                idx = nxt;
                b.addSample (0, i, out * 0.11f);
            }
        }
    }
    b.copyFrom (1, 0, b, 0, 0, n);
    return b;
}

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat fmt;
    if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream()))
        if (auto w = std::unique_ptr<juce::AudioFormatWriter> (fmt.createWriterFor (os.get(), sr, 2, 24, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
}

static void setP (RockMachineProcessor& p, int id, float v) { p.setParam (id, v); }

static void run (RockMachineProcessor& p, juce::AudioBuffer<float>& io, int block = 256)
{
    juce::MidiBuffer midi;
    for (int pos = 0; pos < io.getNumSamples(); pos += block)
    {
        const int len = juce::jmin (block, io.getNumSamples() - pos);
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), 2, pos, len);
        p.processBlock (view, midi);
    }
}

static bool finiteAll (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static double rms (const juce::AudioBuffer<float>& b, int s0, int s1, int ch = 0)
{
    double a = 0; s1 = std::min (s1, b.getNumSamples());
    for (int i = s0; i < s1; ++i) a += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return std::sqrt (a / std::max (1, s1 - s0));
}
static double dB (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }

static std::unique_ptr<RockMachineProcessor> make (double sr, int preset = 0)
{
    auto p = std::make_unique<RockMachineProcessor>();
    p->setPlayConfigDetails (2, 2, sr, 256);
    p->loadFactoryPreset (preset);
    p->prepareToPlay (sr, 256);
    p->setParam (P::gateOn, 0.0f);
    return p;
}

/** wet-only impulse response */
static juce::AudioBuffer<float> impulse (RockMachineProcessor& p, double sr, double seconds, float amp = 0.5f)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds)); b.clear();
    // let the type / mode change settle (mute ramp) before the impulse
    juce::AudioBuffer<float> warm (2, (int) (sr * 0.1)); warm.clear(); run (p, warm);
    b.setSample (0, 0, amp); b.setSample (1, 0, amp);
    run (p, b);
    return b;
}

/** RT60 from the Schroeder backward integral (fit -5 .. -25 dB) */
static double rt60 (const juce::AudioBuffer<float>& b, double sr)
{
    const int n = b.getNumSamples();
    std::vector<double> e ((size_t) n);
    double acc = 0;
    for (int i = n - 1; i >= 0; --i) { acc += (double) b.getSample (0, i) * b.getSample (0, i) + (double) b.getSample (1, i) * b.getSample (1, i); e[(size_t) i] = acc; }
    const double e0 = e[0];
    int i5 = -1, i25 = -1;
    for (int i = 0; i < n; ++i)
    {
        const double d = 10.0 * std::log10 (std::max (e[(size_t) i] / e0, 1e-30));
        if (i5 < 0 && d <= -5.0) i5 = i;
        if (i25 < 0 && d <= -25.0) { i25 = i; break; }
    }
    if (i5 < 0 || i25 < 0) return -1;
    return (double) (i25 - i5) / sr * 3.0;
}

/** RT60 from the level envelope: time for the 50 ms rms to fall from 5 dB to 25 dB below its peak (x3) - robust to the hiss floor */
static double rtEnv (const juce::AudioBuffer<float>& b, double sr)
{
    const int w = (int) (0.05 * sr);
    std::vector<double> lv;
    for (int s0 = 0; s0 + w <= b.getNumSamples(); s0 += w / 2) lv.push_back (dB (rms (b, s0, s0 + w) + rms (b, s0, s0 + w, 1)));
    const auto pk = std::max_element (lv.begin(), lv.end());
    int i5 = -1, i25 = -1;
    for (auto it = pk; it != lv.end(); ++it)
    {
        if (i5 < 0 && *it <= *pk - 5.0) i5 = (int) (it - lv.begin());
        if (i25 < 0 && *it <= *pk - 25.0) { i25 = (int) (it - lv.begin()); break; }
    }
    if (i5 < 0 || i25 < 0) return -1;
    return (double) (i25 - i5) * (w / 2) / sr * 3.0;
}

static int onset (const juce::AudioBuffer<float>& b, float thr)
{
    for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > thr || std::abs (b.getSample (1, i)) > thr) return i;
    return -1;
}

/** energy ratio (dB) of band [f0,f1] vs [g0,g1] using a large FFT of the signal */
static double bandRatio (const juce::AudioBuffer<float>& b, double sr, double f0, double f1, double g0, double g1)
{
    const int order = 15, N = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> d ((size_t) (2 * N), 0.0f);
    const int s0 = (int) (0.05 * sr);
    for (int i = 0; i < N && s0 + i < b.getNumSamples(); ++i)
        d[(size_t) i] = b.getSample (0, s0 + i) * (0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) N));
    fft.performFrequencyOnlyForwardTransform (d.data());
    auto band = [&] (double a, double c) { double s = 0; for (int k = (int) (a / sr * N); k <= (int) (c / sr * N); ++k) s += (double) d[(size_t) k] * d[(size_t) k]; return s / std::max (1, (int) ((c - a) / sr * N)); };
    return 10.0 * std::log10 (std::max (band (f0, f1), 1e-30) / std::max (band (g0, g1), 1e-30));
}


static juce::AudioBuffer<float> ir (RockMachineProcessor& p, double sr, double seconds)
{
    juce::AudioBuffer<float> b (2, (int) (sr * seconds)); b.clear();
    juce::AudioBuffer<float> warm (2, (int) (sr * 0.3)); warm.clear(); run (p, warm);
    b.setSample (0, 0, 0.5f); b.setSample (1, 0, 0.5f);
    run (p, b);
    return b;
}
static int peakIdx (const juce::AudioBuffer<float>& b, int from = 0)
{
    int k = from; float m = 0;
    for (int i = from; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i)) > m) { m = std::abs (b.getSample (0, i)); k = i; }
    return k;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? argv[1] : "/tmp/wm");
    outDir.createDirectory();
    const juce::String what = argc > 2 ? argv[2] : "all";
    const double sr = 48000.0;

    if (what == "all" || what == "audio")
    {
        std::cout << "== factory presets ==\n";
        auto gtr = makeGuitar (sr, 6.0, 4.0);
        const double dry = dB (rms (gtr, (int) (0.5 * sr), (int) (4.0 * sr)));
        const auto& pr = getFactoryPresets();
        for (int k = 0; k < (int) pr.size(); ++k)
        {
            auto p = make (sr, k);
            juce::AudioBuffer<float> io; io.makeCopyOf (gtr); run (*p, io);
            const double lv = dB (rms (io, (int) (0.5 * sr), (int) (4.0 * sr))) - dry;
            const float pk = io.getMagnitude (0, io.getNumSamples());
            std::cout << "  " << juce::String (pr[(size_t) k].name).paddedRight (' ', 30) << " level " << juce::String (lv, 1) << " dB  peak " << juce::String (pk, 2) << "\n";
            const bool squeal = pr[(size_t) k].feedback > 0.95f;   // self-oscillation is meant to be loud
            check (finiteAll (io) && pk < 1.5f && lv > -8.0 && lv < (squeal ? 16.0 : 6.0), juce::String (pr[(size_t) k].name) + " finite / bounded / sane level");
            if (k == 0 || k == 4 || k == 7 || k == 9 || k == 11) writeWav (outDir.getChildFile ("preset_" + juce::String (k + 1) + ".wav"), io, sr);
        }
    }

    if (what == "all" || what == "tune")
    {
        std::cout << "== TUNE is reversed (clockwise = shortest delay) ==\n";
        for (int m : { 0, 2, 3 })
        {
            double ms[2];
            for (int t = 0; t < 2; ++t)
            {
                auto p = make (sr, 0);
                setP (*p, P::mode, (float) m); setP (*p, P::blend, 0.0f); setP (*p, P::feedback, 0.0f); setP (*p, P::width, 0.0f); setP (*p, P::tune, (float) t);
                auto b = ir (*p, sr, 0.5);
                ms[t] = peakIdx (b) / sr * 1000.0;
            }
            std::cout << "  " << Choices::modes[m] << ": TUNE 0 -> " << juce::String (ms[0], 2) << " ms, TUNE 10 -> " << juce::String (ms[1], 2) << " ms\n";
            check (ms[1] < ms[0] * 0.5, "TUNE reversed (" + Choices::modes[m] + ")");
            if (m == 3) check (ms[1] > 15.0 && ms[0] < 120.0, "DOUBLE TRACK is a slapback (15 - 120 ms)");
        }
    }

    if (what == "all" || what == "blend")
    {
        std::cout << "== BLEND ==\n";
        auto p = make (sr, 7); setP (*p, P::blend, 0.0f);
        auto b = ir (*p, sr, 0.2);
        auto q = make (sr, 7); setP (*q, P::blend, 1.0f);
        auto c = ir (*q, sr, 0.2);
        std::cout << "  first sample: blend off " << b.getSample (0, 0) << ", blend on " << c.getSample (0, 0) << "\n";
        check (std::abs (b.getSample (0, 0)) < 1e-3 && std::abs (c.getSample (0, 0)) > 0.2, "BLEND off = effect only, on = dry + effect");
    }

    if (what == "all" || what == "comb")
    {
        std::cout << "== FILTER MATRIX comb gets deeper with FEEDBACK, RATE ignored ==\n";
        double depthDb[2];
        for (int f = 0; f < 2; ++f)
        {
            auto p = make (sr, 4); setP (*p, P::feedback, f ? 0.85f : 0.0f); setP (*p, P::tune, 0.6f);
            juce::AudioBuffer<float> b (2, (int) (sr * 1.5));
            juce::Random r (4); for (int i = 0; i < b.getNumSamples(); ++i) { const float v = (r.nextFloat() * 2 - 1) * 0.1f; b.setSample (0, i, v); b.setSample (1, i, v); }
            run (*p, b);
            // spectrum peak / valley ratio between 300 Hz and 3 kHz
            const int order = 14, N = 1 << order; juce::dsp::FFT fft (order);
            std::vector<float> d ((size_t) (2 * N), 0.0f);
            for (int avg = 0; avg < 3; ++avg)
            {
                std::vector<float> t ((size_t) (2 * N), 0.0f);
                for (int i = 0; i < N; ++i) t[(size_t) i] = b.getSample (0, (int) (0.3 * sr) + avg * N / 2 + i) * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N));
                fft.performFrequencyOnlyForwardTransform (t.data());
                for (int i = 0; i < N; ++i) d[(size_t) i] += t[(size_t) i];
            }
            std::vector<float> v;
            for (int k = (int) (300.0 / sr * N); k < (int) (3000.0 / sr * N); ++k)
            {
                float s = 0; for (int j = -3; j <= 3; ++j) s += d[(size_t) (k + j)]; v.push_back (s / 7.0f);
            }
            const float mx = *std::max_element (v.begin(), v.end());
            std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
            depthDb[f] = 20.0 * std::log10 (mx / std::max (v[v.size() / 2], 1e-9f));      // resonant peaks above the median
        }
        std::cout << "  peak/median: feedback 0 -> " << juce::String (depthDb[0], 1) << " dB, feedback 8.5 -> " << juce::String (depthDb[1], 1) << " dB\n";
        check (depthDb[1] > depthDb[0] + 6.0, "FEEDBACK sharpens the comb peaks");
        double diff = 0;
        {
            auto a = make (sr, 4), b = make (sr, 4); setP (*a, P::rate, 0.0f); setP (*b, P::rate, 1.0f);
            auto g = makeGuitar (sr, 2.0); juce::AudioBuffer<float> g2; g2.makeCopyOf (g);
            run (*a, g); run (*b, g2);
            for (int i = 0; i < g.getNumSamples(); ++i) diff = std::max (diff, (double) std::abs (g.getSample (0, i) - g2.getSample (0, i)));
        }
        std::cout << "  RATE 0 vs 10 in FILTER MATRIX: max difference " << diff << "\n";
        check (diff < 1e-4, "RATE has no effect in FILTER MATRIX (sweep parked)");
    }

    if (what == "all" || what == "repeats")
    {
        std::cout << "== CHORUS: FEEDBACK adds repeats ==\n";
        double late[2];
        for (int f = 0; f < 2; ++f)
        {
            auto p = make (sr, 7); setP (*p, P::blend, 0.0f); setP (*p, P::width, 0.0f); setP (*p, P::tune, 0.0f); setP (*p, P::feedback, f ? 0.8f : 0.0f);
            auto b = ir (*p, sr, 0.5);
            late[f] = dB (rms (b, (int) (0.07 * sr), (int) (0.2 * sr)));
        }
        std::cout << "  energy 70-200 ms: feedback 0 -> " << juce::String (late[0], 1) << " dB, 8 -> " << juce::String (late[1], 1) << " dB\n";
        check (late[1] > late[0] + 20.0, "more feedback = more repeats");
    }

    if (what == "all" || what == "squeal")
    {
        std::cout << "== FEEDBACK fully up: squeals but stays bounded ==\n";
        auto p = make (sr, 6);
        auto g = makeGuitar (sr, 8.0, 2.0);
        run (*p, g);
        const float pk = g.getMagnitude (0, g.getNumSamples());
        const double after = dB (rms (g, (int) (5.0 * sr), (int) (8.0 * sr)));
        std::cout << "  peak " << pk << ", level 3-6 s after playing " << juce::String (after, 1) << " dB\n";
        check (finiteAll (g) && pk < 1.5f, "self-oscillation bounded");
    }

    if (what == "all" || what == "silence")
    {
        std::cout << "== silence after playing (normal settings) ==\n";
        auto p = make (sr, 0);
        auto g = makeGuitar (sr, 8.0, 2.0);
        run (*p, g);
        const double tail = rms (g, (int) (7.0 * sr), (int) (8.0 * sr));
        std::cout << "  last second rms " << tail << "\n";
        check (tail < 1e-6, "fades to silence");
    }

    if (what == "all" || what == "bench")
    {
        for (int m = 0; m < 4; ++m)
        {
            auto p = make (sr, 0); setP (*p, P::mode, (float) m);
            auto g = makeGuitar (sr, 60.0);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            run (*p, g);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            std::cout << "  CPU " << Choices::modes[m] << ": " << juce::String (ms / 600.0, 2) << " % of one core\n";
            check (ms / 600.0 < 3.0, "CPU under 3 %");
        }
    }

    if (what == "all" || what == "ui")
    {
        auto p = make (sr, 0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        juce::PNGImageFormat png;
        auto snap = [&] (const char* name)
        {
            if (auto* e = dynamic_cast<RockMachineEditor*> (ed.get())) e->refreshNow();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile (name); f.deleteFile();
            if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream())) png.writeImageToStream (img, *os);
        };
        snap ("editor.png");
        p->setParam (P::mode, 3.0f); p->setParam (P::blend, 0.0f); p->setParam (P::on, 0.0f); p->setParam (P::rate, 1.0f); p->setParam (P::feedback, 0.0f);
        snap ("editor_alt.png");
        std::cout << "== editor " << ed->getWidth() << "x" << ed->getHeight() << "\n";
    }

    std::cout << (failures == 0 ? "ALL OK\n" : juce::String (failures) + " FAILURE(S)\n");
    return failures == 0 ? 0 : 1;
}
