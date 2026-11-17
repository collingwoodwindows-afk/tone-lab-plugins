// MKG BOX — a drum machine that plays itself. No sequencing: pick a Style + Kit, it follows Ableton's tempo
// and transport. Every style is built from several kick / backbeat / hat variants that swap bar-to-bar,
// shaped by Section (Sparse / Verse / Chorus), Variation, Mutate and automatic Fills.
//
// Sound: modelled on how mid-80s digital boxes (707 / Linn era) worked — each drum is a short sample
// crushed to 8-bit (cymbals 6-bit) at a low sample rate, with the analog VCA envelope applied AFTER the
// converter, so the hit is gritty but the tail decays smoothly.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "MkgUI.h"

namespace boxdetail
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    enum V { Kick, Snare, Rim, Clap, CHat, OHat, Crash, TomL, TomM, TomH, Cowbell, Tamb, Shaker, NumV };
    enum Back { BSnare, BClap, BRim, BSnareClap };

    // 16-step lanes (one bar). x = hit, o = medium, g = ghost, . = rest; tom lanes use h / m / l
    struct Style
    {
        const char* name;
        std::vector<const char*> kick, back, hats;
        int backVoice;
        const char* oh;                 // open hat (Chorus section)
        const char* perc; int percVoice;
        const char* toms;
        float swing;
    };

    inline const std::vector<Style>& styles()
    {
        static const std::vector<Style> s = {
            { "Dream Police",
              { "x.......x.x.....", "x.......x...x...", "x..x....x.x....." },
              { "....x.......x...", "....x.......x..g" },
              { "x.x.x.x.x.x.x.x.", "x.o.x.o.x.o.x.o.", "xoxoxoxoxoxoxoxo" }, BSnareClap,
              "..............o.", "....o.......o...", Tamb, "", 0.0f },
            { "Slow Jam 707",
              { "x.........x.....", "x......x..x.....", "x.........x..x.." },
              { "....x.......x...", "....x.......x..g" },
              { "x...x...x...x...", "x.o.x.o.x.o.x.o." }, BRim,
              "......o.......o.", "......o.......o.", Cowbell, "", 0.06f },
            { "Half-Time Haze",
              { "x.....x...x.....", "x.........x..x..", "x.....x.....x..." },
              { "........x.......", "........x.....g." },
              { "x.o.x.o.x.o.x.o.", "x...x...x...x...", "xoxoxoxoxoxoxoxo" }, BSnare,
              "..............o.", "..o...o...o...o.", Shaker, "", 0.05f },
            { "Motorik",
              { "x...x...x...x...", "x...x...x..xx..." },
              { "....x.......x...", "....x.......x.g." },
              { "xoxoxoxoxoxoxoxo", "x.x.x.x.x.x.x.x." }, BSnare,
              "..x...x...x...x.", "x...x...x...x...", Tamb, "", 0.0f },
            { "Rim Ballad",
              { "x.......x.....x.", "x.....x.x.......", "x.......x......." },
              { "....x.......x...", "....x.......x..o" },
              { "x.o.x.o.x.o.x.o.", "x...x...x...x..." }, BRim,
              "..............o.", "....o.......o...", Shaker, "", 0.08f },
            { "Shuffle",
              { "x.....x.x.......", "x.....x...x.....", "x.....x.x.....x." },
              { "....x.......x...", "....x..g....x..." },
              { "x.ox.ox.ox.ox.ox", "x..x..x..x..x..x" }, BSnare,
              "...o.......o....", "", Tamb, "", 0.33f },
            { "Broken",
              { "x..x......x.x...", "x.....x..x...x..", "x..x..x...x....." },
              { "....x.......x..o", "....x..g....x...", "....x.g.....x.g." },
              { "x.x.xx.x.x.x.xx.", "x.x.x.x.x.x.x.x." }, BSnare,
              "...........o....", "", Shaker, "", 0.12f },
            { "Four Floor",
              { "x...x...x...x...", "x...x...x...x..x" },
              { "....x.......x...", "....x.......x..x" },
              { "x.o.x.o.x.o.x.o.", "xoxoxoxoxoxoxoxo" }, BClap,
              "..x...x...x...x.", "....x.......x...", Tamb, "", 0.0f },
            { "New Jack",
              { "x..x..x...x..x..", "x.....x..x..x...", "x..x......x..x.." },
              { "....x.......x...", "....x.......x..g" },
              { "x.xxx.xxx.xxx.xx", "x.x.x.x.x.x.x.x." }, BSnareClap,
              "..............o.", "", Tamb, "", 0.25f },
            { "Cowbell Funk",
              { "x..x....x.x..x..", "x..x....x...x..." },
              { "....x.......x...", "....x..g....x..g" },
              { "xoxoxoxoxoxoxoxo", "x.x.x.x.x.x.x.x." }, BSnare,
              "..............o.", "x..x..x...x..x..", Cowbell, "", 0.1f },
            { "Bossa Box",
              { "x..x..x.x..x..x.", "x..x....x..x...." },
              { "..x..x....x..x..", "..x..x...x..x..." },
              { "x.x.x.x.x.x.x.x.", "xoxoxoxoxoxoxoxo" }, BRim,
              "", "o.o.o.o.o.o.o.o.", Shaker, "", 0.0f },
            { "Sparse Pulse",
              { "x...............", "x.......x.......", "x.........x....." },
              { "........x.......", "........x......g" },
              { "x...x...x...x...", "x.......x......." }, BRim,
              "", "", Shaker, "", 0.0f },
            { "Big Snare 84",
              { "x.......x.x.....", "x.......x.......", "x.x.....x.x....." },
              { "....x.......x...", "....x.......x..x" },
              { "x.x.x.x.x.x.x.x.", "x...x...x...x..." }, BSnare,
              "..............o.", "", Tamb, "", 0.0f },
            { "Tom Groove",
              { "x.....x.........", "x.....x...x....." },
              { "....x.......x...", "....x.........x." },
              { "x.x.x.x.x.x.x.x.", "x...x...x...x..." }, BRim,
              "", "", Shaker, "..h...m.l...m.l.", 0.06f },
        };
        return s;
    }

    inline float laneVel (const char* lane, int s)
    {
        if (lane == nullptr || lane[0] == 0) return 0.0f;
        const int len = (int) std::strlen (lane);
        switch (lane[s % len])
        {
            case 'x': return 1.0f;
            case 'o': return 0.55f;
            case 'g': return 0.28f;
            case 'h': case 'm': case 'l': return 0.9f;
            default: return 0.0f;
        }
    }

    inline float hashRand (int a, int b, int c)
    {
        uint32_t h = (uint32_t) a * 73856093u ^ (uint32_t) b * 19349663u ^ (uint32_t) c * 83492791u;
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        return (float) (h & 0xffffff) / (float) 0xffffff;
    }

    struct Kit
    {
        const char* name;
        float kickF, kickSweep, kickSweepT, kickDec;
        float snT1, snT2, snToneDec, snNoiseDec, snBright;
        float hatBase, chDec, ohDec;
        float drumBits, cymBits, rateHz;
        float clapDec, tomBase;
        float gateBoost;
    };
    //                    name             kickF kSweep kSwT   kDec  snT1   snT2   tnDec nzDec bright hat    chDec  ohDec bits cbits rate      clap  tom    gate
    inline const Kit kits[] = {
        { "707",            52.f, 95.f, .018f, .22f, 190.f, 340.f, .05f, .15f, .80f, 330.f, .035f, .30f, 8.f, 6.f, 25000.f, .14f, 105.f, 0.f },
        { "Linn",           47.f, 70.f, .028f, .34f, 175.f, 290.f, .08f, .22f, .60f, 300.f, .045f, .38f, 8.f, 8.f, 28000.f, .18f,  95.f, 0.f },
        { "Home Keyboard",  68.f, 60.f, .010f, .12f, 260.f, 470.f, .03f, .08f, .95f, 420.f, .020f, .15f, 6.f, 4.f, 16000.f, .09f, 140.f, 0.f },
        { "Big 80s",        49.f, 85.f, .022f, .30f, 180.f, 310.f, .07f, .26f, .70f, 320.f, .040f, .35f, 8.f, 6.f, 28000.f, .20f, 100.f, .45f },
    };
    constexpr int numKits = (int) (sizeof (kits) / sizeof (kits[0]));

    struct Drum
    {
        bool active = false;
        float t = 0, vel = 0, ph = 0, ph2 = 0, pitch = 1.0f;
        float hp = 0, hpPrev = 0, bp1 = 0, bp2 = 0;
        float mph[6] = {};
        float holdPh = 0, held = 0;
    };
}

