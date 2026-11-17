// KHRUANGBIN — Mark Speer's rig as one plugin, in his chain order:
//   flatwound-strung Strat -> Cry Baby (always on, parked toe-down) -> Boss DS-1 (often as a "boost": level up,
//   distortion off) -> spring reverb (Holy Grail ~noon, doubled with a real spring in the studio)
//   -> blackface Deluxe Reverb -> PH-3 phaser -> El Capistan tape echo (slap to dub) -> Warped Vinyl warp.
#include "AllInOneBase.h"
#include "ToneBlocks.h"

class KhruangbinProcessor : public AllInOneBase
{
public:
    KhruangbinProcessor() : AllInOneBase (layout(), "KHRUANGBIN", "flats / parked wah / spring / blackface / tape echo")
    {
        rows = {
            { { "STRAT + FLATS", { { "flats", "FLATS" }, { "teisco", "POS 2" } } },
              { "CRY BABY", { { "wahOn", "WAH" }, { "wahPos", "POSITION" } } },
              { "DS-1", { { "dsOn", "DS-1" }, { "dsDist", "DIST" }, { "dsTone", "TONE" }, { "dsLevel", "LEVEL" } } } },
            { { "SPRING", { { "springMix", "REVERB" }, { "springDecay", "DECAY" }, { "realSpring", "REAL SPRING" } } },
              { "DELUXE", { { "ampVol", "VOLUME" }, { "ampTreble", "TREBLE" }, { "ampBass", "BASS" } } },
              { "PH-3", { { "phOn", "PHASER" }, { "phRate", "RATE" }, { "phDepth", "DEPTH" } } } },
            { { "TAPE ECHO", { { "echoOn", "ECHO" }, { "echoTime", "TIME" }, { "echoRepeats", "REPEATS" }, { "echoMix", "MIX" } } },
              { "WARP", { { "warp", "WARP" }, { "warpRate", "RATE" } } },
              { "OUT", { { "output", "OUTPUT" } } } },
        };
        // presets override the defaults above; everything else stays at default
        presets = {
            { "Parked Wah",        { { "output", -1.3f } } },
            { "Sheet of Sound",    { { "dsOn", 1 }, { "dsDist", 0.0f }, { "dsTone", 0.0f }, { "dsLevel", 1.0f }, { "wahPos", 0.62f }, { "springMix", 0.6f }, { "ampVol", 0.55f }, { "output", -0.2f } } },
            { "Dub Walls",         { { "echoOn", 1 }, { "echoTime", 420 }, { "echoRepeats", 0.85f }, { "echoMix", 0.45f }, { "springMix", 0.6f }, { "warp", 0.2f }, { "output", -3.5f } } },
            { "Gospel Chords",     { { "wahOn", 0 }, { "flats", 0.8f }, { "springMix", 0.55f }, { "ampVol", 0.35f }, { "ampTreble", 0.5f }, { "warp", 0.1f }, { "output", 1.9f } } },
            { "Phase Groove",      { { "phOn", 1 }, { "phRate", 0.45f }, { "springMix", 0.4f }, { "echoOn", 1 }, { "echoTime", 160 }, { "echoRepeats", 0.2f }, { "echoMix", 0.18f }, { "output", 2.8f } } },
            { "Warped Lead",       { { "warp", 0.55f }, { "warpRate", 0.3f }, { "dsOn", 1 }, { "dsDist", 0.25f }, { "dsTone", 0.3f }, { "dsLevel", 0.7f }, { "echoOn", 1 }, { "echoTime", 360 }, { "echoRepeats", 0.4f }, { "echoMix", 0.25f }, { "output", -2.1f } } },
            { "Slapback",          { { "echoOn", 1 }, { "echoTime", 110 }, { "echoRepeats", 0.08f }, { "echoMix", 0.4f }, { "springMix", 0.35f }, { "output", -1.6f } } },
            { "Spring Drip Clean", { { "wahOn", 0 }, { "springMix", 0.8f }, { "springDecay", 0.7f }, { "ampVol", 0.3f }, { "flats", 0.6f }, { "output", 0.3f } } },
            { "Screaming Lead",    { { "teisco", 0 }, { "flats", 0.4f }, { "dsOn", 1 }, { "dsDist", 0.55f }, { "dsTone", 0.45f }, { "dsLevel", 0.6f }, { "wahPos", 0.9f }, { "ampVol", 0.65f }, { "echoOn", 1 }, { "echoTime", 380 }, { "echoRepeats", 0.35f }, { "echoMix", 0.22f }, { "output", -0.8f } } },
            { "Teisco Twang",      { { "teisco", 1 }, { "wahOn", 0 }, { "springMix", 0.5f }, { "echoOn", 1 }, { "echoTime", 130 }, { "echoRepeats", 0.12f }, { "echoMix", 0.3f }, { "output", 1.1f } } },
        };
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        PL v;
        addF (v, "flats", "Flats", 0.0f, 1.0f, 0.7f);
        addB (v, "teisco", "Pos 2", false);
        addB (v, "wahOn", "Wah", true);
        addF (v, "wahPos", "Wah Position", 0.0f, 1.0f, 0.85f);
        addB (v, "dsOn", "DS-1", false);
        addF (v, "dsDist", "DS-1 Dist", 0.0f, 1.0f, 0.3f);
        addF (v, "dsTone", "DS-1 Tone", 0.0f, 1.0f, 0.4f);
        addF (v, "dsLevel", "DS-1 Level", 0.0f, 1.0f, 0.6f);
        addF (v, "springMix", "Reverb", 0.0f, 1.0f, 0.5f);
        addF (v, "springDecay", "Decay", 0.0f, 1.0f, 0.5f);
        addB (v, "realSpring", "Real Spring", true);
        addF (v, "ampVol", "Volume", 0.0f, 1.0f, 0.45f);
        addF (v, "ampTreble", "Treble", 0.0f, 1.0f, 0.6f);
        addF (v, "ampBass", "Bass", 0.0f, 1.0f, 0.45f);
        addB (v, "phOn", "Phaser", false);
        addF (v, "phRate", "Phase Rate", 0.05f, 6.0f, 0.6f, "Hz", 0.25f);
        addF (v, "phDepth", "Phase Depth", 0.0f, 1.0f, 0.75f);
        addB (v, "echoOn", "Echo", false);
        addF (v, "echoTime", "Echo Time", 60.0f, 800.0f, 380.0f, "ms", 0.35f);
        addF (v, "echoRepeats", "Repeats", 0.0f, 1.1f, 0.35f);
        addF (v, "echoMix", "Echo Mix", 0.0f, 1.0f, 0.25f);
        addF (v, "warp", "Warp", 0.0f, 1.0f, 0.15f);
        addF (v, "warpRate", "Warp Rate", 0.1f, 4.0f, 0.5f, "Hz", 0.3f);
        addF (v, "output", "Output", -24.0f, 12.0f, -1.3f, "dB");
        return { v.begin(), v.end() };
    }

