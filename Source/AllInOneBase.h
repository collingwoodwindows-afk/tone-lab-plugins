#pragma once
// Common plumbing for the artist all-in-ones: parameters, presets (as overrides of defaults), state, window.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "MkgUI.h"
#include <map>

class AllInOneBase : public juce::AudioProcessor
{
public:
    struct Preset { juce::String name; std::map<juce::String, float> values; };

    AllInOneBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, juce::String nameIn, juce::String subIn)
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "STATE", std::move (layout)), title (std::move (nameIn)), sub (std::move (subIn))
    {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto in = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
        if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
        return in == juce::AudioChannelSet::mono() || in == o;
    }
    void releaseResources() override {}
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return title; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return juce::jmax (1, (int) presets.size()); }
    int getCurrentProgram() override { return current; }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, (int) presets.size()) ? presets[(size_t) i].name : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}
    void setCurrentProgram (int i) override
    {
        if (! juce::isPositiveAndBelow (i, (int) presets.size())) return;
        current = i;
        // every preset starts from the defaults, so presets never inherit leftovers from the previous one
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            {
                float v = rp->convertFrom0to1 (rp->getDefaultValue());
                auto it = presets[(size_t) i].values.find (rp->getParameterID());
                if (it != presets[(size_t) i].values.end()) v = it->second;
                rp->setValueNotifyingHost (rp->convertTo0to1 (v));
            }
    }

    void getStateInformation (juce::MemoryBlock& d) override
    {
        auto st = apvts.copyState(); st.setProperty ("program", current, nullptr);
        if (auto x = st.createXml()) copyXmlToBinary (*x, d);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto x = getXmlFromBinary (data, size))
            if (x->hasTagName (apvts.state.getType()))
            {
                auto vt = juce::ValueTree::fromXml (*x);
                current = vt.getProperty ("program", 0);
                apvts.replaceState (vt);
            }
    }

    juce::AudioProcessorEditor* createEditor() override
    {
        return new MkgPanelEditor (*this, apvts, title, sub, rows, [this] { return meter.load(); }, true);
    }

    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    bool on (const char* id) const { return p (id) > 0.5f; }

    // The whole chain runs at 2x the host rate: drive / amp stages alias far less, so distortion sounds like
    // gear instead of digital fizz. Derived classes implement prepareCore / processCore at the oversampled rate.
    void prepareToPlay (double sampleRate, int block) override
    {
        // The oversampler's buffers are sized here, once. processBlock never hands it more than this
        // (see the chunk loop there): hosts may deliver bigger blocks than they announced, and running
        // the oversampler past its buffers is what caused the random pops / runaway crackle.
        maxChunk = juce::jmax (16, block);
        os = std::make_unique<juce::dsp::Oversampling<float>> (2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os->initProcessing ((size_t) maxChunk);
        osLatency = (int) std::round (os->getLatencyInSamples());
        prepareHost (sampleRate, block);
        reportedExtra = extraLatency();
        setLatencySamples (osLatency + reportedExtra);
        prepareCore (sampleRate * 2.0);
    }

    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals nd;
        const int n = buf.getNumSamples();
        const int nch = juce::jmin (2, buf.getNumChannels());
        if (n == 0 || nch == 0 || os == nullptr) return;
        const int nin = juce::jlimit (1, nch, getTotalNumInputChannels());
        if (nin == 1 && nch == 2) buf.copyFrom (1, 0, buf, 0, 0, n);
        if (const int ex = extraLatency(); ex != reportedExtra) { reportedExtra = ex; setLatencySamples (osLatency + ex); }

        // Never trust the host's block size: process in slices no bigger than what prepareToPlay sized for.
        // Identical audio to one big block (every stage is sample-by-sample), and the oversampler can never
        // read or write past its buffers.
        for (int start = 0; start < n; start += maxChunk)
        {
            const int len = juce::jmin (maxChunk, n - start);
            float* slice[2] = { buf.getWritePointer (0, start), nch > 1 ? buf.getWritePointer (1, start) : nullptr };
            processHost (slice, nch, len);          // host-rate stage (pitch correction) before oversampling
            juce::dsp::AudioBlock<float> block (slice, (size_t) nch, (size_t) len);
            auto up = os->processSamplesUp (block);
            float* chans[2] = { up.getChannelPointer (0), nch > 1 ? up.getChannelPointer (1) : nullptr };
            processCore (chans, nch, (int) up.getNumSamples());
            os->processSamplesDown (block);
        }
        float pk = 0.0f;
        for (int c = 0; c < nch; ++c) pk = juce::jmax (pk, buf.getMagnitude (c, 0, n));
        meter.store (pk);
        for (int c = nch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    }

    virtual void prepareCore (double oversampledRate) = 0;
    // optional host-rate stage that runs before oversampling (default: nothing, so other plugins are unaffected)
    virtual void prepareHost (double, int) {}
    virtual void processHost (float* const*, int, int) {}
    virtual int extraLatency() const { return 0; }
    int osLatency = 0, reportedExtra = 0, maxChunk = 512;
    // ch[0] / ch[1] hold the (identical if mono) input; write the stereo result in place
    virtual void processCore (float* const* ch, int nch, int n) = 0;

    std::unique_ptr<juce::dsp::Oversampling<float>> os;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meter { 0.0f };

    // helpers for building layouts (public so shared stages can add their own parameters)
    using PL = std::vector<std::unique_ptr<juce::RangedAudioParameter>>;
    static void addF (PL& v, const char* id, const char* name, float lo, float hi, float def, const char* unit = nullptr, float skew = 1.0f)
    {
        juce::NormalisableRange<float> r (lo, hi);
        if (skew != 1.0f) r.setSkewForCentre (lo + (hi - lo) * skew);
        auto a = juce::AudioParameterFloatAttributes();
        if (unit == nullptr) a = a.withStringFromValueFunction ([] (float x, int) { return juce::String (juce::roundToInt (x * 100.0f)) + "%"; });
        else { const juce::String u (unit); a = a.withStringFromValueFunction ([u] (float x, int) { return juce::String (x, u == "ms" || u == "st" ? 0 : 1) + " " + u; }); }
        v.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, a));
    }
    static void addB (PL& v, const char* id, const char* name, bool def)
    { v.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); }
    static void addC (PL& v, const char* id, const char* name, juce::StringArray items, int def)
    { v.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def)); }

protected:
    std::vector<Preset> presets;
    std::vector<std::vector<MkgPanelEditor::Group>> rows;
    int current = 0;
    juce::String title, sub;

};
