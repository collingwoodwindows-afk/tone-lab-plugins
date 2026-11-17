// MKG MOOD — an always-listening micro-looper + wet channel, for comping over yourself.
//   LOOP side : captures what you just played (Length) and keeps it going while you play on top.
//               Env     = loop follows your playing (Modify > 50%) or ducks under it (Modify < 50%)
//               Tape    = speed / reverse / half-speed (Modify)
//               Stretch = time-stretched, same pitch, slowed down (Modify)
//   WET side  : Reverb / Delay / Slip (chopped, re-pitched repeats)
//   CLOCK     : drops the fidelity of everything Mood makes (sample-rate + bit crush), like running it slow.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "MkgUI.h"

namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    // interpolated read from a linear buffer that wraps at len
    inline float readWrap (const float* b, int len, double pos)
    {
        if (len <= 1) return 0.0f;
        pos = std::fmod (pos, (double) len);
        if (pos < 0) pos += len;
        const int i = (int) pos;
        const float t = (float) (pos - i);
        return b[i] + t * (b[(i + 1) % len] - b[i]);
    }
}

class MoodProcessor : public juce::AudioProcessor
{
public:
    MoodProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "MOOD", layout())
    {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using F = juce::AudioParameterFloat; using C = juce::AudioParameterChoice; using B = juce::AudioParameterBool;
        using R = juce::NormalisableRange<float>;
        auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
        p.push_back (std::make_unique<C> (juce::ParameterID { "wetMode", 1 }, "Wet Mode", juce::StringArray { "Reverb", "Delay", "Slip" }, 0));
        p.push_back (std::make_unique<F> (juce::ParameterID { "wetTime", 1 }, "Wet Time", R (0.f, 1.f), 0.45f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "wetMod", 1 }, "Wet Modify", R (0.f, 1.f), 0.4f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "wetLevel", 1 }, "Wet Level", R (0.f, 1.f), 0.15f, pct));
        p.push_back (std::make_unique<B> (juce::ParameterID { "loop", 1 }, "Loop", false));
        p.push_back (std::make_unique<C> (juce::ParameterID { "loopMode", 1 }, "Loop Mode", juce::StringArray { "Env", "Tape", "Stretch" }, 1));
        p.push_back (std::make_unique<F> (juce::ParameterID { "loopLen", 1 }, "Length", R (0.25f, 12.0f, 0.0f, 0.5f), 2.0f,
                                          juce::AudioParameterFloatAttributes().withLabel ("s")));
        p.push_back (std::make_unique<F> (juce::ParameterID { "loopMod", 1 }, "Loop Modify", R (0.f, 1.f), 0.75f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "loopLevel", 1 }, "Loop Level", R (0.f, 1.f), 0.7f, pct));
        p.push_back (std::make_unique<C> (juce::ParameterID { "route", 1 }, "Routing",
                                          juce::StringArray { "Parallel", "Wet > Loop", "Loop > Wet" }, 0));
        p.push_back (std::make_unique<F> (juce::ParameterID { "clock", 1 }, "Clock", R (0.f, 1.f), 0.2f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "dry", 1 }, "Dry", R (0.f, 1.f), 1.0f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "output", 1 }, "Output", R (-24.f, 12.f), 0.0f,
                                          juce::AudioParameterFloatAttributes().withLabel ("dB")));
        return { p.begin(), p.end() };
    }

    void prepareToPlay (double sampleRate, int block) override
    {
        sr = sampleRate;
        const int histLen = (int) (sr * 13.0);
        for (int c = 0; c < 2; ++c)
        {
            hist[c].assign ((size_t) histLen, 0.0f);
            loopBuf[c].assign ((size_t) histLen, 0.0f);
            slipBuf[c].assign ((size_t) (sr * 2.0), 0.0f);
            dly[c].assign ((size_t) (sr * 1.6), 0.0f);
            clockLP[c].reset();
        }
        histW = slipW = dlyW = 0;
        loopLen = 0; loopActive = false; loopGain = 0.0f;
        reverb.setSampleRate (sr); reverb.reset();
        work.setSize (2, block); wet.setSize (2, block); lp.setSize (2, block);
        env = 0.0f; holdCount = 0;
        lastClock = -1.0f;
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto in = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
        if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
        return in == juce::AudioChannelSet::mono() || in == o;
    }

    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    int choice (const char* id) const { return (int) p (id); }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        const int n = buf.getNumSamples();
        const int nch = juce::jmin (2, buf.getNumChannels());
        if (n == 0 || nch == 0) return;
        if (getTotalNumInputChannels() == 1 && nch == 2) buf.copyFrom (1, 0, buf, 0, 0, n);
        if (work.getNumSamples() < n) { work.setSize (2, n); wet.setSize (2, n); lp.setSize (2, n); }

        const int route = choice ("route");
        const bool wantLoop = p ("loop") > 0.5f;
        const float srf = (float) sr;

        // ---- capture: on the rising edge of LOOP, freeze the last Length seconds
        if (wantLoop && ! loopActive) startLoop();
        loopActive = wantLoop;

        // ---- LOOP side (needs to run before wet when routed Loop > Wet)
        for (int c = 0; c < nch; ++c) lp.clear (c, 0, n);
        renderLoop (buf, n, nch);

        // ---- WET side
        for (int c = 0; c < nch; ++c)
        {
            work.copyFrom (c, 0, buf, c, 0, n);
            if (route == 2) work.addFrom (c, 0, lp, c, 0, n);
        }
        renderWet (n, nch);

        // ---- record history (always listening)
        const int histLen = (int) hist[0].size();
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c)
            {
                const int src = juce::jmin (c, nch - 1);
                float x = buf.getSample (src, i);
                if (route == 1) x += wet.getSample (src, i) * p ("wetLevel");
                hist[c][(size_t) histW] = x;
            }
            if (++histW >= histLen) histW = 0;
        }

        // ---- CLOCK (fidelity) on everything Mood generates, then mix
        const float clock = p ("clock");
        if (std::abs (clock - lastClock) > 0.002f)
        {
            lastClock = clock;
            hold = 1.0f + clock * clock * 7.0f;                     // sample-and-hold factor 1..8
            bits = 16.0f - clock * 10.0f;                            // 16 .. 6 bits
            auto c = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, juce::jmin (srf * 0.45f, srf * 0.5f / hold * 0.9f));
            for (auto& f : clockLP) f.coefficients = c;
        }
        const float q = std::pow (2.0f, bits - 1.0f);
        const float dryL = p ("dry"), wetL = p ("wetLevel"), loopL = p ("loopLevel");
        const float og = juce::Decibels::decibelsToGain (p ("output"));
        for (int c = 0; c < nch; ++c)
        {
            for (int i = 0; i < n; ++i)
            {
                float gen = wet.getSample (c, i) * wetL + lp.getSample (c, i) * loopL;
                if (clock > 0.01f)
                {
                    if (++holdPhase[c] >= hold) { holdPhase[c] -= hold; held[c] = gen; }
                    gen = std::round (held[c] * q) / q;
                    gen = clockLP[c].processSample (gen);
                }
                buf.setSample (c, i, (buf.getSample (c, i) * dryL + gen) * og);
            }
        }
        for (int c = nch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    }

    juce::AudioProcessorEditor* createEditor() override
    {
        return new MkgPanelEditor (*this, apvts, "MKG MOOD", "loop what you just played, comp over it",
            { { { "LOOP", { { "loop", "LOOP" }, { "loopMode", "MODE" }, { "loopLen", "LENGTH" }, { "loopMod", "MODIFY" }, { "loopLevel", "LEVEL" } } } },
              { { "WET", { { "wetMode", "MODE" }, { "wetTime", "TIME" }, { "wetMod", "MODIFY" }, { "wetLevel", "LEVEL" } } },
                { "GLOBAL", { { "route", "ROUTING" }, { "clock", "CLOCK" }, { "dry", "DRY" }, { "output", "OUTPUT" } } } } });
    }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MKG MOOD"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& d) override
    { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
    void setStateInformation (const void* data, int size) override
    { if (auto x = getXmlFromBinary (data, size)) apvts.replaceState (juce::ValueTree::fromXml (*x)); }

    juce::AudioProcessorValueTreeState apvts;

private:
    void startLoop()
    {
        const int histLen = (int) hist[0].size();
        loopLen = juce::jlimit (64, histLen - 1, (int) (p ("loopLen") * sr));
        const int fade = juce::jmin (loopLen / 4, (int) (0.012 * sr));
        for (int c = 0; c < 2; ++c)
        {
            int r = histW - loopLen; if (r < 0) r += histLen;
            for (int i = 0; i < loopLen; ++i)
            {
                float g = 1.0f;
                if (i < fade) g = (float) i / (float) fade;
                else if (i > loopLen - fade) g = (float) (loopLen - i) / (float) fade;
                loopBuf[c][(size_t) i] = hist[c][(size_t) r] * g;
                if (++r >= histLen) r = 0;
            }
        }
        playPos = 0.0; grainPos = 0.0; grainAge = 0.0;
    }

    void renderLoop (const juce::AudioBuffer<float>& in, int n, int nch)
    {
        if (loopLen <= 0) return;
        const int mode = choice ("loopMode");
        const float mod = p ("loopMod");
        const float target = loopActive ? 1.0f : 0.0f;
        const float gStep = 1.0f / (0.04f * (float) sr);          // 40 ms fade in/out

        // Tape speed map: 0 = reverse, .25 = half reverse, .5 = half, .75 = normal, 1 = double
        double speed = 1.0;
        if (mode == 1)
        {
            const float pts[5] = { -1.0f, -0.5f, 0.5f, 1.0f, 2.0f };
            const float s = mod * 4.0f; const int k = juce::jmin (3, (int) s);
            speed = pts[k] + (pts[k + 1] - pts[k]) * (s - (float) k);
        }
        const double stretch = 1.0 / (1.0 + mod * 7.0);           // Stretch: 1x .. 1/8x
        const double grainLen = 0.09 * sr;
        const float att = std::exp (-1.0f / (0.005f * (float) sr));
        const float rel = std::exp (-1.0f / ((0.08f + mod * 0.5f) * (float) sr));

        for (int i = 0; i < n; ++i)
        {
            if (loopGain < target) loopGain = juce::jmin (target, loopGain + gStep);
            else if (loopGain > target) loopGain = juce::jmax (target, loopGain - gStep);
            if (loopGain <= 0.0f) { continue; }

            float s[2] = { 0.0f, 0.0f };
            if (mode == 2)
            {
                // two Hann grains, each reading at normal speed from a slowly creeping position
                for (int gidx = 0; gidx < 2; ++gidx)
                {
                    const double age = std::fmod (grainAge + gidx * grainLen * 0.5, grainLen);
                    if (age < 1.0) grainStart[gidx] = grainPos;   // new grain starts where the slow playhead is
                    const float w = 0.5f - 0.5f * std::cos (twoPi * (float) (age / grainLen));
                    for (int c = 0; c < 2; ++c)
                        s[c] += w * readWrap (loopBuf[c].data(), loopLen, grainStart[gidx] + age);
                }
                grainAge += 1.0; grainPos += stretch;
                if (grainPos >= loopLen) grainPos -= loopLen;
            }
            else
            {
                for (int c = 0; c < 2; ++c) s[c] = readWrap (loopBuf[c].data(), loopLen, playPos);
                playPos += (mode == 1 ? speed : 1.0);
                if (playPos >= loopLen) playPos -= loopLen;
                if (playPos < 0) playPos += loopLen;
            }

            float g = loopGain;
            if (mode == 0)
            {
                // Env: follow (or duck under) what you're playing right now
                float det = 0.0f;
                for (int c = 0; c < nch; ++c) det = juce::jmax (det, std::abs (in.getSample (c, i)));
                env = det > env ? att * env + (1.0f - att) * det : rel * env + (1.0f - rel) * det;
                const float e = juce::jlimit (0.0f, 1.0f, env * 6.0f);
                g *= mod >= 0.5f ? e : 1.0f - e * (0.5f - mod) * 2.0f;
            }
            for (int c = 0; c < nch; ++c) lp.setSample (c, i, s[c] * g);
        }
    }

    void renderWet (int n, int nch)
    {
        const int mode = choice ("wetMode");
        const float t = p ("wetTime"), m = p ("wetMod");
        for (int c = 0; c < nch; ++c) wet.copyFrom (c, 0, work, c, 0, n);
        for (int c = nch; c < 2; ++c) wet.copyFrom (c, 0, work, 0, 0, n);

        if (mode == 0)
        {
            juce::Reverb::Parameters rp;
            rp.roomSize = 0.4f + t * 0.58f;
            rp.damping = 0.2f + m * 0.7f;
            rp.wetLevel = 1.0f / 3.0f; rp.dryLevel = 0.0f; rp.width = 1.0f;
            reverb.setParameters (rp);
            reverb.processStereo (wet.getWritePointer (0), wet.getWritePointer (1), n);
        }
        else if (mode == 1)
        {
            const int dl = (int) dly[0].size();
            const float dt = (0.03f + t * t * 1.45f) * (float) sr;
            const float fb = m * 0.92f;
            for (int i = 0; i < n; ++i)
                for (int c = 0; c < 2; ++c)
                {
                    const float d = dt * (c == 0 ? 1.0f : 0.75f);   // a little spread between sides
                    double rpos = (double) dlyW - d; if (rpos < 0) rpos += dl;
                    const float r = readWrap (dly[c].data(), dl, rpos);
                    dly[c][(size_t) dlyW] = wet.getSample (c, i) + std::tanh (r * fb);
                    wet.setSample (c, i, r);
                    if (c == 1 && ++dlyW >= dl) dlyW = 0;
                }
        }
        else
        {
            // Slip: chops recent audio into slices and replays them at 1x / 0.5x / 2x / reverse
            const int sl = (int) slipBuf[0].size();
            const int slice = juce::jmax (64, (int) ((0.06f + t * 0.74f) * (float) sr));
            const int fade = juce::jmin (slice / 4, (int) (0.006 * sr));
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < 2; ++c) slipBuf[c][(size_t) slipW] = wet.getSample (c, i);
                if (slipAge <= 0)
                {
                    slipAge = slice;
                    const float r = rnd.nextFloat();
                    slipSpeed = r < 1.0f - m ? 1.0 : (r < 1.0f - m * 0.6f ? 0.5 : (r < 1.0f - m * 0.3f ? -1.0 : 2.0));
                    const double span = slice * std::abs (slipSpeed) + 2.0;
                    slipPos = slipW - (slipSpeed > 0 ? span : 2.0);
                }
                const int age = slice - slipAge;
                float g = 1.0f;
                if (age < fade) g = (float) age / (float) fade;
                else if (slipAge < fade) g = (float) slipAge / (float) fade;
                for (int c = 0; c < 2; ++c) wet.setSample (c, i, readWrap (slipBuf[c].data(), sl, slipPos) * g);
                slipPos += slipSpeed;
                --slipAge;
                if (++slipW >= sl) slipW = 0;
            }
        }
    }

    double sr = 48000.0;
    std::vector<float> hist[2], loopBuf[2], slipBuf[2], dly[2];
    int histW = 0, slipW = 0, dlyW = 0;
    int loopLen = 0;
    bool loopActive = false;
    float loopGain = 0.0f;
    double playPos = 0.0, grainPos = 0.0, grainAge = 0.0;
    double grainStart[2] = { 0.0, 0.0 };
    float env = 0.0f;
    int holdCount = 0;
    int slipAge = 0;
    double slipPos = 0.0, slipSpeed = 1.0;
    float hold = 1.0f, bits = 16.0f, lastClock = -1.0f;
    float holdPhase[2] = { 0, 0 }, held[2] = { 0, 0 };
    juce::dsp::IIR::Filter<float> clockLP[2];
    juce::Reverb reverb;
    juce::Random rnd;
    juce::AudioBuffer<float> work, wet, lp;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MoodProcessor(); }
