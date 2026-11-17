// OLD SCHOOL VOX — a vintage country / roots-rock vocal chain as one plugin, in studio order:
//   gate -> mic voice (ribbon / '67 condenser / dynamic / bullet) -> tube pre -> Pultec-style EQ
//   -> 1176-style FET grab -> de-esser -> LA-2A-style opto -> tape -> ADT double
//   -> tape slapback (Sun / Echoplex) -> plate / chamber / spring (with pre-delay), slap feeding the verb.
// Documented basis: Jim Reeves' chain (U67 -> Pultec -> LA-2A), 60s/70s vocal plate ~1.2 s with 60-80 ms pre-delay,
// Sun-style slapback, Abbey Road ADT doubling (70s roots-rock harmony stacks).
#include "AllInOneBase.h"
#include "VoxTune.h"
#include "ToneBlocks.h"

class VoxProcessor : public AllInOneBase
{
public:
    VoxProcessor() : AllInOneBase (layout(), "OLD SCHOOL VOX", "vintage country & roots vocal chain")
    {
        rows = {
            { { "MIC", { { "mic", "MIC" }, { "hpf", "LOW CUT" }, { "gate", "GATE" } } },
              { "TUBE PRE", { { "tube", "DRIVE" } } },
              { "PULTEC EQ", { { "lowBoost", "LOW" }, { "presence", "PRESENCE" }, { "air", "AIR" } } } },
            { { "1176", { { "fet", "GRAB" } } },
              { "DE-ESS", { { "deess", "DE-ESS" } } },
              { "LA-2A", { { "opto", "PEAK RED." } } },
              { "TAPE", { { "tape", "TAPE" } } },
              { "DOUBLE", { { "double", "DOUBLE" }, { "width", "WIDTH" } } } },
            { { "SLAPBACK", { { "slap", "MIX" }, { "slapTime", "TIME" }, { "slapFb", "REPEATS" } } },
              { "REVERB", { { "verbType", "TYPE" }, { "verbMix", "MIX" }, { "verbDecay", "DECAY" }, { "predelay", "PRE-DLY" } } },
              { "OUT", { { "output", "OUTPUT" } } } },
            { { "TUNE  (natural pitch correction)", { { "tuneOn", "TUNE" }, { "tuneKey", "KEY" }, { "tuneScale", "SCALE" }, { "tuneSpeed", "SPEED" },
                  { "tuneHumanize", "HUMANIZE" }, { "tuneNatural", "VIBRATO" }, { "tuneFlex", "FLEX" }, { "tuneAmount", "AMOUNT" }, { "tuneRange", "VOICE" } } } },
        };
        // presets override the defaults; output values are level-matched by Tools/RenderVox
        presets = {
            { "Nashville '62",     { { "output", 0.2f } } },
            { "Sun Slapback",      { { "mic", 1 }, { "tube", 0.35f }, { "slap", 0.42f }, { "slapTime", 105.0f }, { "slapFb", 0.12f }, { "verbMix", 0.08f }, { "presence", 0.3f }, { "output", -0.5f } } },
            { "Opry Plate",        { { "verbType", 0 }, { "verbMix", 0.32f }, { "verbDecay", 2.2f }, { "predelay", 70.0f }, { "slap", 0.0f }, { "opto", 0.55f }, { "air", 0.45f }, { "output", -0.7f } } },
            { "Outlaw '75",        { { "mic", 3 }, { "gate", 0.4f }, { "tube", 0.55f }, { "fet", 0.6f }, { "opto", 0.35f }, { "slap", 0.3f }, { "slapTime", 140.0f }, { "verbMix", 0.16f }, { "tape", 0.45f }, { "presence", 0.55f }, { "output", -0.7f } } },
            { "70s Rock Double",   { { "double", 0.65f }, { "width", 0.8f }, { "tube", 0.4f }, { "fet", 0.45f }, { "tape", 0.5f }, { "slap", 0.18f }, { "slapTime", 125.0f }, { "verbMix", 0.2f }, { "verbDecay", 1.4f }, { "output", 1.4f } } },
            { "Harmony Duet",      { { "double", 0.35f }, { "width", 1.0f }, { "verbType", 1 }, { "verbMix", 0.28f }, { "verbDecay", 1.8f }, { "slap", 0.1f }, { "output", 0.7f } } },
            { "Bullet Mic",        { { "mic", 4 }, { "tube", 0.6f }, { "fet", 0.5f }, { "deess", 0.1f }, { "gate", 0.55f }, { "slap", 0.38f }, { "slapTime", 115.0f }, { "slapFb", 0.25f }, { "verbType", 2 }, { "verbMix", 0.22f }, { "output", -4.7f } } },
            { "Front Porch",       { { "mic", 1 }, { "tube", 0.15f }, { "slap", 0.0f }, { "verbType", 1 }, { "verbMix", 0.12f }, { "verbDecay", 0.8f }, { "predelay", 15.0f }, { "opto", 0.3f }, { "output", 0.4f } } },
            { "Honky Tonk Spring", { { "mic", 3 }, { "tube", 0.4f }, { "slap", 0.3f }, { "slapTime", 130.0f }, { "verbType", 2 }, { "verbMix", 0.3f }, { "verbDecay", 2.0f }, { "output", -3.5f } } },
            { "Lonesome Ballad",   { { "verbType", 1 }, { "verbMix", 0.36f }, { "verbDecay", 3.4f }, { "predelay", 80.0f }, { "slap", 0.2f }, { "slapTime", 380.0f }, { "slapFb", 0.3f }, { "opto", 0.6f }, { "air", 0.5f }, { "output", -1.2f } } },
            { "Crooner",           { { "mic", 1 }, { "lowBoost", 0.5f }, { "opto", 0.6f }, { "tube", 0.3f }, { "verbType", 0 }, { "verbMix", 0.24f }, { "verbDecay", 1.6f }, { "slap", 0.0f }, { "output", -0.5f } } },
            { "Live Stage",        { { "mic", 3 }, { "gate", 0.5f }, { "fet", 0.4f }, { "opto", 0.4f }, { "slap", 0.12f }, { "verbMix", 0.1f }, { "verbDecay", 1.0f }, { "tape", 0.0f }, { "output", 0.0f } } },
        };
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        PL v;
        addC (v, "mic", "Mic", { "Clean", "Ribbon", "Condenser '67", "Dynamic", "Bullet" }, 2);
        addF (v, "hpf", "Low Cut", 30.0f, 300.0f, 90.0f, "Hz", 0.3f);
        addF (v, "gate", "Gate", 0.0f, 1.0f, 0.3f);
        addF (v, "tube", "Tube Drive", 0.0f, 1.0f, 0.25f);
        addF (v, "lowBoost", "Low", 0.0f, 1.0f, 0.2f);
        addF (v, "presence", "Presence", 0.0f, 1.0f, 0.4f);
        addF (v, "air", "Air", 0.0f, 1.0f, 0.3f);
        addF (v, "fet", "1176 Grab", 0.0f, 1.0f, 0.2f);
        addF (v, "deess", "De-Ess", 0.0f, 1.0f, 0.45f);
        addF (v, "opto", "LA-2A", 0.0f, 1.0f, 0.45f);
        addF (v, "tape", "Tape", 0.0f, 1.0f, 0.25f);
        addF (v, "double", "Double", 0.0f, 1.0f, 0.0f);
        addF (v, "width", "Width", 0.0f, 1.0f, 0.6f);
        addF (v, "slap", "Slap Mix", 0.0f, 1.0f, 0.2f);
        addF (v, "slapTime", "Slap Time", 60.0f, 450.0f, 120.0f, "ms", 0.3f);
        addF (v, "slapFb", "Slap Repeats", 0.0f, 0.9f, 0.1f);
        addC (v, "verbType", "Reverb", { "Plate", "Chamber", "Spring" }, 1);
        addF (v, "verbMix", "Reverb Mix", 0.0f, 1.0f, 0.2f);
        addF (v, "verbDecay", "Decay", 0.3f, 5.0f, 1.4f, "s", 0.3f);
        addF (v, "predelay", "Pre-Delay", 0.0f, 150.0f, 60.0f, "ms", 0.4f);
        addF (v, "output", "Output", -24.0f, 12.0f, 0.2f, "dB");
        TuneStage::addParams (v, false, false, false);   // off by default: every preset sounds exactly as before
        return { v.begin(), v.end() };
    }

