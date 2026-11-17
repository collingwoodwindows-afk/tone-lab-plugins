#pragma once
// TUNE stage shared by the vocal all-in-ones: parameters + host-rate wrapper around pt::Engine.
// When TUNE (and harmony) are off this does nothing at all and adds no latency.
#include "AllInOneBase.h"
#include "PitchTune.h"

struct TuneStage
{
    static void addParams (AllInOneBase::PL& v, bool highVoiceDefault, bool tuneDefault, bool withHarmony)
    {
        AllInOneBase::addB (v, "tuneOn", "Tune", tuneDefault);
        AllInOneBase::addC (v, "tuneKey", "Key", pt::keyNames(), 0);
        AllInOneBase::addC (v, "tuneScale", "Scale", pt::scaleNames(), 0);
        AllInOneBase::addF (v, "tuneSpeed", "Retune Speed", 0.0f, 200.0f, 30.0f, "ms", 0.2f);
        AllInOneBase::addF (v, "tuneHumanize", "Humanize", 0.0f, 1.0f, 0.5f);
        AllInOneBase::addF (v, "tuneNatural", "Keep Vibrato", 0.0f, 1.0f, 1.0f);
        AllInOneBase::addF (v, "tuneFlex", "Flex", 0.0f, 1.0f, 0.3f);
        AllInOneBase::addF (v, "tuneAmount", "Amount", 0.0f, 1.0f, 0.9f);
        AllInOneBase::addC (v, "tuneRange", "Voice", { "Low (80 Hz+)", "High (140 Hz+)" }, highVoiceDefault ? 1 : 0);
        if (withHarmony)
        {
            AllInOneBase::addC (v, "harmony", "Harmony", { "Off", "3rd Above", "3rd Below", "5th Above", "6th Below", "Octave Down" }, 0);
            AllInOneBase::addF (v, "harmMix", "Harmony Mix", 0.0f, 1.0f, 0.45f);
        }
    }

    void prepare (double s) { sr = s; range = -1; wasActive = false; }

    bool tuneOn (const AllInOneBase& p) const { return p.on ("tuneOn"); }
    int harmonySteps (const AllInOneBase& p) const
    {
        if (const_cast<AllInOneBase&> (p).apvts.getParameter ("harmony") == nullptr) return 0;
        static const int steps[6] = { 0, 2, -2, 4, -5, -7 };
        return steps[juce::jlimit (0, 5, (int) p.p ("harmony"))];
    }
    bool active (const AllInOneBase& p) const { return tuneOn (p) || harmonySteps (p) != 0; }
    int latency (const AllInOneBase& p) const { return active (p) ? pt::Engine::latencyFor (sr, (int) p.p ("tuneRange") == 0) : 0; }

    // ch[0] in -> ch[0] = lead (tuned if TUNE on), ch[1] = harmony (if any) else the lead
    void process (AllInOneBase& p, float* const* ch, int nch, int n, bool& harmonyPresent)
    {
        harmonyPresent = false;
        if (! active (p)) { wasActive = false; return; }
        const int r = (int) p.p ("tuneRange");
        if (r != range || ! wasActive) { range = r; eng.prepare (sr, r == 0); }
        wasActive = true;
        auto& s = eng.set;
        const bool tune = tuneOn (p);
        s.key = (int) p.p ("tuneKey"); s.scale = (int) p.p ("tuneScale");
        s.retuneMs = p.p ("tuneSpeed"); s.humanize = p.p ("tuneHumanize"); s.natural = p.p ("tuneNatural");
        s.flex = p.p ("tuneFlex"); s.amount = tune ? p.p ("tuneAmount") : 0.0f;
        s.lowVoice = r == 0; s.harmony = harmonySteps (p);
        harmonyPresent = s.harmony != 0;
        for (int i = 0; i < n; ++i)
        {
            const float x = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
            float h = 0.0f;
            const float y = eng.process (x, h);
            ch[0][i] = y;
            if (nch > 1) ch[1][i] = harmonyPresent ? h : y;
        }
    }

    pt::Engine eng;
    double sr = 48000.0; int range = -1; bool wasActive = false;
};
