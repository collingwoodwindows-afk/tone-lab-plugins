// Offline harness: synthesises a plucked-guitar strum pattern, runs it through every preset,
// writes WAVs and prints level / sanity stats so the DSP can be checked without a DAW.
#include "../Source/MkgeeProcessor.h"
#define MKG_BOX_NO_ENTRY 1
#include "../Source/BoxProcessor.cpp"
#include <functional>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cmath>

namespace
{
    constexpr double SR = 48000.0;

    // Karplus-Strong string with a pick-position comb and slight body filter
    void pluck (std::vector<float>& out, int start, float freq, float amp, juce::Random& rng)
    {
        const int len = juce::jmax (2, (int) std::round (SR / freq));
        std::vector<float> ring ((size_t) len);
        for (auto& s : ring) s = (rng.nextFloat() * 2.0f - 1.0f) * amp;
        // pick position ~ 1/5 of the string
        for (int i = len - 1; i >= len / 5; --i) ring[(size_t) i] -= 0.6f * ring[(size_t) (i - len / 5)];
        int idx = 0;
        const int total = (int) (SR * 3.5);
        for (int n = 0; n < total && start + n < (int) out.size(); ++n)
        {
            const int nxt = (idx + 1) % len;
            const float v = 0.4985f * (ring[(size_t) idx] + ring[(size_t) nxt]);
            out[(size_t) (start + n)] += ring[(size_t) idx];
            ring[(size_t) idx] = v;
            idx = nxt;
        }
    }

