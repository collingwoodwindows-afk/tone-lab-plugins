// Offline harness for OLD SCHOOL VOX: a synthetic singer (glottal source + formants, vibrato, phrases at different
// loudness, "s" consonants, room noise) through every preset, plus a check for each stage. WAVs out.
#define TONE_NO_ENTRY 1
#include "../Source/VoxProcessor.cpp"
#include "../Source/OliviaProcessor.cpp"
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>

namespace
{
    constexpr double SR = 48000.0;
    constexpr int TOTAL = (int) (SR * 16.0);
    struct Seg { int a, b; };
    std::vector<Seg> sibSegs, vowelSegs, phraseSegs;
    const Seg preroll { 0, (int) (0.9 * SR) };

    std::vector<float> makeVoice()
    {
        std::vector<float> v ((size_t) TOTAL, 0.0f);
        juce::Random rng (7);
        // room noise floor, about -60 dBFS
        float nlp = 0.0f;
        for (auto& s : v) { nlp += 0.3f * ((rng.nextFloat() * 2.0f - 1.0f) - nlp); s = nlp * 0.0018f; }

        struct Vowel { float f[4], bw[4], g[4]; };
        const Vowel vowels[4] = {
            { { 730, 1090, 2440, 3400 }, { 80, 90, 120, 160 }, { 1.0f, 0.5f, 0.25f, 0.12f } },   // ah
            { { 570, 840, 2410, 3300 },  { 70, 80, 110, 150 }, { 1.0f, 0.45f, 0.2f, 0.1f } },    // oh
            { { 530, 1840, 2480, 3500 }, { 60, 90, 120, 160 }, { 1.0f, 0.4f, 0.3f, 0.15f } },    // eh
            { { 300, 2200, 2950, 3700 }, { 50, 100, 120, 160 }, { 1.0f, 0.3f, 0.3f, 0.18f } },   // ee
        };
        const float phraseDb[5] = { -6.0f, 0.0f, -12.0f, -3.0f, -9.0f };   // a singer who gets loud and quiet
        const int notes[5][3] = { { 50, 52, 55 }, { 57, 55, 52 }, { 48, 50, 52 }, { 55, 57, 59 }, { 52, 50, 45 } };
        int t = (int) (1.0 * SR);
        for (int ph = 0; ph < 5; ++ph)
        {
            const int start = t;
            // "s" at the top of the phrase
            {
                const int len = (int) (0.12 * SR);
                float h1 = 0, h2 = 0, prev = 0;
                for (int i = 0; i < len; ++i)
                {
                    const float w = rng.nextFloat() * 2.0f - 1.0f;
                    const float hp = w - prev; prev = w;              // crude HP + a resonance near 7 kHz
                    h1 += 0.9f * (hp - h1); h2 += 0.5f * (h1 - h2);
                    const float env = std::sin (juce::MathConstants<float>::pi * (float) i / (float) len);
                    v[(size_t) (t + i)] += (h1 - 0.5f * h2) * env * 0.09f * juce::Decibels::decibelsToGain (phraseDb[ph] * 0.5f);
                }
                sibSegs.push_back ({ t, t + len });
                t += len;
            }
            const float amp = 0.11f * juce::Decibels::decibelsToGain (phraseDb[ph]);
            const int vStart = t;
            float phase = 0.0f;
            juce::dsp::IIR::Filter<float> tilt1, tilt2;
            tilt1.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass (SR, 900.0f);
            tilt2.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass (SR, 2500.0f);
            tb::SVF form[4];
            for (int nIdx = 0; nIdx < 3; ++nIdx)
            {
                const int len = (int) (0.7 * SR);
                const float f0 = 440.0f * std::pow (2.0f, (float) (notes[ph][nIdx] - 69) / 12.0f);
                const Vowel& vw = vowels[(ph + nIdx) % 4];
                for (int i = 0; i < len; ++i)
                {
                    const float tt = (float) i / (float) SR;
                    const float vib = tt > 0.3f ? 0.012f * std::sin (juce::MathConstants<float>::twoPi * 5.5f * tt) : 0.0f;
                    const float f = f0 * (1.0f + vib + 0.002f * (rng.nextFloat() - 0.5f));
                    phase += f / (float) SR; if (phase >= 1.0f) phase -= 1.0f;
                    float g = 1.0f - 2.0f * phase;                     // saw-ish glottal pulse, tilted
                    g = tilt2.processSample (tilt1.processSample (g)) * 3.0f + (rng.nextFloat() - 0.5f) * 0.03f;
                    float o = 0.0f;
                    for (int k = 0; k < 4; ++k) { form[k].process (g, vw.f[k], vw.f[k] / vw.bw[k], (float) SR); o += form[k].bp * vw.g[k]; }
                    const float aEnv = juce::jmin (1.0f, (float) i / (0.03f * (float) SR)) * juce::jmin (1.0f, (float) (len - i) / (0.06f * (float) SR));
                    v[(size_t) (t + i)] += o * amp * aEnv;
                }
                t += len;
            }
            vowelSegs.push_back ({ vStart + (int) (0.1 * SR), t - (int) (0.1 * SR) });
            phraseSegs.push_back ({ start, t });
            t += (int) (0.45 * SR);
        }
        return v;
    }