    // ---- test hooks (offline harness only)
    float lastDeessDb = 0.0f, lastOptoDb = 0.0f, lastFetDb = 0.0f, lastGateDb = 0.0f;

    void prepareHost (double sampleRate, int) override { tune.prepare (sampleRate); }
    void processHost (float* const* ch, int nch, int n) override { bool h = false; tune.process (*this, ch, nch, n, h); }
    int extraLatency() const override { return tune.latency (*this); }

    void prepareCore (double sampleRate) override
    {
        sr = (float) sampleRate;
        for (auto* f : { &hp1, &hp2, &micA, &micB, &micC, &micD, &tubeDC, &pLow, &pDip, &pPres, &pAir, &hiSplit, &hiSplit2, &loSplit, &loSplit2, &tapeBump, &tapeLP,
                         &sendHP, &retLP, &retHP, &retR1, &retR2, &slapHP } ) f->reset();
        sib.reset();
        lastHpf = -1.0f; lastMic = -1; lastEq = -1.0f; lastTape = -1.0f; lastType = -1;
        gateEnv = gateGain = 0.0f; gateHold = 0;
        sibEnv = fullEnv = deGr = 0.0f;
        fetEnv = fetGr = 0.0f;
        optoEnv = optoGr = optoMem = 0.0f;
        dblL.prepare (sr, 8500.0f); dblR.prepare (sr, 8000.0f);
        slap.prepare (sr);
        pre.setSize ((int) (0.2f * sr));
        fdn.prepare (sr);
        springA.prepare (sr, 37.0f); springB.prepare (sr, 43.0f);
        tb::setHP (tubeDC, sr, 15.0f);
        tb::setHP (hiSplit, sr, 4500.0f); tb::setHP (hiSplit2, sr, 4500.0f); tb::setLP (loSplit, sr, 4500.0f); tb::setLP (loSplit2, sr, 4500.0f);
        tb::setHP (slapHP, sr, 180.0f);
    }

