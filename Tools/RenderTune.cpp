// Test bench for the pitch-correction engine (Source/PitchTune.h).
// Synthetic sung notes (glottal pulse + formants) with known pitch errors, vibrato, slides, consonant noise;
// output pitch measured by an independent autocorrelation tracker (not the engine's YIN).
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PitchTune.h"
#include "../Source/ToneBlocks.h"
#include <functional>
#include <cstdio>

namespace
{
    double SR = 48000.0;
    using Traj = std::function<float (float)>;   // time (s) -> midi pitch

    std::vector<float> sing (float seconds, Traj pitch, float vowelF1 = 650, float vowelF2 = 1100, float amp = 0.1f)
    {
        std::vector<float> v ((size_t) (seconds * SR), 0.0f);
        juce::Random rng (11);
        tb::SVF f[4]; const float F[4] = { vowelF1, vowelF2, 2500, 3400 }, G[4] = { 1.0f, 0.5f, 0.25f, 0.12f }, Q[4] = { 8, 12, 20, 22 };
        juce::dsp::IIR::Filter<float> t1, t2;
        t1.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass (SR, 900.0f);
        t2.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass (SR, 2500.0f);
        double ph = 0.0;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const float t = (float) (i / SR);
            const double f0 = 440.0 * std::pow (2.0, (pitch (t) - 69.0) / 12.0);
            ph += f0 / SR; if (ph >= 1.0) ph -= 1.0;
            float g = t2.processSample (t1.processSample ((float) (1.0 - 2.0 * ph))) * 3.0f + (rng.nextFloat() - 0.5f) * 0.02f;
            float o = 0.0f; for (int k = 0; k < 4; ++k) { f[k].process (g, F[k], Q[k], (float) SR); o += f[k].bp * G[k]; }
            const float env = juce::jmin (1.0f, t / 0.04f) * juce::jmin (1.0f, (seconds - t) / 0.08f);
            v[i] = o * amp * env;
        }
        return v;
    }

    struct Out { std::vector<float> lead, harm; int latency; };
    Out run (const std::vector<float>& x, pt::Settings s)
    {
        pt::Engine e; e.set = s; e.prepare (SR, s.lowVoice);
        Out o; o.latency = e.getLatency();
        o.lead.resize (x.size()); o.harm.resize (x.size());
        for (size_t i = 0; i < x.size(); ++i) { float h = 0; o.lead[i] = e.process (x[i], h); o.harm[i] = h; }
        // remove latency so times line up with the input
        o.lead.erase (o.lead.begin(), o.lead.begin() + o.latency); o.lead.resize (x.size(), 0.0f);
        o.harm.erase (o.harm.begin(), o.harm.begin() + o.latency); o.harm.resize (x.size(), 0.0f);
        return o;
    }

    // independent pitch tracker: normalised autocorrelation, 40 ms frame, parabolic peak
    float lastClarity = 0.0f;
    float pitchAt (const std::vector<float>& x, float t, float fmin = 70, float fmax = 1200)
    {
        const int N = (int) (0.04 * SR), c = (int) (t * SR) - N / 2;
        if (c < 0 || c + 2 * N >= (int) x.size()) return -1.0f;
        const int lo = (int) (SR / fmax), hi = (int) (SR / fmin);
        std::vector<double> r ((size_t) hi + 2, 0.0);
        double e0 = 0; for (int j = 0; j < N; ++j) e0 += (double) x[(size_t) (c + j)] * x[(size_t) (c + j)];
        if (e0 < 1e-7) return -1.0f;
        for (int lag = lo; lag <= hi + 1; ++lag)
        {
            double s = 0, e1 = 0;
            for (int j = 0; j < N; ++j) { s += (double) x[(size_t) (c + j)] * x[(size_t) (c + j + lag)]; e1 += (double) x[(size_t) (c + j + lag)] * x[(size_t) (c + j + lag)]; }
            r[(size_t) lag] = s / std::sqrt (e0 * e1 + 1e-20);
        }
        // first strong peak (avoids octave errors)
        double best = 0; int bl = -1;
        for (int lag = lo + 1; lag <= hi; ++lag) if (r[(size_t) lag] > r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1] && r[(size_t) lag] > 0.8) { bl = lag; best = r[(size_t) lag]; break; }
        if (bl < 0) return -1.0f;
        lastClarity = (float) best;
        const double y0 = r[(size_t) bl - 1], y1 = best, y2 = r[(size_t) bl + 1], den = y0 - 2 * y1 + y2;
        const double tau = bl + (std::abs (den) > 1e-12 ? 0.5 * (y0 - y2) / den : 0.0);
        return (float) (69.0 + 12.0 * std::log2 (SR / (tau * 440.0)));
    }
    // pitch statistics over [t0, t1]: mean and std in cents relative to `ref`
    struct Stat { float mean, sd, maxStep; int frames; };
    Stat stats (const std::vector<float>& x, float t0, float t1, float ref)
    {
        std::vector<float> c;
        const float fr = 440.0f * std::pow (2.0f, (ref - 69.0f) / 12.0f);
        for (float t = t0; t < t1; t += 0.005f) { const float m = pitchAt (x, t, fr * 0.62f, fr * 1.6f); if (m > 0) c.push_back ((m - ref) * 100.0f); }
        Stat s { 0, 0, 0, (int) c.size() };
        if (c.empty()) return s;
        for (float v : c) s.mean += v; s.mean /= c.size();
        for (float v : c) s.sd += (v - s.mean) * (v - s.mean); s.sd = std::sqrt (s.sd / c.size());
        for (size_t i = 1; i < c.size(); ++i) s.maxStep = juce::jmax (s.maxStep, std::abs (c[i] - c[i - 1]));
        return s;
    }
    float rmsDb (const std::vector<float>& x, float t0, float t1)
    {
        double e = 0; int n = 0;
        for (int i = (int) (t0 * SR); i < (int) (t1 * SR) && i < (int) x.size(); ++i, ++n) e += (double) x[(size_t) i] * x[(size_t) i];
        return juce::Decibels::gainToDecibels ((float) std::sqrt (e / juce::jmax (1, n)), -150.0f);
    }
    void writeWav (const juce::File& f, const std::vector<float>& a, const std::vector<float>* b = nullptr)
    {
        juce::AudioBuffer<float> buf (b ? 2 : 1, (int) a.size());
        buf.copyFrom (0, 0, a.data(), (int) a.size());
        if (b) buf.copyFrom (1, 0, b->data(), (int) a.size());
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), SR, (unsigned) buf.getNumChannels(), 24, {}, 0));
        if (w) { os.release(); w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples()); }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "renders_tune");
    dir.createDirectory();
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("   [%s] %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    const float A3 = 57.0f, E4 = 64.0f;

    pt::Settings natural; natural.key = 0; natural.scale = 0; natural.retuneMs = 30; natural.humanize = 0.5f; natural.natural = 1.0f; natural.amount = 1.0f; natural.lowVoice = true;

    std::printf ("1. Sour note: A3 sung 35 cents sharp, steady (natural settings)\n");
    {
        auto x = sing (2.0f, [&] (float) { return A3 + 0.35f; });
        auto o = run (x, natural);
        auto si = stats (x, 0.5f, 1.8f, A3), so = stats (o.lead, 0.5f, 1.8f, A3);
        std::printf ("   in %+.1f c  ->  out %+.1f c  (latency %d samples = %.1f ms)\n", si.mean, so.mean, o.latency, o.latency * 1000.0 / SR);
        check (std::abs (so.mean) < 4.0f, "lands within 4 cents of A3");
        check (std::abs (rmsDb (o.lead, 0.3f, 1.8f) - rmsDb (x, 0.3f, 1.8f)) < 0.5f, "level unchanged (< 0.5 dB)");
        writeWav (dir.getChildFile ("1 sour note in-out.wav"), x, &o.lead);
    }
    std::printf ("2. Flat note with vibrato (+-45 c at 5.5 Hz), centre 30 cents flat on E4: natural keeps the vibrato\n");
    {
        auto x = sing (3.0f, [&] (float t) { return E4 - 0.30f + 0.45f * std::sin (6.2832f * 5.5f * t) * juce::jmin (1.0f, t / 0.4f); }, 500, 1700);
        auto o = run (x, natural);
        pt::Settings hard = natural; hard.retuneMs = 0; hard.natural = 0; hard.humanize = 0;
        auto h = run (x, hard);
        auto si = stats (x, 0.8f, 2.7f, E4), so = stats (o.lead, 0.8f, 2.7f, E4), sh = stats (h.lead, 0.8f, 2.7f, E4);
        std::printf ("   in centre %+.1f c vib %.1f c | natural: centre %+.1f c vib %.1f c | hard-tune: centre %+.1f c vib %.1f c\n",
                     si.mean, si.sd, so.mean, so.sd, sh.mean, sh.sd);
        check (std::abs (so.mean) < 5.0f, "natural: pitch centre corrected to E4");
        check (so.sd > 0.8f * si.sd && so.sd < 1.2f * si.sd, "natural: vibrato depth kept within 20%");
        check (sh.sd < 0.35f * si.sd, "hard-tune setting flattens the vibrato (the T-Pain effect works)");
        writeWav (dir.getChildFile ("2 vibrato natural.wav"), x, &o.lead);
        writeWav (dir.getChildFile ("2 vibrato hard.wav"), x, &h.lead);
    }
    std::printf ("3. Key/scale: C major, singer drifts to F + 40 cents (between F and F#)\n");
    {
        auto x = sing (2.0f, [&] (float) { return 65.4f; });
        pt::Settings s = natural; s.scale = 1;
        auto o = run (x, s);
        auto so = stats (o.lead, 0.5f, 1.8f, 65.0f);
        std::printf ("   out %+.1f c from F\n", so.mean);
        check (std::abs (so.mean) < 5.0f, "snaps to F (F# is not in C major)");
    }
    std::printf ("4. Slide: A3 -> C4 over 300 ms (a deliberate scoop) — no jumps, ends in tune\n");
    {
        auto x = sing (2.5f, [&] (float t) { return t < 0.8f ? A3 + 0.1f : t < 1.1f ? A3 + 0.1f + 2.9f * (t - 0.8f) / 0.3f : 60.0f - 0.15f; });
        auto o = run (x, natural);
        auto sl = stats (o.lead, 0.4f, 2.3f, 60.0f), end = stats (o.lead, 1.7f, 2.3f, 60.0f);
        std::printf ("   biggest 5 ms pitch step %.1f c, end of note %+.1f c from C4\n", sl.maxStep, end.mean);
        check (sl.maxStep < 60.0f, "no pitch jumps or glitches through the slide");
        check (std::abs (end.mean) < 5.0f, "ends in tune");
    }
    std::printf ("5. Flex: a slow 80-cent bend is left alone with flex up, pulled with flex off\n");
    {
        auto x = sing (2.0f, [&] (float t) { return A3 + 0.45f * juce::jmin (1.0f, t / 1.0f); });
        pt::Settings f = natural; f.flex = 1.0f;
        auto o = run (x, f), o0 = run (x, natural);
        auto si = stats (x, 0.9f, 1.4f, A3), sf = stats (o.lead, 0.9f, 1.4f, A3), s0 = stats (o0.lead, 0.9f, 1.4f, A3);
        std::printf ("   bend peak in %+.1f c | flex on %+.1f c | flex off %+.1f c\n", si.mean, sf.mean, s0.mean);
        check (std::abs (sf.mean - si.mean) < 12.0f, "flex on: expressive bend passes through");
        check (std::abs (s0.mean) < std::abs (si.mean) * 0.5f, "flex off: bend gets pulled toward the note");
    }
    std::printf ("6. Transparency: perfectly in-tune note, amount 100%%\n");
    {
        auto x = sing (2.0f, [&] (float) { return A3; });
        auto o = run (x, natural);
        // compare against the input after the engine's (time-varying, sub-period) alignment: use spectrum-level diff
        auto so = stats (o.lead, 0.4f, 1.8f, A3);
        std::printf ("   out %+.2f c, level %.2f dB vs in\n", so.mean, rmsDb (o.lead, 0.3f, 1.8f) - rmsDb (x, 0.3f, 1.8f));
        check (std::abs (so.mean) < 1.5f, "in-tune note untouched (within 1.5 cents)");
    }
    std::printf ("7. High voice range (sister): A4 18 cents flat with vibrato, high range\n");
    {
        auto x = sing (2.5f, [&] (float t) { return 69.0f - 0.18f + 0.3f * std::sin (6.2832f * 6.0f * t) * juce::jmin (1.0f, t / 0.5f); }, 700, 1200);
        pt::Settings s = natural; s.lowVoice = false;
        auto o = run (x, s);
        auto si = stats (x, 0.8f, 2.3f, 69.0f), so = stats (o.lead, 0.8f, 2.3f, 69.0f);
        std::printf ("   in %+.1f c (vib %.1f) -> out %+.1f c (vib %.1f), latency %.1f ms\n", si.mean, si.sd, so.mean, so.sd, o.latency * 1000.0 / SR);
        check (std::abs (so.mean) < 4.0f && so.sd > 0.75f * si.sd, "corrected, vibrato kept");
    }
    std::printf ("8. Low voice (dad): G2 (98 Hz) 25 cents sharp\n");
    {
        auto x = sing (2.0f, [&] (float) { return 43.25f; }, 600, 1000);
        auto o = run (x, natural);
        auto so = stats (o.lead, 0.5f, 1.8f, 43.0f);
        std::printf ("   out %+.1f c from G2\n", so.mean);
        check (std::abs (so.mean) < 4.0f, "low notes tracked and corrected");
    }
    std::printf ("9. Harmony: E4 in C major, a third above should be G4; a third below C4\n");
    {
        auto x = sing (2.0f, [&] (float) { return E4 + 0.1f; }, 500, 1700);
        pt::Settings s = natural; s.scale = 1; s.harmony = 2; s.lowVoice = false;
        auto o = run (x, s);
        s.harmony = -2; auto b = run (x, s);
        auto sh = stats (o.harm, 0.5f, 1.8f, 67.0f), sb = stats (b.harm, 0.5f, 1.8f, 60.0f);
        std::printf ("   third above %+.1f c from G4 | third below %+.1f c from C4 | harmony level %.1f dB vs lead\n",
                     sh.mean, sb.mean, rmsDb (o.harm, 0.4f, 1.8f) - rmsDb (o.lead, 0.4f, 1.8f));
        check (std::abs (sh.mean) < 5.0f && std::abs (sb.mean) < 5.0f, "harmony lands on the right in-key notes");
        writeWav (dir.getChildFile ("9 harmony third above.wav"), o.lead, &o.harm);
    }
    std::printf ("10. Robustness: noise, silence, a hard 's', clipping-level input\n");
    {
        std::vector<float> x ((size_t) (2.0 * SR), 0.0f);
        juce::Random r (5);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const float t = (float) (i / SR);
            x[i] = t < 0.5f ? 0.0f : t < 1.0f ? (r.nextFloat() - 0.5f) * 0.2f : t < 1.5f ? 0.95f * std::sin (6.2832f * 220.0f * t) : 0.0f;
        }
        auto o = run (x, natural);
        bool finite = true; float pk = 0; for (float v : o.lead) { finite = finite && std::isfinite (v); pk = juce::jmax (pk, std::abs (v)); }
        std::printf ("   noise level in %.1f out %.1f dB | peak out %.2f | silence out %.1f dB\n",
                     rmsDb (x, 0.55f, 0.95f), rmsDb (o.lead, 0.55f, 0.95f), pk, rmsDb (o.lead, 1.7f, 1.95f));
        check (finite && pk < 1.2f, "no NaN / no blow-ups");
        check (std::abs (rmsDb (o.lead, 0.55f, 0.95f) - rmsDb (x, 0.55f, 0.95f)) < 1.5f, "consonant noise passes at the same level");
    }
    std::printf ("12. Melody with instant note jumps (A3 C4 E4 D4 B3, 0.5 s each), all 30 cents sharp, with vibrato\n");
    {
        const float notes[5] = { 57, 60, 64, 62, 59 };
        auto x = sing (2.6f, [&] (float t) { const int k = juce::jlimit (0, 4, (int) (t / 0.5f)); return notes[k] + 0.30f + 0.2f * std::sin (6.2832f * 5.5f * t); });
        auto o = run (x, natural);
        float worst = 0.0f;
        for (int k = 0; k < 5; ++k)
        {
            auto st = stats (o.lead, k * 0.5f + 0.15f, k * 0.5f + 0.48f, notes[k]);
            auto si = stats (x, k * 0.5f + 0.15f, k * 0.5f + 0.48f, notes[k]);
            std::printf ("   note %d: in %+.1f c (sd %.1f, %d fr) -> out %+.1f c (sd %.1f, %d fr)\n", k + 1, si.mean, si.sd, si.frames, st.mean, st.sd, st.frames);
            worst = juce::jmax (worst, std::abs (st.mean));
        }
        check (worst < 6.0f, "every note's centre lands within 6 cents, 150 ms after the jump");
    }
    std::printf ("11. Sound quality: periodicity (1.0 = perfectly clean voice) before / after shifting\n");
    {
        auto clarity = [&] (const std::vector<float>& x) { double c = 0; int k = 0; for (float t = 0.5f; t < 1.8f; t += 0.01f) if (pitchAt (x, t) > 0) { c += lastClarity; ++k; } return k ? (float) (c / k) : 0.0f; };
        auto x = sing (2.0f, [&] (float) { return A3 + 0.45f; });
        auto o = run (x, natural);
        auto y = sing (2.0f, [&] (float) { return E4; }, 500, 1700);
        pt::Settings s = natural; s.scale = 1; s.harmony = 2; s.lowVoice = false;
        auto h = run (y, s);
        std::printf ("   sung %.4f | corrected 45 c %.4f | harmony (+3 semitones) %.4f\n", clarity (x), clarity (o.lead), clarity (h.harm));
        check (clarity (o.lead) > clarity (x) - 0.01f, "correction adds no roughness");
        check (clarity (h.harm) > clarity (y) - 0.03f, "harmony voice is clean");
    }
    std::printf ("%s (%d failed)\n", fails == 0 ? "ALL PASS" : "SOME FAILED", fails);
    return fails == 0 ? 0 : 1;
}
