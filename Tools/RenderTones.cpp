// Offline harness for the KHRUANGBIN and OCEAN ALLEY all-in-ones: same synthetic guitar as the MKGEE harness,
// every preset, plus feature checks, WAVs out.
#define TONE_NO_ENTRY 1
#include "../Source/KhruangbinProcessor.cpp"
#include "../Source/OceanAlleyProcessor.cpp"
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>

namespace
{
    constexpr double SR = 48000.0;

    void pluck (std::vector<float>& out, int start, float freq, float amp, juce::Random& rng)
    {
        const int len = juce::jmax (2, (int) std::round (SR / freq));
        std::vector<float> ring ((size_t) len);
        for (auto& s : ring) s = (rng.nextFloat() * 2.0f - 1.0f) * amp;
        for (int i = len - 1; i >= len / 5; --i) ring[(size_t) i] -= 0.6f * ring[(size_t) (i - len / 5)];
        int idx = 0;
        for (int n = 0; n < (int) (SR * 3.5) && start + n < (int) out.size(); ++n)
        {
            const int nxt = (idx + 1) % len;
            const float v = 0.4985f * (ring[(size_t) idx] + ring[(size_t) nxt]);
            out[(size_t) (start + n)] += ring[(size_t) idx];
            ring[(size_t) idx] = v; idx = nxt;
        }
    }

