// OCEAN ALLEY — the band's documented guitar toolbox as one plugin:
//   compressor -> Tube Screamer style drive -> Uni-Vibe (Viscous Vibe "wobble") -> Phase 90 / PH-3
//   -> amp: Fender Twin / Vox AC30 / Marshall Bluesbreaker -> analog chorus -> Carbon Copy style delay
//   -> Slö-style dark reverb (Dark / Rise / Dream).
#include "AllInOneBase.h"
#include "ToneBlocks.h"

class OceanAlleyProcessor : public AllInOneBase
{
public:
    OceanAlleyProcessor() : AllInOneBase (layout(), "OCEAN ALLEY", "comp / vibe / phase / Twin-AC30-Bluesbreaker / delay / Slo")
    {
        rows = {
            { { "COMP", { { "compOn", "COMP" }, { "compAmt", "SUSTAIN" } } },
              { "DRIVE", { { "drvOn", "DRIVE" }, { "drvGain", "GAIN" }, { "drvTone", "TONE" }, { "drvLevel", "LEVEL" } } },
              { "VIBE", { { "vibeOn", "VIBE" }, { "vibeRate", "SPEED" }, { "vibeDepth", "INTENSITY" }, { "vibeMode", "MODE" } } } },
            { { "PHASE", { { "phOn", "PHASE" }, { "phRate", "RATE" } } },
              { "AMP", { { "ampType", "AMP" }, { "ampGain", "GAIN" }, { "ampTreble", "TREBLE" }, { "ampBass", "BASS" } } },
              { "CHORUS", { { "chOn", "CHORUS" }, { "chRate", "RATE" }, { "chDepth", "DEPTH" } } } },
            { { "DELAY", { { "dlOn", "DELAY" }, { "dlTime", "TIME" }, { "dlRepeats", "REPEATS" }, { "dlMix", "MIX" } } },
              { "SLO", { { "verbMix", "MIX" }, { "verbDecay", "DECAY" }, { "verbMode", "MODE" } } },
              { "OUT", { { "output", "OUTPUT" } } } },
        };
        presets = {
            { "Clean Delay Chorus", { { "output", 2.6f } } },
            { "Vibe Rhythm",        { { "vibeOn", 1 }, { "vibeRate", 2.2f }, { "vibeDepth", 0.7f }, { "chOn", 0 }, { "dlMix", 0.18f }, { "verbMix", 0.3f }, { "output", 3.4f } } },
            { "Phase Lead",         { { "phOn", 1 }, { "phRate", 0.7f }, { "drvOn", 1 }, { "drvGain", 0.45f }, { "chOn", 0 }, { "dlTime", 380 }, { "dlRepeats", 0.4f }, { "dlMix", 0.3f }, { "output", -4.2f } } },
            { "AC30 Chime",         { { "ampType", 1 }, { "ampGain", 0.4f }, { "ampTreble", 0.6f }, { "chOn", 0 }, { "dlMix", 0.2f }, { "verbMix", 0.35f }, { "output", -1.6f } } },
            { "Twin Clean",         { { "ampType", 0 }, { "ampGain", 0.3f }, { "compAmt", 0.35f }, { "chOn", 0 }, { "dlOn", 0 }, { "verbMix", 0.4f }, { "verbDecay", 0.35f }, { "output", 0.3f } } },
            { "Bluesbreaker Crunch",{ { "ampType", 2 }, { "ampGain", 0.6f }, { "drvOn", 1 }, { "drvGain", 0.3f }, { "drvLevel", 0.7f }, { "chOn", 0 }, { "dlMix", 0.15f }, { "output", -3.3f } } },
            { "Slo Swell",          { { "verbMode", 1 }, { "verbMix", 0.65f }, { "verbDecay", 0.75f }, { "chOn", 1 }, { "dlMix", 0.2f }, { "output", 3.1f } } },
            { "Psych Wash",         { { "vibeOn", 1 }, { "vibeRate", 1.2f }, { "vibeDepth", 0.8f }, { "phOn", 1 }, { "phRate", 0.3f }, { "verbMode", 2 }, { "verbMix", 0.55f }, { "verbDecay", 0.7f }, { "dlTime", 450 }, { "dlRepeats", 0.5f }, { "dlMix", 0.3f }, { "output", 8.2f } } },
            { "Slide Tele",         { { "ampType", 0 }, { "compAmt", 0.65f }, { "drvOn", 1 }, { "drvGain", 0.2f }, { "drvTone", 0.65f }, { "chOn", 0 }, { "dlTime", 300 }, { "dlRepeats", 0.3f }, { "dlMix", 0.22f }, { "verbMix", 0.35f }, { "output", -1.8f } } },
            { "Reggae Skank",       { { "compAmt", 0.6f }, { "ampType", 0 }, { "ampTreble", 0.65f }, { "ampBass", 0.35f }, { "chOn", 0 }, { "dlTime", 330 }, { "dlRepeats", 0.25f }, { "dlMix", 0.25f }, { "verbMix", 0.2f }, { "output", -0.2f } } },
        };
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        PL v;
        addB (v, "compOn", "Comp", true);
        addF (v, "compAmt", "Sustain", 0.0f, 1.0f, 0.45f);
        addB (v, "drvOn", "Drive", false);
        addF (v, "drvGain", "Drive Gain", 0.0f, 1.0f, 0.35f);
        addF (v, "drvTone", "Drive Tone", 0.0f, 1.0f, 0.5f);
        addF (v, "drvLevel", "Drive Level", 0.0f, 1.0f, 0.6f);
        addB (v, "vibeOn", "Vibe", false);
        addF (v, "vibeRate", "Vibe Speed", 0.3f, 8.0f, 2.0f, "Hz", 0.3f);
        addF (v, "vibeDepth", "Vibe Intensity", 0.0f, 1.0f, 0.65f);
        addC (v, "vibeMode", "Vibe Mode", { "Chorus", "Vibrato" }, 0);
        addB (v, "phOn", "Phase", false);
        addF (v, "phRate", "Phase Rate", 0.05f, 6.0f, 0.5f, "Hz", 0.25f);
        addC (v, "ampType", "Amp", { "Twin", "AC30", "Bluesbreaker" }, 0);
        addF (v, "ampGain", "Amp Gain", 0.0f, 1.0f, 0.35f);
        addF (v, "ampTreble", "Treble", 0.0f, 1.0f, 0.55f);
        addF (v, "ampBass", "Bass", 0.0f, 1.0f, 0.45f);
        addB (v, "chOn", "Chorus", true);
        addF (v, "chRate", "Chorus Rate", 0.1f, 5.0f, 0.8f, "Hz", 0.3f);
        addF (v, "chDepth", "Chorus Depth", 0.0f, 1.0f, 0.45f);
        addB (v, "dlOn", "Delay", true);
        addF (v, "dlTime", "Delay Time", 60.0f, 800.0f, 340.0f, "ms", 0.35f);
        addF (v, "dlRepeats", "Repeats", 0.0f, 1.0f, 0.35f);
        addF (v, "dlMix", "Delay Mix", 0.0f, 1.0f, 0.25f);
        addF (v, "verbMix", "Reverb", 0.0f, 1.0f, 0.3f);
        addF (v, "verbDecay", "Decay", 0.0f, 1.0f, 0.55f);
        addC (v, "verbMode", "Slo Mode", { "Dark", "Rise", "Dream" }, 0);
        addF (v, "output", "Output", -24.0f, 12.0f, 2.6f, "dB");
        return { v.begin(), v.end() };
    }