    std::vector<float> makeGuitar()
    {
        std::vector<float> g ((size_t) (SR * 12.0), 0.0f);
        juce::Random rng (42);
        auto hz = [] (int midi) { return 440.0f * std::pow (2.0f, (float) (midi - 69) / 12.0f); };
        // Emaj9-ish, C#m11-ish, Amaj7, B6 — strummed downwards, a few single-note lines
        const std::vector<std::vector<int>> chords = { { 40, 47, 54, 56, 59, 66 }, { 49, 56, 59, 64, 66, 71 },
                                                       { 45, 52, 56, 61, 64 },     { 47, 54, 59, 63, 68 } };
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

    bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b)
    {
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
        if (os == nullptr) return false;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), SR, (unsigned) b.getNumChannels(), 24, {}, 0));
        if (w == nullptr) return false;
        os.release();
        return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    float centroid (const juce::AudioBuffer<float>& b)
    {
        // crude spectral centroid over the whole file via 4096-pt FFT frames (channel 0)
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
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir = argc > 1 ? juce::File (juce::String (argv[1]))
                                       : juce::File::getCurrentWorkingDirectory().getChildFile ("renders");
    outDir.createDirectory();

    const auto guitar = makeGuitar();
    const int total = (int) guitar.size();

    juce::AudioBuffer<float> dryBuf (2, total);
    for (int c = 0; c < 2; ++c) dryBuf.copyFrom (c, 0, guitar.data(), total);
    writeWav (outDir.getChildFile ("00 dry.wav"), dryBuf);
    std::printf ("%-14s peak %6.1f dB  rms %6.1f dB  centroid %5.0f Hz\n", "DRY",
                 juce::Decibels::gainToDecibels (dryBuf.getMagnitude (0, total)),
                 juce::Decibels::gainToDecibels (dryBuf.getRMSLevel (0, 0, total)), centroid (dryBuf));

    MkgeeProcessor probe;
    bool ok = true;
    for (int p = 0; p < probe.getNumPrograms(); ++p)
    {
        MkgeeProcessor proc;
        proc.setPlayConfigDetails (2, 2, SR, 256);
        proc.setCurrentProgram (p);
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

        bool finite = true;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < total; ++i)
                if (! std::isfinite (out.getSample (c, i))) { finite = false; break; }

        const float peak = out.getMagnitude (0, total);
        const float rmsL = out.getRMSLevel (0, 0, total), rmsR = out.getRMSLevel (1, 0, total);
        const auto name = proc.getProgramName (p);
        writeWav (outDir.getChildFile (juce::String (p + 1).paddedLeft ('0', 2) + " " + name + ".wav"), out);
        std::printf ("%-14s peak %6.1f dB  rms L %6.1f / R %6.1f dB  centroid %5.0f Hz  %s\n",
                     name.toRawUTF8(), juce::Decibels::gainToDecibels (peak),
                     juce::Decibels::gainToDecibels (rmsL), juce::Decibels::gainToDecibels (rmsR),
                     centroid (out), finite ? "ok" : "NaN!!");
        ok = ok && finite && peak < 1.5f;
    }
   #if MKGEE_REFERENCE
    std::printf ("reference build: presets only -> %s\n", outDir.getFullPathName().toRawUTF8());
    return ok ? 0 : 1;
   #else
    // ---------------------------------------------------------------- X-VERB + MOOD checks (Dream Police)
    auto run = [&] (std::function<void (MkgeeProcessor&, int)> perBlock)
    {
        MkgeeProcessor proc;
        proc.setPlayConfigDetails (2, 2, SR, 256);
        proc.setCurrentProgram (0);
        proc.prepareToPlay (SR, 256);
        juce::AudioBuffer<float> out (2, total);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += 256)
        {
            perBlock (proc, pos);
            const int n = juce::jmin (256, total - pos);
            juce::AudioBuffer<float> blk (2, n);
            for (int c = 0; c < 2; ++c) blk.copyFrom (c, 0, guitar.data() + pos, n);
            proc.processBlock (blk, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, blk, c, 0, n);
        }
        return out;
    };
    auto setP = [] (MkgeeProcessor& p, const char* id, float v)
    { if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    auto seg = [&] (const juce::AudioBuffer<float>& b, double s0, double s1)
    { return juce::Decibels::gainToDecibels (b.getRMSLevel (0, (int) (s0 * SR), (int) ((s1 - s0) * SR)), -120.0f); };
    auto finiteAll = [&] (const juce::AudioBuffer<float>& b)
    { for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; };

    const auto base = run ([] (MkgeeProcessor&, int) {});
    // the guitar part's last strum lands ~8.0 s; the dry tail is gone by ~9.5 s
    for (float gate : { 0.0f, 0.5f, 1.0f })
    {
        const auto xr = run ([&] (MkgeeProcessor& p, int pos) { if (pos == 0) { setP (p, "xOn", 1.0f); setP (p, "xGate", gate); } });
        std::printf ("X-VERB gate %3.0f%%  rms off %.1f / on %.1f dB | tail 9.6-10.6s off %.1f / on %.1f dB | centroid off %.0f / on %.0f Hz | peak %.1f dB  %s\n",
                     gate * 100.0f, seg (base, 0, 9), seg (xr, 0, 9), seg (base, 9.6, 10.6), seg (xr, 9.6, 10.6),
                     centroid (base), centroid (xr), juce::Decibels::gainToDecibels (xr.getMagnitude (0, total)), finiteAll (xr) ? "ok" : "NaN!!");
        writeWav (outDir.getChildFile ("X gate " + juce::String ((int) (gate * 100)) + ".wav"), xr);
        ok = ok && finiteAll (xr) && xr.getMagnitude (0, total) < 1.5f;
    }

    // ---- X-VERB engine on its own: gate must open ONCE per pick, never flicker as a note fades.
    // Three single plucks at a realistic DI level, each left to decay for 3 s.
    {
        std::vector<float> notes ((size_t) (SR * 10.0), 0.0f);
        juce::Random r (7);
        for (int k = 0; k < 3; ++k) pluck (notes, (int) (SR * (0.2 + 3.2 * k)), 196.0f * (1.0f + 0.25f * (float) k), 0.12f, r);
        for (float gate : { 0.35f, 1.0f })
        {
            XVerbEngine e; e.prepare (SR);
            for (auto x : notes) e.process (x, true, 0.6f, 0.65f, 0.65f, gate);
            std::printf ("X-VERB gate %3.0f%%: gate openings for 3 single plucks = %d (want 3)\n", gate * 100.0f, e.gateOpenings);
            ok = ok && e.gateOpenings == 3;
        }
        { double a = 0; for (auto x : notes) a += x * x; std::printf ("X-VERB test notes: dry rms %.1f dB\n", 10.0 * std::log10 (a / (double) notes.size())); }
        // dirt should change character, not blow the level up: compare wet RMS at dirt 0 / 0.5 / 1
        for (float dirt : { 0.0f, 0.5f, 1.0f })
        {
            XVerbEngine e; e.prepare (SR);
            double acc = 0; float pk = 0;
            for (auto x : notes) { const float y = e.process (x, true, 0.6f, 0.65f, dirt, 0.0f); acc += y * y; pk = juce::jmax (pk, std::abs (y)); }
            std::printf ("X-VERB dirt %3.0f%%: wet rms %.1f dB, peak %.1f dB\n", dirt * 100.0f,
                         10.0 * std::log10 (acc / (double) notes.size() + 1e-12), juce::Decibels::gainToDecibels (pk));
        }
    }

    // MOOD: ghosts during playing, and FREEZE keeps going after the guitar stops
    for (int variant = 0; variant < 3; ++variant)
    {
        const char* names[3] = { "default", "high chaos", "freeze only" };
        const auto mr = run ([&] (MkgeeProcessor& p, int pos)
        {
            if (pos == 0) { if (variant != 2) setP (p, "moodOn", 1.0f); if (variant == 1) setP (p, "moodChaos", 0.9f); }
            if (variant == 2 && pos == (int) (5.0 * SR) / 256 * 256) setP (p, "moodFreeze", 1.0f);
        });
        std::printf ("MOOD %-11s rms off %.1f / on %.1f dB | late 10-12s off %.1f / on %.1f dB | peak %.1f dB  %s\n", names[variant],
                     seg (base, 0, 9), seg (mr, 0, 9), seg (base, 10, 12), seg (mr, 10, 12),
                     juce::Decibels::gainToDecibels (mr.getMagnitude (0, total)), finiteAll (mr) ? "ok" : "NaN!!");
        writeWav (outDir.getChildFile (juce::String ("M") + juce::String (variant + 1) + " mood " + names[variant] + ".wav"), mr);
        ok = ok && finiteAll (mr) && mr.getMagnitude (0, total) < 1.5f;
    }

    // ---------------------------------------------------------------- MKG BOX: every style + every kit
    struct Head : juce::AudioPlayHead
    {
        double ppq = 0.0, bpm = 92.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (true); return p;
        }
    };
    auto runBox = [&] (int style, int kit, int section, juce::String fileName)
    {
        BoxProcessor box;
        Head head;
        box.setPlayHead (&head);
        box.setPlayConfigDetails (0, 2, SR, 256);
        auto setB = [&] (const char* id, float v) { if (auto* prm = box.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        setB ("style", (float) style); setB ("kit", (float) kit); setB ("section", (float) section);
        box.prepareToPlay (SR, 256);
        const double bars = 8.0, secs = bars * 4.0 * 60.0 / head.bpm;
        const int len = (int) (secs * SR);
        juce::AudioBuffer<float> out (2, len);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < len; pos += 256)
        {
            const int n = juce::jmin (256, len - pos);
            juce::AudioBuffer<float> blk (2, n);
            head.ppq = pos / SR * head.bpm / 60.0;
            box.processBlock (blk, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, blk, c, 0, n);
        }
        // how different are the 8 bars? compare per-16th energy fingerprints bar to bar
        const int barLen = len / 8, stepLen = barLen / 16;
        std::vector<std::vector<int>> prints;
        for (int b = 0; b < 8; ++b)
        {
            std::vector<int> fp;
            for (int s = 0; s < 16; ++s)
                fp.push_back ((int) std::round (juce::Decibels::gainToDecibels (out.getRMSLevel (0, b * barLen + s * stepLen, stepLen), -60.0f) / 6.0f));
            prints.push_back (fp);
        }
        int distinct = 0;
        for (int b = 0; b < 8; ++b)
        {
            bool seen = false;
            for (int a = 0; a < b; ++a) if (prints[(size_t) a] == prints[(size_t) b]) seen = true;
            if (! seen) ++distinct;
        }
        bool finite = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < len; ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        writeWav (outDir.getChildFile (fileName), out);
        std::printf ("BOX %-16s kit %d sec %d  peak %6.1f dB  rms %6.1f dB  distinct bars %d/8  %s\n",
                     box.apvts.getParameter ("style")->getCurrentValueAsText().toRawUTF8(), kit, section,
                     juce::Decibels::gainToDecibels (out.getMagnitude (0, len)),
                     juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, len)), distinct, finite ? "ok" : "NaN!!");
        ok = ok && finite && out.getMagnitude (0, len) < 1.5f && out.getRMSLevel (0, 0, len) > 0.001f;
    };
    std::printf ("\n");
    const int numStyles = (int) boxdetail::styles().size();
    for (int s = 0; s < numStyles; ++s)
        runBox (s, 0, 1, "B" + juce::String (s + 1).paddedLeft ('0', 2) + " " + boxdetail::styles()[(size_t) s].name + ".wav");
    for (int k = 1; k < boxdetail::numKits; ++k)
        runBox (0, k, 1, juce::String ("BK") + juce::String (k) + " Dream Police " + boxdetail::kits[k].name + ".wav");
    runBox (0, 0, 0, "BS0 Dream Police Sparse.wav");
    runBox (0, 0, 2, "BS2 Dream Police Chorus.wav");

    std::printf ("renders -> %s\n", outDir.getFullPathName().toRawUTF8());
    return ok ? 0 : 1;
   #endif
}