    std::vector<float> makeGuitar()
    {
        std::vector<float> g ((size_t) (SR * 12.0), 0.0f);
        juce::Random rng (42);
        auto hz = [] (int m) { return 440.0f * std::pow (2.0f, (float) (m - 69) / 12.0f); };
        const std::vector<std::vector<int>> chords = { { 40, 47, 54, 56, 59, 66 }, { 49, 56, 59, 64, 66, 71 }, { 45, 52, 56, 61, 64 }, { 47, 54, 59, 63, 68 } };
        int t = 0;
        for (int bar = 0; bar < 4; ++bar)
        {
            int s = t;
            for (int note : chords[(size_t) bar]) { pluck (g, s, hz (note), 0.22f, rng); s += (int) (SR * 0.018); }
            pluck (g, t + (int) (SR * 1.1), hz (chords[(size_t) bar].back() + 2), 0.30f, rng);
            pluck (g, t + (int) (SR * 1.5), hz (chords[(size_t) bar].back()), 0.30f, rng);
            t += (int) (SR * 2.2);
        }
        return g;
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

    float db (float g) { return juce::Decibels::gainToDecibels (g, -120.0f); }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File::getCurrentWorkingDirectory().getChildFile ("renders_tones");
    outDir.createDirectory();
    const auto guitar = makeGuitar();
    const int total = (int) guitar.size();
    bool ok = true;

    auto render = [&] (AllInOneBase& proc, int preset, std::function<void (AllInOneBase&)> tweak)
    {
        proc.setPlayConfigDetails (2, 2, SR, 256);
        proc.setCurrentProgram (preset);
        if (tweak) tweak (proc);
        proc.prepareToPlay (SR, 256);
        juce::AudioBuffer<float> out (2, total);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += 256)
        {
            const int n = juce::jmin (256, total - pos);
            juce::AudioBuffer<float> blk (2, n);
            for (int c = 0; c < 2; ++c) blk.copyFrom (c, 0, guitar.data() + pos, n);
            proc.processBlock (blk, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, blk, c, 0, n);
        }
        return out;
    };
    auto set = [] (AllInOneBase& p, const char* id, float v) { if (auto* r = p.apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    auto report = [&] (const juce::String& tag, const juce::AudioBuffer<float>& b)
    {
        bool finite = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < total; ++i) if (! std::isfinite (b.getSample (c, i))) finite = false;
        const float pkv = b.getMagnitude (0, total);
        std::printf ("%-24s peak %6.1f dB  rms L %6.1f / R %6.1f  tail(10-12s) %6.1f  centroid %5.0f Hz  %s\n", tag.toRawUTF8(),
                     db (pkv), db (b.getRMSLevel (0, 0, total)), db (b.getRMSLevel (1, 0, total)),
                     db (b.getRMSLevel (0, (int) (10 * SR), (int) (2 * SR))), centroid (b), finite ? "ok" : "NaN!!");
        ok = ok && finite && pkv < 1.2f;
    };

    // ---- reverb engines alone: wet level vs input with steady filtered noise (sanity of the gain structure)
    {
        juce::Random r (3);
        const float fs = (float) (SR * 2.0);
        const int len = (int) (fs * 3.0);
        tb::SpringTank sp; sp.prepare (fs, 37.0f);
        tb::FDN fd; fd.prepare (fs);
        double ein = 0, esp = 0, efd = 0; float lp = 0;
        for (int i = 0; i < len; ++i)
        {
            lp += 0.1f * ((r.nextFloat() * 2.0f - 1.0f) - lp);
            const float x = lp * 0.3f;
            const float s1 = sp.process (x, 0.5f);
            float l, rr; fd.process (x, x, 0.7f, 6.5f, 1800.0f, 0.3f, l, rr);
            if (i > len / 3) { ein += x * x; esp += s1 * s1; efd += l * l; }
        }
        std::printf ("engine: input %.1f dB | spring wet %.1f dB | FDN wet %.1f dB\n",
                     10 * std::log10 (ein), 10 * std::log10 (esp), 10 * std::log10 (efd));
    }

    std::printf ("---- KHRUANGBIN\n");
    {
        KhruangbinProcessor probe;
        for (int i = 0; i < probe.getNumPrograms(); ++i)
        {
            KhruangbinProcessor proc;
            auto b = render (proc, i, {});
            report (proc.getProgramName (i), b);
            writeWav (outDir.getChildFile ("K" + juce::String (i + 1).paddedLeft ('0', 2) + " " + proc.getProgramName (i) + ".wav"), b);
        }
        // feature checks on the default preset
        auto measure = [&] (std::function<void (AllInOneBase&)> t) { KhruangbinProcessor pr; return render (pr, 0, t); };
        const auto base = measure ({});
        const auto noWah = measure ([&] (AllInOneBase& p) { set (p, "wahOn", 0); });
        const auto heel = measure ([&] (AllInOneBase& p) { set (p, "wahPos", 0.1f); });
        const auto round = measure ([&] (AllInOneBase& p) { set (p, "flats", 0.0f); set (p, "wahOn", 0); });
        const auto flat = measure ([&] (AllInOneBase& p) { set (p, "flats", 1.0f); set (p, "wahOn", 0); });
        const auto dry = measure ([&] (AllInOneBase& p) { set (p, "springMix", 0.0f); set (p, "warp", 0.0f); });
        std::printf ("check: wah toe-down centroid %.0f Hz | heel %.0f Hz | wah off %.0f Hz\n", centroid (base), centroid (heel), centroid (noWah));
        std::printf ("check: flats 0%% centroid %.0f Hz | flats 100%% %.0f Hz (flats should be darker)\n", centroid (round), centroid (flat));
        std::printf ("check: spring while playing (0-9s) with %.1f dB | without %.1f dB\n",
                     db (base.getRMSLevel (0, 0, (int) (9 * SR))), db (dry.getRMSLevel (0, 0, (int) (9 * SR))));
        std::printf ("check: spring tail 10-12s  with %.1f dB | without %.1f dB\n", db (base.getRMSLevel (0, (int) (10 * SR), (int) (2 * SR))), db (dry.getRMSLevel (0, (int) (10 * SR), (int) (2 * SR))));
    }

    std::printf ("---- OCEAN ALLEY\n");
    {
        OceanAlleyProcessor probe;
        for (int i = 0; i < probe.getNumPrograms(); ++i)
        {
            OceanAlleyProcessor proc;
            auto b = render (proc, i, {});
            report (proc.getProgramName (i), b);
            writeWav (outDir.getChildFile ("O" + juce::String (i + 1).paddedLeft ('0', 2) + " " + proc.getProgramName (i) + ".wav"), b);
        }
        for (int a = 0; a < 3; ++a)
        {
            OceanAlleyProcessor pr;
            auto b = render (pr, 0, [&] (AllInOneBase& p) { set (p, "ampType", (float) a); set (p, "chOn", 0); set (p, "dlOn", 0); set (p, "verbMix", 0.0f); });
            const char* names[3] = { "Twin", "AC30", "Bluesbreaker" };
            std::printf ("check: amp %-13s dry centroid %5.0f Hz  rms %.1f dB\n", names[a], centroid (b), db (b.getRMSLevel (0, 0, total)));
        }
        for (int m = 0; m < 3; ++m)
        {
            OceanAlleyProcessor pr;
            auto b = render (pr, 0, [&] (AllInOneBase& p) { set (p, "verbMode", (float) m); set (p, "verbMix", 0.6f); set (p, "dlOn", 0); });
            const char* names[3] = { "Dark", "Rise", "Dream" };
            if (m == 0)
            {
                OceanAlleyProcessor pz;
                auto z = render (pz, 0, [&] (AllInOneBase& p) { set (p, "verbMix", 0.0f); set (p, "dlOn", 0); });
                std::printf ("check: slo OFF   rms %.1f dB  tail(10-12s) %.1f dB  (reference for the modes below)\n",
                             db (z.getRMSLevel (0, 0, total)), db (z.getRMSLevel (0, (int) (10 * SR), (int) (2 * SR))));
            }
            std::printf ("check: slo %-6s rms %.1f dB  tail(10-12s) %.1f dB  centroid %.0f Hz\n", names[m], db (b.getRMSLevel (0, 0, total)),
                         db (b.getRMSLevel (0, (int) (10 * SR), (int) (2 * SR))), centroid (b));
        }
    }
    std::printf ("renders -> %s\n", outDir.getFullPathName().toRawUTF8());
    return ok ? 0 : 1;
}
