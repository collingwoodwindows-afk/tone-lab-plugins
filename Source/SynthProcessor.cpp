// MKG SYNTH — VG-8-flavoured guitar-synth pedal. Turns the guitar into another instrument and blends it back.
//   Upright : sub-octave bass body, dark and woody (his "upright bass" parts)
//   Square  : fuzz-to-square into an envelope-swept resonant filter (80s synth stab)
//   Swell   : every note fades in like a bowed violin / volume-pedal swell
//   Octaves : octave-up fuzz + sub, huge and wonky
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "MkgUI.h"

namespace
{
    // Cytomic / TPT state-variable filter, per-sample cutoff
    struct SVF
    {
        float ic1 = 0, ic2 = 0;
        float lp (float x, float fc, float q, float sr)
        {
            const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (20.0f, sr * 0.45f, fc) / sr);
            const float k = 1.0f / q;
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            return v2;
        }
        void reset() { ic1 = ic2 = 0; }
    };
}

class SynthProcessor : public juce::AudioProcessor
{
public:
    SynthProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "SYNTH", layout())
    {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        using F = juce::AudioParameterFloat; using C = juce::AudioParameterChoice; using R = juce::NormalisableRange<float>;
        auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
        p.push_back (std::make_unique<C> (juce::ParameterID { "voice", 1 }, "Voice", juce::StringArray { "Upright", "Square", "Swell", "Octaves" }, 0));
        p.push_back (std::make_unique<F> (juce::ParameterID { "blend", 1 }, "Blend", R (0.f, 1.f), 0.5f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "filter", 1 }, "Filter", R (0.f, 1.f), 0.45f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "reso", 1 }, "Reso", R (0.f, 1.f), 0.3f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "envAmt", 1 }, "Env", R (0.f, 1.f), 0.5f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "swell", 1 }, "Swell", R (0.02f, 2.0f, 0.0f, 0.5f), 0.35f,
                                          juce::AudioParameterFloatAttributes().withLabel ("s")));
        p.push_back (std::make_unique<F> (juce::ParameterID { "sub", 1 }, "Sub", R (0.f, 1.f), 0.5f, pct));
        p.push_back (std::make_unique<F> (juce::ParameterID { "output", 1 }, "Output", R (-24.f, 12.f), 0.0f,
                                          juce::AudioParameterFloatAttributes().withLabel ("dB")));
        return { p.begin(), p.end() };
    }

    void prepareToPlay (double sampleRate, int) override
    {
        sr = (float) sampleRate;
        auto hp = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 70.0f);
        auto lpTrack = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 700.0f);
        inHP.coefficients = hp; trackLP.coefficients = lpTrack; trackLP2.coefficients = lpTrack;
        inHP.reset(); trackLP.reset(); trackLP2.reset();
        for (auto& f : svf) f.reset();
        fast = slow = env = 0.0f; swellGain = 1.0f; flip1 = flip2 = 1.0f; lastSign = 1.0f; dcX = dcY = 0.0f;
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto in = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
        if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
        return in == juce::AudioChannelSet::mono() || in == o;
    }

    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        const int n = buf.getNumSamples();
        const int nin = juce::jlimit (1, 2, getTotalNumInputChannels());
        const int nch = juce::jmin (2, buf.getNumChannels());
        if (n == 0 || nch == 0) return;

        const int voice = (int) p ("voice");
        const float blend = p ("blend"), filt = p ("filter"), reso = p ("reso"), envAmt = p ("envAmt");
        const float sub = p ("sub");
        const float og = juce::Decibels::decibelsToGain (p ("output"));
        const float swellStep = 1.0f / (p ("swell") * sr);
        const float aF = std::exp (-1.0f / (0.002f * sr)), rF = std::exp (-1.0f / (0.03f * sr));
        const float aS = std::exp (-1.0f / (0.03f * sr)),  rS = std::exp (-1.0f / (0.25f * sr));
        const float q = 0.6f + reso * 6.0f;
        const float baseFc = 120.0f * std::pow (60.0f, filt);   // 120 Hz .. 7.2 kHz

        for (int i = 0; i < n; ++i)
        {
            float x = 0.0f;
            for (int c = 0; c < nin && c < nch; ++c) x += buf.getSample (c, i);
            x = inHP.processSample (x / (float) juce::jmin (nin, nch));

            const float a = std::abs (x);
            fast = a > fast ? aF * fast + (1 - aF) * a : rF * fast + (1 - rF) * a;
            slow = a > slow ? aS * slow + (1 - aS) * a : rS * slow + (1 - rS) * a;
            env = fast;
            const bool onset = fast > slow * 1.8f && fast > 0.01f;

            // octave divider: zero crossings of the low-passed fundamental flip a square at f/2 and f/4
            const float t = trackLP2.processSample (trackLP.processSample (x));
            const float sgn = t > 0.002f ? 1.0f : (t < -0.002f ? -1.0f : lastSign);
            if (sgn > 0.0f && lastSign < 0.0f) { flip1 = -flip1; if (flip1 > 0.0f) flip2 = -flip2; }
            lastSign = sgn;
            const float envSq = juce::jlimit (0.0f, 1.0f, env * 4.0f);

            float y = 0.0f;
            switch (voice)
            {
                case 0: // Upright
                {
                    const float body = t * 2.0f + flip1 * envSq * 0.35f * sub + flip2 * envSq * 0.15f * sub;
                    y = svf[0].lp (body, baseFc * 0.35f + env * envAmt * 1500.0f, 0.7f + reso * 1.5f, sr);
                    y = std::tanh (y * 1.6f);
                    break;
                }
                case 1: // Square
                {
                    const float sq = std::tanh (x * 60.0f) * envSq;
                    const float fc = baseFc + env * envAmt * 9000.0f;
                    y = svf[0].lp (sq + flip1 * envSq * 0.5f * sub, fc, q, sr) * 0.6f;
                    break;
                }
                case 2: // Swell
                {
                    if (onset && swellGain > 0.6f) swellGain = 0.0f;
                    swellGain = juce::jmin (1.0f, swellGain + swellStep);
                    const float s = swellGain * swellGain;
                    y = svf[0].lp (std::tanh (x * 3.0f) + flip1 * envSq * 0.3f * sub, baseFc * (0.5f + s), 0.8f + reso, sr) * s;
                    break;
                }
                default: // Octaves
                {
                    float up = std::abs (x) * 2.0f;                       // full-wave rectify = octave up
                    const float dc = up - dcX + 0.995f * dcY; dcX = up; dcY = dc; up = dc;
                    const float fz = std::tanh ((up + x) * 25.0f) * envSq;
                    y = svf[0].lp (fz * 0.5f + flip1 * envSq * 0.45f * sub, baseFc + env * envAmt * 5000.0f, q * 0.5f + 0.5f, sr) * 0.7f;
                    break;
                }
            }

            for (int c = 0; c < nch; ++c)
            {
                const float dry = buf.getSample (juce::jmin (c, nin - 1), i);
                buf.setSample (c, i, (dry * (1.0f - blend) + y * blend) * og);
            }
            peak = juce::jmax (peak * 0.9999f, std::abs (buf.getSample (0, i)));
        }
    }

    juce::AudioProcessorEditor* createEditor() override
    {
        return new MkgPanelEditor (*this, apvts, "MKG SYNTH", "guitar-synth voices, blended in",
            { { { "VOICE", { { "voice", "VOICE" }, { "blend", "BLEND" }, { "sub", "SUB" } } },
                { "SHAPE", { { "filter", "FILTER" }, { "reso", "RESO" }, { "envAmt", "ENV" }, { "swell", "SWELL" }, { "output", "OUTPUT" } } } } },
            [this] { return peak; });
    }
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MKG SYNTH"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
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
    float sr = 48000.0f;
    juce::dsp::IIR::Filter<float> inHP, trackLP, trackLP2;
    SVF svf[2];
    float fast = 0, slow = 0, env = 0, swellGain = 1.0f;
    float flip1 = 1.0f, flip2 = 1.0f, lastSign = 1.0f, dcX = 0, dcY = 0;
    std::atomic<float> peakAtomic { 0.0f };
    float peak = 0.0f;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SynthProcessor(); }
