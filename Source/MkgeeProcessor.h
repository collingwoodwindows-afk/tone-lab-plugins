#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include "MkgExtras.h"
#include "StageVoice.h"

// One source tree builds the all-in-one plugin and six "pedal" plugins.
// MKGEE_MODULE: 0 = all-in-one, 1 = Drop, 2 = 424 preamp, 3 = Chorus, 4 = Tape Echo, 5 = Dirt Verb, 6 = Cassette
#ifndef MKGEE_MODULE
 #define MKGEE_MODULE 0
#endif
#ifndef MKGEE_REFERENCE
 #define MKGEE_REFERENCE 0   // 1 = test-only build with every post-first-version addition compiled out
#endif

namespace mkgee
{
    enum Stage { stDrop = 1, stPre = 2, stChorus = 4, stEcho = 8, stVerb = 16, stTape = 32, stAll = 63 };
    constexpr int stages = MKGEE_MODULE == 0 ? stAll : 1 << (MKGEE_MODULE > 0 ? MKGEE_MODULE - 1 : 0);
    constexpr bool has (int s) { return (stages & s) != 0; }
    const char* moduleTitle();
    const char* moduleSubtitle();
}

// Circular delay with fractional (cubic) reads.
struct FracDelay
{
    void setSize (int n) { buf.assign ((size_t) juce::jmax (8, n), 0.0f); w = 0; }
    void push (float x)  { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }

    // delay in samples, measured back from the most recently pushed sample
    float read (float d) const
    {
        const int n = (int) buf.size();
        d = juce::jlimit (1.0f, (float) (n - 4), d);
        float fp = (float) w - 1.0f - d;
        if (fp < 0.0f) fp += (float) n;
        const int i1 = (int) fp;
        const float t = fp - (float) i1;
        auto at = [&] (int k) { k %= n; if (k < 0) k += n; return buf[(size_t) k]; };
        const float y0 = at (i1 - 1), y1 = at (i1), y2 = at (i1 + 1), y3 = at (i1 + 2);
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    std::vector<float> buf;
    int w = 0;
};

class MkgeeProcessor : public juce::AudioProcessor
{
public:
    MkgeeProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return mkgee::moduleTitle(); }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return mkgee::has (mkgee::stEcho | mkgee::stVerb) ? 5.0 : 0.1; }

    int getNumPrograms() override;
    int getCurrentProgram() override {
        int i=currentProgram.load();
        if(i<2)if(auto* x=apvts.getRawParameterValue("xOn"))return x->load()>.5f?1:0;
        return i;
    }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> outMeter { 0.0f }, grMeter { 0.0f };

private:
    using IIR = juce::dsp::IIR::Filter<float>;
    using Coefs = juce::dsp::IIR::Coefficients<float>;

    // One "take" through the 424-style preamp
    struct Take
    {
        IIR preHP, midBump, toneLP, postHP, lowShelf;
        float dcX = 0.0f, dcY = 0.0f;
        float process (float x, float g1, float g2, float norm);
    };

    // Per output channel state
    struct Chan
    {
        IIR bbdLP, echoLP, echoHP, tapeLP, hissLP, verbLP, verbHP, headBump;
        FracDelay chorus, warble, echo;
        float chorusPhase = 0.0f, wowPhase = 0.0f;
        float drift = 0.0f, driftTarget = 0.0f;
    };

    void updateFilters();
    float param (const char* id) const;

    void doDrop (juce::AudioBuffer<float>&, int n, int nch, int numIn);
    void doPre (juce::AudioBuffer<float>&, int n, int nch, int numIn);
    void doChorus (juce::AudioBuffer<float>&, int n, int nch);
    void doEcho (juce::AudioBuffer<float>&, int n, int nch);
    void doVerb (juce::AudioBuffer<float>&, int n, int nch);
    void doTape (juce::AudioBuffer<float>&, int n, int nch);
    void doXVerb (juce::AudioBuffer<float>&, int n, int nch);   // Reverb-X style dirty gated reverb (all-in-one)
    void doMood (juce::AudioBuffer<float>&, int n, int nch);    // MOOD-style ghosts / textures (all-in-one)
    XVerbEngine xv;
    MoodTexture mood;
    std::vector<float> moodL, moodR;

    double sr = 48000.0;
    float srf = 48000.0f;
    IIR inHP;
    FracDelay pitchBuf, dblBuf;
    float pitchD = 0.0f;
    Take take[2];   // 0 = main take, 1 = double take
    Chan ch[2];
    juce::Reverb reverb;
    juce::Random rng;

    float flutPhase = 0.0f;
    float dblDrift = 0.0f, dblDriftTarget = 0.0f;
    int driftCounter = 0;
    float compEnv = 0.0f;
    float gateEnv = 0.0f, gateGain = 1.0f;
    int gateCount = 0;
    float lastTone = -1.0f, lastTape = -1.0f, lastLow = -100.0f;

    juce::SmoothedValue<float> sDrive, sMix, sOut, sEchoTime, sEcho, sChorus, sWarble, sDouble;
    juce::AudioBuffer<float> dry, verbSend;
    std::atomic<int> currentProgram{0};
    StageVoice stageVoice;
    FracDelay flangeLine;
    float flangePhase=0, flangeFeedback=0;
    juce::SmoothedValue<float> flangeMix, pressure, midDb, midTune, channelLevel;
    StageBand channelMid;
    void board(juce::AudioBuffer<float>&,int,int);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MkgeeProcessor)
};