    void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b)
    {
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
        if (os == nullptr) return;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), SR, (unsigned) b.getNumChannels(), 24, {}, 0));
        if (w == nullptr) return;
        os.release();
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    float db (double g) { return juce::Decibels::gainToDecibels ((float) g, -120.0f); }
    double rms (const juce::AudioBuffer<float>& b, int c, Seg s)
    {
        double e = 0; for (int i = s.a; i < s.b; ++i) e += (double) b.getSample (c, i) * b.getSample (c, i);
        return std::sqrt (e / juce::jmax (1, s.b - s.a));
    }
    // energy above 5 kHz in a segment (simple 4th-order HP)
    double hfRms (const juce::AudioBuffer<float>& b, Seg s)
    {
        juce::dsp::IIR::Filter<float> f1, f2;
        f1.coefficients = f2.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (SR, 5000.0f);
        double e = 0;
        for (int i = juce::jmax (0, s.a - 2000); i < s.b; ++i)
        {
            const float y = f2.processSample (f1.processSample (b.getSample (0, i)));
            if (i >= s.a) e += (double) y * y;
        }
        return std::sqrt (e / juce::jmax (1, s.b - s.a));
    }
    float centroid (const juce::AudioBuffer<float>& b)
    {
        constexpr int order = 12, N = 1 << order;
        juce::dsp::FFT fft (order);
        juce::dsp::WindowingFunction<float> win (N, juce::dsp::WindowingFunction<float>::hann);
        std::vector<float> buf (2 * N);
        double num = 0, den = 0;
        for (int pos = 0; pos + N < b.getNumSamples(); pos += N)
        {
            std::fill (buf.begin(), buf.end(), 0.0f);
            std::copy (b.getReadPointer (0) + pos, b.getReadPointer (0) + pos + N, buf.begin());
            win.multiplyWithWindowingTable (buf.data(), N);
            fft.performFrequencyOnlyForwardTransform (buf.data());
            for (int k = 1; k < N / 2; ++k) { const double f = k * SR / N; num += f * buf[(size_t) k]; den += buf[(size_t) k]; }
        }
        return den > 0 ? (float) (num / den) : 0.0f;
    }
    // loudness spread across the five phrases (vowel parts only)
    float spread (const juce::AudioBuffer<float>& b)
    {
        float lo = 1e9f, hi = -1e9f;
        for (auto s : vowelSegs) { const float d = db (rms (b, 0, s)); lo = juce::jmin (lo, d); hi = juce::jmax (hi, d); }
        return hi - lo;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File::getCurrentWorkingDirectory().getChildFile ("renders_vox");
    outDir.createDirectory();
    const auto voice = makeVoice();
    bool ok = true;

    auto renderSig = [&] (const std::vector<float>& sig, int preset, std::function<void (VoxProcessor&)> tweak)
    {
        VoxProcessor proc;
        proc.setPlayConfigDetails (1, 2, SR, 256);
        proc.setCurrentProgram (preset);
        if (tweak) tweak (proc);
        proc.prepareToPlay (SR, 256);
        const int total = (int) sig.size();
        juce::AudioBuffer<float> out (2, total);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += 256)
        {
            const int n = juce::jmin (256, total - pos);
            juce::AudioBuffer<float> blk (2, n);
            blk.copyFrom (0, 0, sig.data() + pos, n);
            blk.clear (1, 0, n);
            proc.processBlock (blk, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, blk, c, 0, n);
        }
        return out;
    };
    auto render = [&] (int preset, std::function<void (VoxProcessor&)> tweak) { return renderSig (voice, preset, tweak); };
    auto renderOD = [&] (const std::vector<float>& sig, int preset, std::function<void (OliviaProcessor&)> tweak, int* latencyOut = nullptr)
    {
        OliviaProcessor proc;
        proc.setPlayConfigDetails (1, 2, SR, 256);
        proc.setCurrentProgram (preset);
        if (tweak) tweak (proc);
        proc.prepareToPlay (SR, 256);
        const int total = (int) sig.size();
        juce::AudioBuffer<float> out (2, total);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += 256)
        {
            const int nn = juce::jmin (256, total - pos);
            juce::AudioBuffer<float> blk (2, nn);
            blk.copyFrom (0, 0, sig.data() + pos, nn); blk.clear (1, 0, nn);
            proc.processBlock (blk, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, blk, c, 0, nn);
        }
        if (latencyOut) *latencyOut = proc.getLatencySamples();
        return out;
    };
    auto set = [] (AllInOneBase& p, const char* id, float v) { if (auto* r = p.apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    auto sibRatio = [&] (const juce::AudioBuffer<float>& b)   // "s" HF vs vowel HF, dB
    {
        double s = 0, v = 0;
        for (auto g : sibSegs) s += hfRms (b, g);
        for (auto g : vowelSegs) v += hfRms (b, g);
        return db (s / sibSegs.size()) - db (v / vowelSegs.size());
    };

    // the dry voice, for reference
    {
        juce::AudioBuffer<float> d (2, TOTAL);
        for (int c = 0; c < 2; ++c) d.copyFrom (c, 0, voice.data(), TOTAL);
        std::printf ("DRY voice: rms %.1f dB  phrase spread %.1f dB  sibilance %.1f dB  noise %.1f dB  centroid %.0f Hz\n",
                     db (rms (d, 0, { 0, TOTAL })), spread (d), sibRatio (d), db (rms (d, 0, preroll)), centroid (d));
        writeWav (outDir.getChildFile ("00 dry voice.wav"), d);
    }

    std::printf ("---- PRESETS\n");
    VoxProcessor probe;
    for (int i = 0; i < probe.getNumPrograms(); ++i)
    {
        auto b = render (i, {});
        bool finite = true;
        for (int c = 0; c < 2; ++c) for (int k = 0; k < TOTAL; ++k) if (! std::isfinite (b.getSample (c, k))) finite = false;
        const float pk = b.getMagnitude (0, TOTAL);
        std::printf ("%-20s peak %6.1f  rms L %6.1f R %6.1f  spread %4.1f  sib %5.1f  noise %6.1f  tail %6.1f  cent %5.0f  %s\n",
                     probe.getProgramName (i).toRawUTF8(), db (pk), db (rms (b, 0, { 0, TOTAL })), db (rms (b, 1, { 0, TOTAL })),
                     spread (b), sibRatio (b), db (rms (b, 0, preroll)), db (rms (b, 0, { TOTAL - (int) (1.5 * SR), TOTAL })),
                     centroid (b), finite ? "ok" : "NaN!!");
        ok = ok && finite && pk < 1.0f;
        writeWav (outDir.getChildFile ("V" + juce::String (i + 1).paddedLeft ('0', 2) + " " + probe.getProgramName (i).replace ("'", "") + ".wav"), b);
    }

    std::printf ("---- STAGE CHECKS (default preset, reverb/slap off unless noted)\n");
    auto dryish = [&] (VoxProcessor& p) { set (p, "verbMix", 0.0f); set (p, "slap", 0.0f); };
    {
        auto a = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "deess", 0.0f); });
        auto b = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "deess", 1.0f); });
        double va = 0, vb = 0; for (auto g : vowelSegs) { va += hfRms (a, g); vb += hfRms (b, g); }
        std::printf ("de-ess: sibilance off %.1f dB -> full %.1f dB  (vowel top end moved %.1f dB)\n", sibRatio (a), sibRatio (b), db (vb) - db (va));
        ok = ok && (sibRatio (a) - sibRatio (b) > 5.0f) && std::abs (db (vb) - db (va)) < 2.0f;
    }
    {
        auto a = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "gate", 0.0f); });
        auto b = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "gate", 0.3f); });
        auto c = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "gate", 0.6f); });
        double va = 0, vc = 0; for (auto g : vowelSegs) { va += rms (a, 0, g); vc += rms (c, 0, g); }
        std::printf ("gate: noise between takes off %.1f | 30%% %.1f | 60%% %.1f dB  (singing moved %.2f dB at 60%%)\n",
                     db (rms (a, 0, preroll)), db (rms (b, 0, preroll)), db (rms (c, 0, preroll)), db (vc) - db (va));
    }
    {
        auto a = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "opto", 0.0f); set (p, "fet", 0.0f); });
        auto b = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "opto", 0.8f); set (p, "fet", 0.0f); });
        auto c = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "opto", 0.0f); set (p, "fet", 0.8f); });
        auto d = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "opto", 0.6f); set (p, "fet", 0.5f); });
        std::printf ("comp: phrase spread none %.1f | LA-2A 80%% %.1f | 1176 80%% %.1f | both %.1f dB   (rms %.1f / %.1f / %.1f / %.1f)\n",
                     spread (a), spread (b), spread (c), spread (d), db (rms (a, 0, { 0, TOTAL })), db (rms (b, 0, { 0, TOTAL })),
                     db (rms (c, 0, { 0, TOTAL })), db (rms (d, 0, { 0, TOTAL })));
    }
    {
        // tube: harmonics of a 220 Hz sine at singing level
        std::vector<float> sine ((size_t) (SR * 1.0));
        for (size_t i = 0; i < sine.size(); ++i) sine[i] = 0.2f * std::sin (juce::MathConstants<float>::twoPi * 220.0f * (float) i / (float) SR);
        auto harm = [&] (const juce::AudioBuffer<float>& b, float f)
        {
            double re = 0, im = 0; const int a0 = (int) (0.5 * SR), n = (int) (0.4 * SR);
            for (int i = 0; i < n; ++i) { const double ph = juce::MathConstants<double>::twoPi * f * i / SR; re += b.getSample (0, a0 + i) * std::cos (ph); im += b.getSample (0, a0 + i) * std::sin (ph); }
            return std::sqrt (re * re + im * im) * 2.0 / n;
        };
        auto flat = [&] (VoxProcessor& p) { dryish (p); set (p, "opto", 0); set (p, "fet", 0); set (p, "tape", 0); set (p, "deess", 0); set (p, "mic", 0); set (p, "gate", 0);
                                            set (p, "lowBoost", 0); set (p, "presence", 1.0f / 6.0f); set (p, "air", 0); };
        for (float t : { 0.0f, 0.5f, 1.0f })
        {
            auto b = renderSig (sine, 0, [&] (VoxProcessor& p) { flat (p); set (p, "tube", t); });
            const double h1 = harm (b, 220), h2 = harm (b, 440), h3 = harm (b, 660);
            std::printf ("tube %3.0f%%: fundamental %.1f dB  2nd %.1f dBc  3rd %.1f dBc\n", t * 100, db (h1), db (h2) - db (h1), db (h3) - db (h1));
        }
    }
    {
        // slapback + verb types with a click
        std::vector<float> click ((size_t) (SR * 3.0), 0.0f);
        for (int i = 0; i < 48; ++i) click[(size_t) (4800 + i)] = 0.5f * std::sin (juce::MathConstants<float>::pi * i / 48.0f);
        auto b = renderSig (click, 0, [&] (VoxProcessor& p) { set (p, "verbMix", 0); set (p, "slap", 0.6f); set (p, "slapTime", 120.0f); set (p, "slapFb", 0.0f); set (p, "gate", 0); });
        int pk1 = 0, pk2 = 0; float m1 = 0, m2 = 0;
        for (int i = 0; i < (int) click.size(); ++i)
        {
            const float a = std::abs (b.getSample (0, i));
            if (i < 4800 + 2400) { if (a > m1) { m1 = a; pk1 = i; } }
            else if (a > m2) { m2 = a; pk2 = i; }
        }
        std::printf ("slap: echo lands %.1f ms after the voice (set 120), %.1f dB below it\n", (pk2 - pk1) * 1000.0 / SR, db (m2) - db (m1));
        const char* names[3] = { "Plate", "Chamber", "Spring" };
        for (int t = 0; t < 3; ++t)
        {
            auto v = renderSig (click, 0, [&] (VoxProcessor& p) { set (p, "slap", 0); set (p, "verbType", (float) t); set (p, "verbMix", 0.5f); set (p, "verbDecay", 1.5f); set (p, "gate", 0); set (p, "predelay", 60.0f); });
            // where does the reverb start (first sample after the dry click above -50 dB), and how long does it ring
            auto z = renderSig (click, 0, [&] (VoxProcessor& p) { set (p, "slap", 0); set (p, "verbMix", 0); set (p, "gate", 0); });
            for (int c = 0; c < 2; ++c) v.addFrom (c, 0, z, c, 0, v.getNumSamples(), -1.0f);   // reverb only
            int onset = -1; for (int i = 4800; i < (int) click.size(); ++i) if (std::abs (v.getSample (0, i)) > 0.002f) { onset = i; break; }
            const float e1 = db (rms (v, 0, { 4800 + (int) (0.1 * SR), 4800 + (int) (0.3 * SR) }));
            const float e2 = db (rms (v, 0, { 4800 + (int) (1.0 * SR), 4800 + (int) (1.2 * SR) }));
            std::printf ("verb %-8s first reflection %.0f ms after the click, early %.1f dB, 1 s later %.1f dB (decay %.1f dB)\n",
                         names[t], (onset - 4800) * 1000.0 / SR, e1, e2, e2 - e1);
        }
    }
    {
        auto a = render (0, [&] (VoxProcessor& p) { dryish (p); });
        auto b = render (0, [&] (VoxProcessor& p) { dryish (p); set (p, "double", 0.7f); });
        auto corr = [&] (const juce::AudioBuffer<float>& x)
        {
            double lr = 0, ll = 0, rr = 0;
            for (int i = 0; i < TOTAL; ++i) { const double l = x.getSample (0, i), r = x.getSample (1, i); lr += l * r; ll += l * l; rr += r * r; }
            return lr / std::sqrt (ll * rr + 1e-12);
        };
        std::printf ("double: L/R correlation %.2f -> %.2f (lower = wider), level %.1f -> %.1f dB\n", corr (a), corr (b),
                     db (rms (a, 0, { 0, TOTAL })), db (rms (b, 0, { 0, TOTAL })));
    }
    // =====================================================================================  OLIVIA DEAN VOX
    std::printf ("==== OLIVIA DEAN VOX presets\n");
    {
        OliviaProcessor od;
        for (int i = 0; i < od.getNumPrograms(); ++i)
        {
            auto b = renderOD (voice, i, {});
            bool finite = true;
            for (int c = 0; c < 2; ++c) for (int k = 0; k < TOTAL; ++k) if (! std::isfinite (b.getSample (c, k))) finite = false;
            const float pk = b.getMagnitude (0, TOTAL);
            std::printf ("%-20s peak %6.1f  rms L %6.1f R %6.1f  spread %4.1f  sib %5.1f  noise %6.1f  tail %6.1f  cent %5.0f  %s\n",
                         od.getProgramName (i).toRawUTF8(), db (pk), db (rms (b, 0, { 0, TOTAL })), db (rms (b, 1, { 0, TOTAL })),
                         spread (b), sibRatio (b), db (rms (b, 0, preroll)), db (rms (b, 0, { TOTAL - (int) (1.5 * SR), TOTAL })),
                         centroid (b), finite ? "ok" : "NaN!!");
            ok = ok && finite && pk < 1.0f;
            writeWav (outDir.getChildFile ("OD" + juce::String (i + 1).paddedLeft ('0', 2) + " " + od.getProgramName (i).replace ("&", "and") + ".wav"), b);
        }
    }
    std::printf ("---- OLIVIA stage checks\n");
    {
        auto plain = [&] (OliviaProcessor& p) { set (p, "verbMix", 0); set (p, "echo", 0); set (p, "tuneOn", 0); };
        // SMOOTH: voice plus a harsh 3.1 kHz resonance that comes and goes
        std::vector<float> harsh (voice);
        for (auto sgm : vowelSegs) for (int k = sgm.a; k < sgm.b; ++k)
            harsh[(size_t) k] += 0.03f * std::sin (6.2832f * 3100.0f * (float) k / (float) SR) * (std::sin (6.2832f * 1.5f * (float) k / (float) SR) > 0.0f ? 1.0f : 0.0f);
        auto bandDb = [&] (const juce::AudioBuffer<float>& b, float f)
        {
            juce::dsp::IIR::Filter<float> bp; bp.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (SR, f, 8.0f);
            double e = 0; for (int k = 0; k < TOTAL; ++k) { const float v = bp.processSample (b.getSample (0, k)); e += (double) v * v; }
            return db (std::sqrt (e / TOTAL)) - db (rms (b, 0, { 0, TOTAL }));
        };
        auto s0 = renderOD (harsh, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "smooth", 0.0f); });
        auto s1 = renderOD (harsh, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "smooth", 1.0f); });
        auto c0 = renderOD (voice, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "smooth", 0.0f); });
        auto c1 = renderOD (voice, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "smooth", 1.0f); });
        std::printf ("smooth: harsh 3.1k resonance %.1f -> %.1f dB (rel. to voice) | clean voice 3.1k band moved %.1f dB, 1.1k band %.1f dB\n",
                     bandDb (s0, 3100), bandDb (s1, 3100), bandDb (c1, 3100) - bandDb (c0, 3100), bandDb (c1, 1100) - bandDb (c0, 1100));
        // the ring itself, measured exactly: correlate with a 3.1 kHz sinusoid (voice harmonics average out)
        auto tone = [&] (const juce::AudioBuffer<float>& b)
        {
            double re = 0, im = 0;
            for (int k = 0; k < TOTAL; ++k) { const double ph = 6.283185307 * 3100.0 * k / SR; re += b.getSample (0, k) * std::cos (ph); im += b.getSample (0, k) * std::sin (ph); }
            return db (std::sqrt (re * re + im * im) / TOTAL);
        };
        std::printf ("smooth: the 3.1 kHz ring itself %.1f -> %.1f dB (%.1f dB taken out)\n", tone (s0), tone (s1), tone (s0) - tone (s1));
        ok = ok && (tone (s0) - tone (s1) > 4.0f);
        auto p0 = renderOD (voice, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "parallel", 0.0f); set (p, "opto", 0.0f); });
        auto p1 = renderOD (voice, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "parallel", 1.0f); set (p, "opto", 0.0f); });
        std::printf ("parallel: phrase spread %.1f -> %.1f dB, crest %.1f -> %.1f dB (density up, peaks kept)\n", spread (p0), spread (p1),
                     db (p0.getMagnitude (0, TOTAL)) - db (rms (p0, 0, { 0, TOTAL })), db (p1.getMagnitude (0, TOTAL)) - db (rms (p1, 0, { 0, TOTAL })));
        // tune inside the whole chain: the synthetic singer resampled 30 cents sharp
        std::vector<float> sharp;
        {
            const double r = std::pow (2.0, 0.30 / 12.0);
            for (double t = 0; t < TOTAL - 2; t += r) { const int k = (int) t; const float f = (float) (t - k); sharp.push_back (voice[(size_t) k] + f * (voice[(size_t) k + 1] - voice[(size_t) k])); }
            sharp.resize ((size_t) TOTAL, 0.0f);
        }
        int lat = 0;
        auto tOff = renderOD (sharp, 0, [&] (OliviaProcessor& p) { plain (p); }, &lat);
        auto tOn = renderOD (sharp, 0, [&] (OliviaProcessor& p) { set (p, "verbMix", 0); set (p, "echo", 0); set (p, "tuneRange", 0); }, &lat);
        auto centsOff = [&] (const juce::AudioBuffer<float>& b)
        {
            double acc = 0; int cnt = 0;
            for (auto sgm : vowelSegs)
                for (int c = sgm.a + 4800; c + 4800 < sgm.b; c += 2400)
                {
                    const int N = 1920, lo = (int) (SR / 400), hi = (int) (SR / 90);
                    double bestR = 0; int bl = -1; std::vector<double> rr ((size_t) hi + 2, 0.0);
                    for (int lag = lo; lag <= hi + 1; ++lag)
                    {
                        double sum = 0, e0 = 0, e1 = 0;
                        for (int j = 0; j < N; ++j) { const double a = b.getSample (0, c + j), bb = b.getSample (0, c + j + lag); sum += a * bb; e0 += a * a; e1 += bb * bb; }
                        rr[(size_t) lag] = sum / std::sqrt (e0 * e1 + 1e-20);
                    }
                    for (int lag = lo + 1; lag <= hi; ++lag) if (rr[(size_t) lag] > 0.85 && rr[(size_t) lag] >= rr[(size_t) lag - 1] && rr[(size_t) lag] >= rr[(size_t) lag + 1]) { bl = lag; bestR = rr[(size_t) lag]; break; }
                    if (bl < 0) continue;
                    const double y0 = rr[(size_t) bl - 1], y2 = rr[(size_t) bl + 1], den = y0 - 2 * bestR + y2;
                    const double tau = bl + (std::abs (den) > 1e-12 ? 0.5 * (y0 - y2) / den : 0.0);
                    const double m = 69 + 12 * std::log2 (SR / (tau * 440));
                    acc += std::abs (m - std::round (m)) * 100; ++cnt;
                }
            return cnt ? (float) (acc / cnt) : -1.0f;
        };
        auto tRef = renderOD (voice, 0, [&] (OliviaProcessor& p) { plain (p); });
        const float eOff = centsOff (tOff), eOn = centsOff (tOn), eRef = centsOff (tRef);
        std::printf ("   (the in-tune singer measures %.1f c on the same meter: that's the vibrato, which tune keeps)\n", eRef);
        std::printf ("tune in chain: singer 30 c sharp -> tune off avg error %.1f c | tune on %.1f c   (latency %d samples = %.1f ms incl. oversampling)\n",
                     eOff, eOn, lat, lat * 1000.0 / SR);
        ok = ok && eOn >= 0.0f && eOn < eRef + 5.0f;   // extra = the ~150 ms settle after each note jump
        auto h0 = renderOD (voice, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "tuneOn", 1); });
        auto h1 = renderOD (voice, 0, [&] (OliviaProcessor& p) { plain (p); set (p, "tuneOn", 1); set (p, "harmony", 1); set (p, "harmMix", 0.6f); });
        auto corrLR = [&] (const juce::AudioBuffer<float>& x) { double lr = 0, ll = 0, r2 = 0; for (int k = 0; k < TOTAL; ++k) { const double l = x.getSample (0, k), r = x.getSample (1, k); lr += l * r; ll += l * l; r2 += r * r; } return lr / std::sqrt (ll * r2 + 1e-12); };
        std::printf ("harmony: level %.1f -> %.1f dB, stereo correlation %.2f -> %.2f (harmony added, spread)\n",
                     db (rms (h0, 0, { 0, TOTAL })), db (rms (h1, 0, { 0, TOTAL })), corrLR (h0), corrLR (h1));
    }
    std::printf ("renders -> %s\n", outDir.getFullPathName().toRawUTF8());
    return ok ? 0 : 1;
}