class BoxProcessor : public juce::AudioProcessor
{
public:
    BoxProcessor()
        : AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "BOX", layout())
    {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using namespace boxdetail;
        using F = juce::AudioParameterFloat; using C = juce::AudioParameterChoice; using B = juce::AudioParameterBool;
        using R = juce::NormalisableRange<float>;
        auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });
        auto unit = [] (const char* u, int dec) { return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [u, dec] (float v, int) { return juce::String (v, dec) + " " + u; }); };
        juce::StringArray names, kitNames;
        for (auto& s : styles()) names.add (s.name);
        for (auto& k : kits) kitNames.add (k.name);
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
        p.push_back (std::make_unique<C> (juce::ParameterID { "style", 2 }, "Style", names, 0));
        p.push_back (std::make_unique<C> (juce::ParameterID { "kit", 2 }, "Kit", kitNames, 0));
        p.push_back (std::make_unique<C> (juce::ParameterID { "pattern", 2 }, "Pattern", juce::StringArray { "Auto", "A", "B", "C" }, 0));
        p.push_back (std::make_unique<C> (juce::ParameterID { "section", 2 }, "Section", juce::StringArray { "Sparse", "Verse", "Chorus" }, 1));
        p.push_back (std::make_unique<F> (juce::ParameterID { "variation", 2 }, "Variation", R (0.f, 1.f), 0.35f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "mutate", 2 }, "Mutate", R (0.f, 1.f), 0.2f, pct));
        p.push_back (std::make_unique<C> (juce::ParameterID { "fills", 2 }, "Fills", juce::StringArray { "Off", "Every 4", "Every 8", "Every 16" }, 1));
        p.push_back (std::make_unique<F> (juce::ParameterID { "swing", 2 }, "Swing", R (0.f, 0.6f), 0.0f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "humanize", 2 }, "Humanize", R (0.f, 1.f), 0.2f, pct));
        p.push_back (std::make_unique<B> (juce::ParameterID { "halfTime", 2 }, "Half Time", false));
        p.push_back (std::make_unique<B> (juce::ParameterID { "freeRun", 2 }, "Free Run", false));
        p.push_back (std::make_unique<F> (juce::ParameterID { "tune", 2 }, "Tune", R (-12.f, 12.f), 0.0f, unit ("st", 1)));
        p.push_back (std::make_unique<F> (juce::ParameterID { "decay", 2 }, "Decay", R (0.f, 1.f), 0.5f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "crunch", 2 }, "Crunch", R (0.f, 1.f), 0.35f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "squash", 2 }, "Squash", R (0.f, 1.f), 0.4f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "gateVerb", 2 }, "Gate Verb", R (0.f, 1.f), 0.3f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "lvlKick", 2 }, "Kick", R (0.f, 1.f), 0.8f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "lvlSnare", 2 }, "Snare", R (0.f, 1.f), 0.7f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "lvlHats", 2 }, "Hats", R (0.f, 1.f), 0.45f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "lvlPerc", 2 }, "Perc", R (0.f, 1.f), 0.5f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "output", 2 }, "Output", R (-24.f, 12.f), -3.0f, unit ("dB", 1)));
        return { p.begin(), p.end() };
    }

    void prepareToPlay (double sampleRate, int block) override
    {
        sr = (float) sampleRate;
        for (auto& d : drums) d = boxdetail::Drum();
        verb.setSampleRate (sampleRate); verb.reset();
        send.setSize (2, block);
        gateTrig.assign ((size_t) juce::jmax (4096, block), 0);
        events.reserve (512);
        gateGain = 0.0f; gateHold = 0; compEnv = 0.0f;
        freePpq = 0.0;
        crushPhase = 0; crushHeld[0] = crushHeld[1] = 0;
        auto lp = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 11000.0f);
        for (auto& f : tapeLP) { f.coefficients = lp; f.reset(); }
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto o = l.getMainOutputChannelSet();
        return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
    }

    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        using namespace boxdetail;
        juce::ScopedNoDenormals nd;
        const int n = buf.getNumSamples();
        const int nch = juce::jmin (2, buf.getNumChannels());
        buf.clear();
        if (n == 0 || nch == 0) return;
        if (send.getNumSamples() < n) send.setSize (2, n);
        if ((int) gateTrig.size() < n) gateTrig.resize ((size_t) n, 0);
        send.clear();

        double bpm = 100.0, ppq = 0.0;
        bool playing = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (auto q = pos->getPpqPosition()) ppq = *q;
                playing = pos->getIsPlaying();
            }
        const bool free = p ("freeRun") > 0.5f;
        if (! playing && free) { ppq = freePpq; playing = true; }
        const double ppqPerSample = bpm / 60.0 / sr;
        if (free) freePpq = ppq + ppqPerSample * n;

        kit = &kits[juce::jlimit (0, numKits - 1, (int) p ("kit"))];
        if (playing) scheduleSteps (ppq, ppqPerSample, n);

        const float tune = std::pow (2.0f, p ("tune") / 12.0f);
        const float decayMul = 0.5f + p ("decay") * 1.5f;
        const float lv[4] = { p ("lvlKick"), p ("lvlSnare"), p ("lvlHats"), p ("lvlPerc") };
        size_t ev = 0;
        for (int i = 0; i < n; ++i)
        {
            while (ev < events.size() && events[ev].offset <= i) { trigger (events[ev].voice, events[ev].vel); ++ev; }
            float l = 0, r = 0, s = 0;
            for (int v = 0; v < NumV; ++v)
            {
                auto& d = drums[v];
                if (! d.active) continue;
                const float y = render (v, d, tune, decayMul);
                const int grp = v == Kick ? 0 : (v == Snare || v == Rim || v == Clap) ? 1 : (v == CHat || v == OHat || v == Crash) ? 2 : 3;
                const float out = y * lv[grp];
                float pan = 0.0f;
                switch (v) { case CHat: case OHat: pan = 0.3f; break; case Crash: pan = -0.2f; break; case Tamb: pan = -0.4f; break;
                             case Shaker: pan = 0.45f; break; case Cowbell: pan = -0.3f; break;
                             case TomH: pan = 0.3f; break; case TomL: pan = -0.3f; break; default: break; }
                l += out * (1.0f - juce::jmax (0.0f, pan));
                r += out * (1.0f + juce::jmin (0.0f, pan));
                if (v == Snare || v == Clap || v == Rim || (v >= TomL && v <= TomH)) s += out;
            }
            buf.setSample (0, i, l);
            if (nch > 1) buf.setSample (1, i, r);
            send.setSample (0, i, s); send.setSample (1, i, s);
        }
        events.clear();

        // ---- gated reverb on snare / clap / rim / toms
        const float gv = juce::jlimit (0.0f, 1.0f, p ("gateVerb") + kit->gateBoost);
        if (gv > 0.001f)
        {
            juce::Reverb::Parameters rp;
            rp.roomSize = 0.92f; rp.damping = 0.3f; rp.wetLevel = 1.0f / 3.0f; rp.dryLevel = 0.0f; rp.width = 1.0f;
            verb.setParameters (rp);
            verb.processStereo (send.getWritePointer (0), send.getWritePointer (1), n);
            const int holdLen = (int) (0.23f * sr);
            const float close = 1.0f / (0.018f * sr), open = 1.0f / (0.002f * sr);
            for (int i = 0; i < n; ++i)
            {
                if (gateTrig[(size_t) i]) gateHold = holdLen;
                if (gateHold > 0) { --gateHold; gateGain = juce::jmin (1.0f, gateGain + open); }
                else gateGain = juce::jmax (0.0f, gateGain - close);
                for (int c = 0; c < nch; ++c) buf.addSample (c, i, send.getSample (c, i) * gateGain * gv * 1.5f);
            }
        }
        std::fill (gateTrig.begin(), gateTrig.begin() + n, (char) 0);

        // ---- squash (80s bus compression, pumps), crunch, cassette, output
        const float sq = p ("squash");
        const float thr = -6.0f - sq * 22.0f, makeup = sq * 9.0f;
        const float atk = std::exp (-1.0f / (0.001f * sr)), rel = std::exp (-1.0f / (0.09f * sr));
        const float cr = p ("crunch");
        const float hold = 1.0f + cr * cr * 3.0f;
        const float q = std::pow (2.0f, 12.0f - cr * 6.0f);
        const float drive = 1.0f + cr * 2.5f;
        const float og = juce::Decibels::decibelsToGain (p ("output"));
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float det = 0.0f;
            for (int c = 0; c < nch; ++c) det = juce::jmax (det, std::abs (buf.getSample (c, i)));
            compEnv = det > compEnv ? atk * compEnv + (1 - atk) * det : rel * compEnv + (1 - rel) * det;
            const float over = juce::Decibels::gainToDecibels (compEnv + 1e-9f) - thr;
            const float g = sq > 0.001f ? juce::Decibels::decibelsToGain (makeup - (over > 0 ? over * 0.75f : 0.0f)) : 1.0f;

            crushPhase += 1.0f;
            const bool take = crushPhase >= hold;
            if (take) crushPhase -= hold;
            for (int c = 0; c < nch; ++c)
            {
                float x = buf.getSample (c, i) * g;
                if (cr > 0.01f)
                {
                    if (take) crushHeld[c] = x;
                    x = std::round (crushHeld[c] * q) / q;
                }
                x = tapeLP[c].processSample (std::tanh (x * drive) / std::sqrt (drive)) * og;
                buf.setSample (c, i, x);
                pk = juce::jmax (pk, std::abs (x));
            }
        }
        peak = juce::jmax (pk, peak * 0.9f);
    }

    juce::AudioProcessorEditor* createEditor() override
    {
        return new MkgPanelEditor (*this, apvts, "MKG BOX", "pick a style, it plays along with Ableton",
            { { { "GROOVE", { { "style", "STYLE" }, { "pattern", "PATTERN" }, { "section", "SECTION" }, { "variation", "VARIATION" },
                              { "mutate", "MUTATE" }, { "fills", "FILLS" } } },
                { "FEEL", { { "swing", "SWING" }, { "humanize", "HUMANIZE" }, { "halfTime", "HALF TIME" }, { "freeRun", "FREE RUN" } } } },
              { { "KIT", { { "kit", "KIT" }, { "tune", "TUNE" }, { "decay", "DECAY" }, { "crunch", "CRUNCH" }, { "squash", "SQUASH" }, { "gateVerb", "GATE VERB" } } },
                { "MIX", { { "lvlKick", "KICK" }, { "lvlSnare", "SNARE" }, { "lvlHats", "HATS" }, { "lvlPerc", "PERC" }, { "output", "OUTPUT" } } } } },
            [this] { return peak; });
    }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MKG BOX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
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
    struct Event { int offset; int voice; float vel; };

    int pickVariant (int lane, int bar, int nvar) const
    {
        if (nvar <= 1) return 0;
        const int pat = (int) p ("pattern");
        if (pat > 0) return juce::jmin (pat - 1, nvar - 1);
        // Auto: 4-bar phrase A A A B, plus a Variation chance of any variant on any bar
        int v = (bar % 4 == 3) ? 1 : 0;
        if (boxdetail::hashRand (bar, lane, 7) < p ("variation")) v = (int) (boxdetail::hashRand (bar, lane, 9) * (float) nvar) % nvar;
        return juce::jmin (v, nvar - 1);
    }

    void add (double t, double ppq0, double ppq1, double ppqPerSample, int n, int v, float vel)
    {
        using namespace boxdetail;
        if (t < ppq0 || t >= ppq1 || vel <= 0.0f) return;
        const int off = juce::jlimit (0, n - 1, (int) ((t - ppq0) / ppqPerSample));
        events.push_back ({ off, v, juce::jlimit (0.0f, 1.0f, vel) });
        if (v == Snare || v == Clap || v == Rim || (v >= TomL && v <= TomH)) gateTrig[(size_t) off] = 1;
    }

    void scheduleSteps (double ppq0, double ppqPerSample, int n)
    {
        using namespace boxdetail;
        const bool half = p ("halfTime") > 0.5f;
        const double stepLen = half ? 0.5 : 0.25;
        const double ppq1 = ppq0 + ppqPerSample * n;
        const auto& all = styles();
        const auto& st = all[(size_t) juce::jlimit (0, (int) all.size() - 1, (int) p ("style"))];
        const float swing = juce::jmax (st.swing, p ("swing"));
        const float mut = p ("mutate"), hum = p ("humanize");
        const int section = (int) p ("section");
        const int fillsSel = (int) p ("fills");
        const int fillEvery = fillsSel == 1 ? 4 : fillsSel == 2 ? 8 : fillsSel == 3 ? 16 : 0;

        const long long k0 = juce::jmax (0LL, (long long) std::floor (ppq0 / stepLen) - 1);
        const long long k1 = (long long) std::ceil (ppq1 / stepLen) + 1;
        for (long long k = k0; k <= k1; ++k)
        {
            const int bar = (int) (k / 16), s = (int) (k % 16);
            double t = (double) k * stepLen;
            if ((s % 2) == 1) t += swing * stepLen * 0.5;
            auto at = [&] (int v)
            {
                const float jitterMs = (hashRand (bar, s, 100 + v) - 0.5f) * hum * 12.0f;
                return t + jitterMs * 0.001 * (ppqPerSample * sr);
            };
            auto vh = [&] (int v, float vel) { return vel * (1.0f - hum * 0.25f * hashRand (bar, s, 200 + v)); };
            auto hit = [&] (int v, float vel) { add (at (v), ppq0, ppq1, ppqPerSample, n, v, vh (v, vel)); };

            const bool fillBar = fillEvery > 0 && (bar % fillEvery) == fillEvery - 1;
            const int fillType = (int) (hashRand (bar, 0, 55) * 4.0f) % 4;
            const bool inFill = fillBar && s >= (fillType == 3 ? 12 : 8);

            // crash on the downbeat after a fill, and on phrase starts in the Chorus section
            if (s == 0 && ((fillEvery > 0 && bar > 0 && bar % fillEvery == 0) || (section == 2 && bar % 8 == 0)))
                hit (Crash, 0.8f);

            if (inFill)
            {
                switch (fillType)
                {
                    case 0: // tom run down into the next bar
                    {
                        const int tv = s < 10 ? TomH : s < 13 ? TomM : TomL;
                        if (s % 2 == 0 || s >= 12) hit (tv, 0.85f);
                        if (s == 8) hit (Kick, 1.0f);
                        break;
                    }
                    case 1: hit (Snare, 0.3f + 0.09f * (float) (s - 8)); break;   // snare roll, crescendo
                    case 2: hit ((s % 2 == 0) ? Kick : Snare, 0.9f); break;        // kick / snare stutter
                    default: break;                                                // drop-out before the downbeat
                }
                continue;
            }

            const int kv = pickVariant (1, bar, (int) st.kick.size());
            const int bv = pickVariant (2, bar, (int) st.back.size());
            const int hv = section == 2 ? (int) st.hats.size() - 1 : pickVariant (3, bar, (int) st.hats.size());

            float kick = laneVel (st.kick[(size_t) kv], s);
            float back = laneVel (st.back[(size_t) bv], s);
            float hat  = laneVel (st.hats[(size_t) hv], s);
            float oh   = section == 2 ? laneVel (st.oh, s) : 0.0f;
            float perc = laneVel (st.perc, s);
            const char tomc = (st.toms != nullptr && st.toms[0] != 0) ? st.toms[s % (int) std::strlen (st.toms)] : '.';

            if (section == 0)   // Sparse: strong-beat kicks, rim backbeat, quarter hats, no extras
            {
                if (s % 8 != 0 && kick < 1.0f) kick = 0.0f;
                if ((s % 4) != 0) hat = 0.0f;
                perc = 0.0f;
            }
            else if (section == 1 && hashRand (bar, s, 77) >= 0.6f) perc = 0.0f;

            // mutate: ghost snares, pushed kicks, dropped / accented hats
            if (back == 0.0f && (s % 2) == 1 && hashRand (bar, s, 21) < mut * 0.22f) back = 0.25f;
            if (kick == 0.0f && (s % 4) == 2 && hashRand (bar, s, 31) < mut * 0.15f) kick = 0.6f;
            if (hat > 0.0f && hashRand (bar, s, 12) < mut * 0.12f) hat = 0.0f;
            if (hat > 0.0f && (s % 4) == 2 && hashRand (bar, s, 13) < mut * 0.3f) hat = juce::jmin (1.0f, hat + 0.35f);

            hit (Kick, kick);
            if (back > 0.0f)
            {
                const int bvc = section == 0 ? BRim : st.backVoice;
                if (bvc == BSnare || bvc == BSnareClap) hit (Snare, back);
                if (bvc == BClap || (bvc == BSnareClap && back > 0.5f)) hit (Clap, back * 0.9f);
                if (bvc == BRim) hit (Rim, back);
            }
            hit (CHat, hat);
            hit (OHat, oh);
            hit (st.percVoice, perc);
            if (section != 0 && (tomc == 'h' || tomc == 'm' || tomc == 'l'))
                hit (tomc == 'h' ? TomH : tomc == 'm' ? TomM : TomL, 0.8f);
        }
        std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.offset < b.offset; });
    }

    void trigger (int v, float vel)
    {
        auto& d = drums[v];
        d.active = true; d.t = 0; d.vel = vel; d.ph = d.ph2 = 0; d.holdPh = 1e9f;
        if (v == boxdetail::CHat) drums[boxdetail::OHat].active = false;   // closed hat chokes open hat
    }

    float noise() { return rng.nextFloat() * 2.0f - 1.0f; }

    // crush a raw sample value like an 8-bit / 6-bit converter running at the kit's sample rate
    float convert (boxdetail::Drum& d, float raw, float bits)
    {
        const float holdN = juce::jmax (1.0f, sr / kit->rateHz);
        d.holdPh += 1.0f;
        if (d.holdPh >= holdN) { d.holdPh = std::fmod (d.holdPh, holdN); d.held = raw; }
        const float qn = std::pow (2.0f, bits - 1.0f);
        return std::round (juce::jlimit (-1.0f, 1.0f, d.held) * qn) / qn;
    }

    float render (int v, boxdetail::Drum& d, float tune, float decayMul)
    {
        using namespace boxdetail;
        const auto& K = *kit;
        const float t = d.t;
        d.t += 1.0f / sr;
        float raw = 0.0f, vca = 1.0f, bits = K.drumBits;
        auto vcaExp = [&] (float tau) { return std::exp (-t / (tau * decayMul)); };

        switch (v)
        {
            case Kick:
            {
                const float f = (K.kickF + K.kickSweep * std::exp (-t / K.kickSweepT)) * tune;
                d.ph += twoPi * f / sr; if (d.ph > twoPi) d.ph -= twoPi;
                raw = std::tanh (std::sin (d.ph) * 1.6f) + (t < 0.003f ? noise() * 0.5f * (1.0f - t / 0.003f) : 0.0f);
                vca = vcaExp (K.kickDec);
                break;
            }
            case Snare:
            {
                d.ph  += twoPi * K.snT1 * tune / sr; d.ph2 += twoPi * K.snT2 * tune / sr;
                const float tone = (std::sin (d.ph) * 0.6f + std::sin (d.ph2) * 0.4f) * std::exp (-t / K.snToneDec);
                const float nz = noise();
                d.hp = K.snBright * (d.hp + nz - d.hpPrev); d.hpPrev = nz;
                raw = tone * 0.7f + d.hp * 0.9f;
                vca = vcaExp (K.snNoiseDec);
                break;
            }
            case Rim:
            {
                d.ph += twoPi * 1700.0f * tune / sr; d.ph2 += twoPi * 480.0f * tune / sr;
                raw = std::sin (d.ph) * 0.6f + std::sin (d.ph2) * 0.6f;
                vca = std::exp (-t / 0.011f);
                break;
            }
            case Clap:
            {
                const float nz = noise();
                d.bp1 += 0.25f * (nz - d.bp1); d.bp2 += 0.25f * (d.bp1 - d.bp2);
                raw = (d.bp1 - d.bp2) * 2.2f;
                vca = t < 0.03f ? std::exp (-std::fmod (t, 0.01f) / 0.0025f) : std::exp (-(t - 0.03f) / (K.clapDec * decayMul));
                break;
            }
            case CHat: case OHat: case Crash:
            {
                static const float ratios[6] = { 1.0f, 1.304f, 1.466f, 1.787f, 1.932f, 2.536f };
                const float base = K.hatBase * (v == Crash ? 0.8f : 1.0f);
                float m = 0.0f;
                for (int k = 0; k < 6; ++k)
                {
                    d.mph[k] += base * ratios[k] * tune / sr; if (d.mph[k] >= 1.0f) d.mph[k] -= 1.0f;
                    m += d.mph[k] < 0.5f ? 1.0f : -1.0f;
                }
                const float src = m * 0.14f + noise() * (v == Crash ? 0.6f : 0.4f);
                d.hp = 0.55f * (d.hp + src - d.hpPrev); d.hpPrev = src;
                raw = d.hp * 1.6f;
                bits = K.cymBits;
                vca = std::exp (-t / ((v == CHat ? K.chDec : v == OHat ? K.ohDec : 0.9f) * decayMul));
                break;
            }
            case TomL: case TomM: case TomH:
            {
                const float mul = v == TomL ? 0.75f : v == TomM ? 1.0f : 1.35f;
                const float f = (K.tomBase * mul + 45.0f * std::exp (-t / 0.05f)) * tune;
                d.ph += twoPi * f / sr; if (d.ph > twoPi) d.ph -= twoPi;
                raw = std::sin (d.ph);
                vca = vcaExp (0.24f);
                break;
            }
            case Cowbell:
            {
                d.ph += 587.0f * tune / sr; d.ph2 += 845.0f * tune / sr;
                if (d.ph >= 1.0f) d.ph -= 1.0f;
                if (d.ph2 >= 1.0f) d.ph2 -= 1.0f;
                raw = ((d.ph < 0.5f ? 1.0f : -1.0f) + (d.ph2 < 0.5f ? 1.0f : -1.0f)) * 0.4f;
                vca = std::exp (-t / 0.012f) * 0.6f + std::exp (-t / (0.09f * decayMul)) * 0.4f;
                break;
            }
            case Tamb:
            {
                const float nz = noise();
                d.hp = 0.45f * (d.hp + nz - d.hpPrev); d.hpPrev = nz;
                raw = d.hp * 1.5f * (0.6f + 0.4f * std::sin (twoPi * 40.0f * t));   // jingle flutter
                bits = K.cymBits;
                vca = std::exp (-t / (0.08f * decayMul)) * juce::jmin (1.0f, t / 0.002f);
                break;
            }
            default: // Shaker
            {
                const float nz = noise();
                d.hp = 0.5f * (d.hp + nz - d.hpPrev); d.hpPrev = nz;
                raw = d.hp * 1.2f;
                bits = K.cymBits;
                vca = std::exp (-t / (0.045f * decayMul)) * juce::jmin (1.0f, t / 0.008f);
                break;
            }
        }
        if (vca < 0.0004f && t > 0.01f) d.active = false;
        // converter first, analog VCA after: gritty attack, smooth tail
        return convert (d, raw, bits) * vca * d.vel * 0.8f;
    }

    float sr = 48000.0f;
    const boxdetail::Kit* kit = &boxdetail::kits[0];
    boxdetail::Drum drums[boxdetail::NumV];
    std::vector<Event> events;
    std::vector<char> gateTrig;
    juce::Reverb verb;
    juce::AudioBuffer<float> send;
    float gateGain = 0.0f; int gateHold = 0;
    float compEnv = 0.0f;
    double freePpq = 0.0;
    float crushPhase = 0.0f, crushHeld[2] = { 0, 0 };
    juce::dsp::IIR::Filter<float> tapeLP[2];
    juce::Random rng;
    float peak = 0.0f;
};

#if ! MKG_BOX_NO_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BoxProcessor(); }
#endif