    void prepareCore (double sampleRate) override
    {
        sr = (float) sampleRate;
        comp.prepare (sr); drv.prepare (sr); vibe.prepare (sr); phaser.prepare (sr); amp.prepare (sr);
        chL.prepare (sr, 5500.0f); chR.prepare (sr, 5500.0f); dly.prepare (sr); fdn.prepare (sr);
        tb::setHP (inHP, sr, 50.0f); inHP.reset();
        tb::setHP (verbHP, sr, 200.0f); verbHP.reset();
        fastE = slowE = rise = 0.0f;
        dreamL.prepare (sr, 4000.0f); dreamR.prepare (sr, 4000.0f);
    }

    void processCore (float* const* ch, int nch, int n) override
    {

        const int ampType = (int) p ("ampType");
        const tb::AmpVoice& voice = ampType == 1 ? tb::ac30TopBoost : ampType == 2 ? tb::bluesbreaker : tb::twinReverb;
        amp.setup (voice, p ("ampBass"), p ("ampTreble"), p ("ampGain"));

        const bool compOn = on ("compOn"), drvOn = on ("drvOn"), vibeOn = on ("vibeOn"), phOn = on ("phOn"), chOn = on ("chOn"), dlOn = on ("dlOn");
        const float compAmt = p ("compAmt"), dg = p ("drvGain"), dt = p ("drvTone"), dl = p ("drvLevel");
        const float vRate = p ("vibeRate"), vDepth = p ("vibeDepth"); const bool vVib = (int) p ("vibeMode") == 1;
        const float phRate = p ("phRate"), gain = p ("ampGain");
        const float chRate = p ("chRate"), chDepth = p ("chDepth");
        const float dTime = p ("dlTime"), dRep = p ("dlRepeats"), dMix = p ("dlMix");
        const float vMix = p ("verbMix"), vDecay = p ("verbDecay"); const int vMode = (int) p ("verbMode");
        const float og = juce::Decibels::decibelsToGain (p ("output"));
        const float rt60 = 1.5f + vDecay * 9.0f;
        const float dampHz = vMode == 2 ? 2600.0f : 1800.0f;                 // Slö is a dark reverb

        for (int i = 0; i < n; ++i)
        {
            const float x0 = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
            float x = inHP.processSample (x0);

            if (compOn) x = comp.process (x, compAmt);
            if (drvOn)  x = drv.process (x, dg, dt, dl);
            if (vibeOn) x = vibe.process (x, vRate, vDepth, vVib);
            if (phOn)   x = phaser.process (x, phRate, 1.0f, 0.0f);
            float y = amp.process (x, gain);

            // chorus: stereo, slightly different per side
            float l = y, r = y;
            if (chOn)
            {
                l = chL.process (y, chRate, 7.0f, 2.5f * chDepth, 0.5f, 0.0f, 0.0f);
                r = chR.process (y, chRate * 1.03f, 8.0f, 2.5f * chDepth, 0.5f, 0.0f, 0.33f);
            }
            if (dlOn)
            {
                const float m = 0.5f * (l + r);
                const float d = dly.process (m, dTime, dRep, dMix) - m;
                l += d; r += d;
            }

            // ---- Slö-style reverb: Dark = long dark hall; Rise = the tail swells in behind each note;
            //      Dream = the tail is modulated and a touch brighter, shimmering
            const float a = std::abs (0.5f * (l + r));
            fastE += (a > fastE ? tb::coef (0.002f, sr) : tb::coef (0.05f, sr)) * (a - fastE);
            slowE += (a > slowE ? tb::coef (0.05f, sr) : tb::coef (0.4f, sr)) * (a - slowE);
            const bool onset = fastE > slowE * 1.6f + 0.002f;
            if (onset) rise = 0.0f;
            rise += tb::coef (0.7f, sr) * (1.0f - rise);
            float wl, wr;
            fdn.process (verbHP.processSample (l), verbHP.processSample (r), 0.7f, rt60, dampHz, vMode == 2 ? 1.0f : 0.3f, wl, wr);
            if (vMode == 2) { wl = dreamL.process (wl, 0.25f, 9.0f, 3.0f, 0.6f, 0.3f, 0.0f); wr = dreamR.process (wr, 0.27f, 10.0f, 3.0f, 0.6f, 0.3f, 0.4f); }
            const float wg = vMix * 1.6f * (vMode == 1 ? rise * rise : 1.0f);
            l += wl * wg; r += wr * wg;

            ch[0][i] = (nch > 1 ? l : 0.5f * (l + r)) * og;
            if (nch > 1) ch[1][i] = r * og;
        }
    }

private:
    float sr = 48000.0f;
    tb::Comp comp; tb::Screamer drv; tb::UniVibe vibe; tb::Phaser phaser; tb::Amp amp;
    tb::ModDelay chL, chR, dreamL, dreamR; tb::AnalogDelay dly; tb::FDN fdn;
    tb::IIR inHP, verbHP;
    float fastE = 0.0f, slowE = 0.0f, rise = 0.0f;
};

#if ! TONE_NO_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OceanAlleyProcessor(); }
#endif