    void processCore (float* const* ch, int nch, int n) override
    {
        updateFilters();
        const int mic = (int) p ("mic");
        const float gate = p ("gate"), tube = p ("tube"), fet = p ("fet"), deess = p ("deess"), opto = p ("opto"), tape = p ("tape");
        const float dbl = p ("double"), width = p ("width");
        const float slapMix = p ("slap"), slapTime = p ("slapTime"), slapFb = p ("slapFb");
        const int type = (int) p ("verbType");
        const float vMix = p ("verbMix"), vDecay = p ("verbDecay"), preMs = p ("predelay");
        const float og = juce::Decibels::decibelsToGain (p ("output"));

        // gate: 1:3 downward expander below the threshold, 24 dB floor, hold so word endings aren't chopped
        const float gateThr = -82.0f + gate * 60.0f;
        // tube: small-signal gain stays 1 so the knob adds harmonics, not volume
        const float tg = 1.0f + tube * 6.0f, tbias = 0.55f * tube;
        const float tSlope = tg * (1.0f - std::tanh (tbias) * std::tanh (tbias));
        // 1176: drive into a fixed -14 dB threshold, 4:1 (8:1 + grit near the top); auto makeup at a -18 dB reference
        const float fetIn = fet * 20.0f, fetRatio = fet > 0.75f ? 8.0f : 4.0f;
        auto fetStatic = [&] (float lvl) { const float o = lvl - (-14.0f); return o > 0.0f ? o * (1.0f - 1.0f / fetRatio) : 0.0f; };
        const float fetMake = fet > 0.001f ? fetStatic (-15.0f + fetIn) : 0.0f;
        // LA-2A: peak reduction lowers the threshold, ~3:1 soft knee; makeup holds the -18 dB reference level
        const float optoThr = -6.0f - opto * 28.0f;
        auto optoStatic = [&] (float lvl)
        {
            const float o = lvl - optoThr, w = 12.0f;
            if (o <= -w * 0.5f) return 0.0f;
            if (o >= w * 0.5f) return o * (2.0f / 3.0f);
            const float k = o + w * 0.5f; return (2.0f / 3.0f) * k * k / (2.0f * w);
        };
        const float optoMake = opto > 0.001f ? optoStatic (-15.0f) : 0.0f;
        const float tapeK = 1.0f + tape * 2.2f;

        const float a1ms = tb::coef (0.001f, sr), a05 = tb::coef (0.0005f, sr), r40 = tb::coef (0.04f, sr), r60 = tb::coef (0.06f, sr);
        const float a10 = tb::coef (0.01f, sr), fetA = tb::coef (0.0004f, sr), fetR = tb::coef (0.09f, sr);
        const float gOpen = tb::coef (0.002f, sr), gClose = tb::coef (0.12f, sr);
        const float memUp = tb::coef (1.5f, sr), memDn = tb::coef (4.0f, sr);
        const int holdN = (int) (0.09f * sr);
        const float gateRms = tb::coef (0.008f, sr);

        for (int i = 0; i < n; ++i)
        {
            const float x0 = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
            float y = hp2.processSample (hp1.processSample (x0));

            // ---- gate
            {
                gateEnv += gateRms * (y * y - gateEnv);                    // RMS detector: noise peaks don't hold it open
                const float eDb = 0.5f * juce::Decibels::gainToDecibels (gateEnv, -240.0f);
                float target = 0.0f;
                if (eDb >= gateThr) gateHold = holdN;
                else if (gateHold > 0) --gateHold;
                else target = juce::jmax (-24.0f, (eDb - gateThr) * 2.0f);
                if (gate < 0.01f) target = 0.0f;
                gateGain += (target > gateGain ? gOpen : gClose) * (target - gateGain);
                lastGateDb = gateGain;
                y *= juce::Decibels::decibelsToGain (gateGain);
            }

            // ---- mic voice
            if (mic > 0)
            {
                y = micD.processSample (micC.processSample (micB.processSample (micA.processSample (y))));
                if (mic == 4) y = std::tanh (y * 5.0f) * 0.42f;   // bullet: cheap crystal element breaking up
            }

            // ---- tube preamp (asymmetric -> 2nd harmonic, then 3rd as it's pushed)
            if (tube > 0.001f)
                y = tubeDC.processSample ((std::tanh (tg * y + tbias) - std::tanh (tbias)) / tSlope);

            // ---- Pultec: low boost with the mud dip, presence, air
            y = pAir.processSample (pPres.processSample (pDip.processSample (pLow.processSample (y))));

            // ---- 1176
            if (fet > 0.001f)
            {
                const float a = std::abs (y);
                fetEnv += (a > fetEnv ? fetA : fetR) * (a - fetEnv);
                const float tgt = fetStatic (juce::Decibels::gainToDecibels (fetEnv, -120.0f) + fetIn);
                fetGr += (tgt > fetGr ? fetA : fetR) * (tgt - fetGr);
                lastFetDb = fetGr;
                y *= juce::Decibels::decibelsToGain (fetMake - fetGr);
                if (fet > 0.75f) { const float k = 1.0f + (fet - 0.75f) * 8.0f; y = std::tanh (y * k) / k; }
            }

            // ---- de-esser: split band, keyed on how much of the voice is sibilance (level independent)
            if (deess > 0.001f)
            {
                sib.process (y, 7000.0f, 1.4f, sr);
                const float s = std::abs (sib.bp), a = std::abs (y);
                sibEnv += (s > sibEnv ? a05 : r40) * (s - sibEnv);
                fullEnv += (a > fullEnv ? a1ms : r60) * (a - fullEnv);
                const float over = juce::Decibels::gainToDecibels (sibEnv / (fullEnv + 1.0e-6f), -120.0f) + 16.0f;
                const float tgt = juce::jlimit (0.0f, 18.0f, over * 1.8f) * deess;
                deGr += (tgt > deGr ? a05 : r40) * (tgt - deGr);
                lastDeessDb = deGr;
                // Linkwitz-Riley 4th-order crossover: low + high sum flat, so only the top band moves
                const float hi = hiSplit2.processSample (hiSplit.processSample (y));
                const float lo = loSplit2.processSample (loSplit.processSample (y));
                y = lo + hi * juce::Decibels::decibelsToGain (-deGr);
            }
            else { hiSplit2.processSample (hiSplit.processSample (y)); loSplit2.processSample (loSplit.processSample (y)); }

            // ---- LA-2A: 10 ms attack, two-stage release that slows the longer it's been working
            if (opto > 0.001f)
            {
                const float a = std::abs (y);
                optoEnv += (a > optoEnv ? a1ms : r40) * (a - optoEnv);
                const float tgt = optoStatic (juce::Decibels::gainToDecibels (optoEnv, -120.0f));
                optoMem += (optoGr > 3.0f ? memUp : memDn) * ((optoGr > 3.0f ? 1.0f : 0.0f) - optoMem);
                const float rel = tb::coef (0.06f + optoMem * 1.4f, sr);
                optoGr += (tgt > optoGr ? a10 : rel) * (tgt - optoGr);
                lastOptoDb = optoGr;
                y *= juce::Decibels::decibelsToGain (optoMake - optoGr);
            }

            // ---- tape: soft peaks, head bump, top rolled off
            if (tape > 0.001f)
                y = tapeLP.processSample (tapeBump.processSample (std::tanh (y * tapeK) / tapeK));

            // ---- ADT double: two slightly late, drifting copies placed left and right
            float L = y, R = y;
            if (dbl > 0.001f)
            {
                const float dl = dblL.process (y, 0.31f, 21.0f, 1.3f, 1.0f, 0.55f, 0.0f);
                const float dr = dblR.process (y, 0.23f, 29.0f, 1.6f, 1.0f, 0.55f, 0.37f);
                const float g = dbl * 0.75f, keep = 1.0f - dbl * 0.3f;
                L = y * keep + g * (dl * (0.5f + 0.5f * width) + dr * (0.5f - 0.5f * width));
                R = y * keep + g * (dr * (0.5f + 0.5f * width) + dl * (0.5f - 0.5f * width));
            }

            // ---- slapback: tape echo, mono, centred like the old records
            float echo = 0.0f;
            if (slapMix > 0.001f)
            {
                const float sIn = slapHP.processSample (y);
                echo = slap.process (sIn, slapTime, slapFb, 1.0f) - sIn;   // TapeEcho returns dry + echo; keep the echo
            }
            L += echo * slapMix * 1.3f; R += echo * slapMix * 1.3f;

            // ---- reverb send: voice + slap (the Sun trick: the echo goes into the room too)
            float vL = 0.0f, vR = 0.0f;
            if (vMix > 0.001f)
            {
                const float send = sendHP.processSample (y + echo * slapMix);
                pre.push (send);
                const float d = pre.read (juce::jmax (1.0f, preMs * 0.001f * sr));
                if (type == 0)          // EMT plate: bright, dense, quick build
                {
                    fdn.process (d, d, 0.3f, vDecay, 7500.0f, 0.25f, vL, vR);
                    vL *= 2.2f; vR *= 2.2f;
                }
                else if (type == 1)     // echo chamber: early reflections off concrete, darker, mid-forward bloom
                {
                    static const float tapMs[6] = { 7.1f, 12.9f, 19.3f, 26.7f, 33.1f, 44.3f };
                    static const float tapG[6] = { 0.55f, 0.45f, 0.4f, 0.33f, 0.28f, 0.22f };
                    float eL = 0.0f, eR = 0.0f;
                    for (int t = 0; t < 6; ++t)
                    {
                        const float v = pre.read (juce::jmax (1.0f, (preMs + tapMs[t]) * 0.001f * sr)) * tapG[t];
                        if (t & 1) eR += v; else eL += v;
                    }
                    fdn.process (d + eL * 0.5f, d + eR * 0.5f, 0.7f, vDecay, 3600.0f, 0.12f, vL, vR);
                    vL = (vL * 2.0f + eL * 0.6f); vR = (vR * 2.0f + eR * 0.6f);
                }
                else                    // spring: the amp-tank roadhouse sound, doubled tank
                {
                    const float sd = juce::jlimit (0.0f, 1.0f, (vDecay - 0.3f) / 3.0f);
                    const float a = springA.process (d, sd), b = springB.process (d, sd * 0.9f);
                    vL = (0.8f * a + 0.4f * b) * 2.4f; vR = (0.4f * a + 0.8f * b) * 2.4f;
                }
                vL = retHP.processSample (retLP.processSample (vL));
                vR = retR2.processSample (retR1.processSample (vR));
                const float m = 0.5f * (vL + vR), sd = 0.5f * (vL - vR) * (0.3f + width);
                vL = (m + sd) * vMix; vR = (m - sd) * vMix;
            }

            L += vL; R += vR;
            ch[0][i] = (nch > 1 ? L : 0.5f * (L + R)) * og;
            if (nch > 1) ch[1][i] = R * og;
        }
    }

private:
    void updateFilters()
    {
        const float hpf = p ("hpf");
        if (std::abs (hpf - lastHpf) > 0.5f)
        {
            lastHpf = hpf;
            tb::setHP (hp1, sr, hpf, 0.54f); tb::setHP (hp2, sr, hpf, 1.31f);   // 24 dB/oct Butterworth
        }
        const int mic = (int) p ("mic");
        if (mic != lastMic)
        {
            lastMic = mic;
            switch (mic)
            {
                case 1:  // ribbon: soft, rolled-off top, proximity warmth
                    tb::setLowShelf (micA, sr, 160.0f, 0.7f, 2.5f); tb::setHighShelf (micB, sr, 6500.0f, 0.6f, -4.0f);
                    tb::setLP (micC, sr, 13000.0f, 0.6f); tb::setPeak (micD, sr, 900.0f, 0.8f, 1.0f); break;
                case 2:  // '67 tube condenser: forward 5k, sheen up top, slight low-mid scoop
                    tb::setPeak (micA, sr, 5000.0f, 0.9f, 3.0f); tb::setHighShelf (micB, sr, 11000.0f, 0.7f, 2.0f);
                    tb::setPeak (micC, sr, 400.0f, 0.9f, -1.5f); tb::setLowShelf (micD, sr, 120.0f, 0.7f, 1.0f); break;
                case 3:  // dynamic: tight lows, presence peak, early top roll-off
                    tb::setHP (micA, sr, 110.0f, 0.7f); tb::setPeak (micB, sr, 4500.0f, 1.3f, 4.0f);
                    tb::setLP (micC, sr, 12500.0f, 0.7f); tb::setPeak (micD, sr, 250.0f, 1.0f, 1.0f); break;
                case 4:  // bullet: crystal/harp mic, telephone band with a honky 1.5k
                    tb::setHP (micA, sr, 420.0f, 1.0f); tb::setLP (micB, sr, 3300.0f, 1.2f);
                    tb::setPeak (micC, sr, 1500.0f, 1.2f, 6.0f); tb::setHP (micD, sr, 300.0f, 0.7f); break;
                default:
                    for (auto* f : { &micA, &micB, &micC, &micD }) tb::setPeak (*f, sr, 1000.0f, 1.0f, 0.0f);
            }
        }
        const float lo = p ("lowBoost"), pr = p ("presence"), ai = p ("air");
        const float eqKey = lo * 3.1f + pr * 7.3f + ai * 11.7f;
        if (std::abs (eqKey - lastEq) > 1.0e-4f)
        {
            lastEq = eqKey;
            tb::setLowShelf (pLow, sr, 100.0f, 0.6f, lo * 8.0f);
            tb::setPeak (pDip, sr, 320.0f, 0.9f, -lo * 3.0f);             // the Pultec "boost + attenuate" trick
            tb::setPeak (pPres, sr, 3800.0f, 0.8f, pr * 6.0f - 1.0f);
            tb::setHighShelf (pAir, sr, 10000.0f, 0.6f, ai * 8.0f);
        }
        const float tape = p ("tape");
        if (std::abs (tape - lastTape) > 1.0e-3f)
        {
            lastTape = tape;
            tb::setLowShelf (tapeBump, sr, 85.0f, 0.9f, tape * 2.5f);
            tb::setLP (tapeLP, sr, 20000.0f - tape * 9000.0f, 0.7f);
        }
        const int type = (int) p ("verbType");
        if (type != lastType)
        {
            lastType = type;
            const float hp = type == 0 ? 250.0f : type == 1 ? 350.0f : 300.0f;   // EQ'd sends, like every old studio did
            tb::setHP (sendHP, sr, hp);
            const float lp = type == 0 ? 9000.0f : type == 1 ? 5500.0f : 5000.0f;
            tb::setLP (retLP, sr, lp); tb::setLP (retR1, sr, lp);
            tb::setHP (retHP, sr, 150.0f); tb::setHP (retR2, sr, 150.0f);
        }
    }

    float sr = 48000.0f;
    tb::IIR hp1, hp2, micA, micB, micC, micD, tubeDC, pLow, pDip, pPres, pAir, hiSplit, hiSplit2, loSplit, loSplit2, tapeBump, tapeLP, sendHP, retLP, retHP, retR1, retR2, slapHP;
    tb::SVF sib;
    tb::ModDelay dblL, dblR;
    tb::TapeEcho slap;
    tb::Delay pre;
    tb::FDN fdn;
    tb::SpringTank springA, springB;
    TuneStage tune;
    float lastHpf = -1.0f, lastEq = -1.0f, lastTape = -1.0f; int lastMic = -1, lastType = -1;
    float gateEnv = 0.0f, gateGain = 0.0f; int gateHold = 0;
    float sibEnv = 0.0f, fullEnv = 0.0f, deGr = 0.0f;
    float fetEnv = 0.0f, fetGr = 0.0f;
    float optoEnv = 0.0f, optoGr = 0.0f, optoMem = 0.0f;
    float lastSlapIn = 0.0f;
};

#if ! TONE_NO_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoxProcessor(); }
#endif