    void prepareCore (double sampleRate) override
    {
        sr = (float) sampleRate;
        wah.prepare (sr); ds.prepare (sr); amp.prepare (sr); phaser.prepare (sr); echo.prepare (sr);
        springA.prepare (sr, 37.0f); springB.prepare (sr, 43.0f);
        warpL.prepare (sr, 9000.0f); warpR.prepare (sr, 9000.0f);
        tb::setHP (inHP, sr, 50.0f); inHP.reset();
        fastE = slowE = 0.0f;
        flatsLP.reset();
        lastFlats = -1.0f; lastTeisco = -1;
    }

    void processCore (float* const* ch, int nch, int n) override
    {

        const float flats = p ("flats");
        const bool teisco = on ("teisco");
        if (std::abs (flats - lastFlats) > 0.002f || (int) teisco != lastTeisco)
        {
            lastFlats = flats; lastTeisco = (int) teisco;
            tb::setHighShelf (flatShelf, sr, 3000.0f, 0.7f, -6.0f * flats);
            tb::setPeak (flatThump, sr, 220.0f, 0.8f, 2.5f * flats);
            tb::setHP (teiscoHP, sr, teisco ? 300.0f : 30.0f);
            tb::setPeak (teiscoPk, sr, 1700.0f, 1.2f, teisco ? 6.0f : 0.0f);
        }
        amp.setup (tb::blackfaceDeluxe, p ("ampBass"), p ("ampTreble"), p ("ampVol"));

        const bool wahOn = on ("wahOn"), dsOn = on ("dsOn"), phOn = on ("phOn"), echoOn = on ("echoOn"), real = on ("realSpring");
        const float wahPos = p ("wahPos"), dsDist = p ("dsDist"), dsTone = p ("dsTone"), dsLevel = p ("dsLevel");
        const float sMix = p ("springMix"), sDecay = p ("springDecay"), vol = p ("ampVol");
        const float phRate = p ("phRate"), phDepth = p ("phDepth");
        const float eTime = p ("echoTime"), eRep = p ("echoRepeats"), eMix = p ("echoMix");
        const float warp = p ("warp"), warpRate = p ("warpRate");
        const float og = juce::Decibels::decibelsToGain (p ("output"));
        const float aF = tb::coef (0.001f, sr), rF = tb::coef (0.02f, sr), aS = tb::coef (0.03f, sr), rS = tb::coef (0.3f, sr);

        for (int i = 0; i < n; ++i)
        {
            const float x0 = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
            float x = inHP.processSample (x0);

            // ---- flatwounds: the pick attack is bright, then the top dies off fast and the note goes round and thumpy
            const float a = std::abs (x);
            fastE += (a > fastE ? aF : rF) * (a - fastE);
            slowE += (a > slowE ? aS : rS) * (a - slowE);
            const float transient = juce::jlimit (0.0f, 1.0f, (fastE - slowE) / (slowE + 0.01f));
            const float fc = 2200.0f + (1.0f - flats) * 9000.0f + transient * flats * 5000.0f;
            flatsLP.process (x, fc, 0.7f, sr);
            float y = flatThump.processSample (flatShelf.processSample (flatsLP.lp));
            y = teiscoPk.processSample (teiscoHP.processSample (y)) * (teisco ? 0.75f : 1.0f);

            if (wahOn) y = wah.process (y, wahPos) * 0.85f;
            if (dsOn)  y = ds.process (y, dsDist, dsTone, dsLevel);

            // ---- spring reverb in front of the amp (Holy Grail on spring), doubled with a second, longer tank
            float wet = springA.process (y, sDecay);
            if (real) wet = 0.6f * wet + 0.6f * springB.process (y, sDecay * 0.9f);
            y += wet * sMix * 2.6f;

            y = amp.process (y, vol);
            if (phOn) y = phaser.process (y, phRate, phDepth, 0.25f);
            if (echoOn) y = echo.process (y, eTime, eRep, eMix);

            // ---- Warped Vinyl at the end: slow, slightly random pitch warp, a hair different per side
            const float depthMs = warp * 1.6f;
            const float l = warp > 0.001f ? warpL.process (y, warpRate, 6.0f, depthMs, 0.5f + warp * 0.5f, 0.45f, 0.0f) : y;
            const float r = warp > 0.001f ? warpR.process (y, warpRate * 1.07f, 6.0f, depthMs, 0.5f + warp * 0.5f, 0.45f, 0.25f) : y;

            ch[0][i] = (nch > 1 ? l : 0.5f * (l + r)) * og;
            if (nch > 1) ch[1][i] = r * og;
        }
    }

private:
    float sr = 48000.0f;
    tb::Wah wah; tb::DS1 ds; tb::Amp amp; tb::Phaser phaser; tb::TapeEcho echo;
    tb::SpringTank springA, springB; tb::ModDelay warpL, warpR;
    tb::IIR inHP, flatShelf, flatThump, teiscoHP, teiscoPk;
    tb::SVF flatsLP;
    float fastE = 0.0f, slowE = 0.0f, lastFlats = -1.0f; int lastTeisco = -1;
};

#if ! TONE_NO_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KhruangbinProcessor(); }
#endif
