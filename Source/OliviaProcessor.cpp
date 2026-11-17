// OLIVIA DEAN VOX — soft, warm, close neo-soul / Motown vocal, as one plugin:
//   TUNE (natural pitch-centre correction) + in-key HARMONY voice
//   -> gate -> mic voice (C12 tube by default: she cut The Art of Loving on a C12)
//   -> Neve-style warmth -> SMOOTH (dynamic resonance tamer, the "soothe" job her live engineer uses)
//   -> de-esser -> LA-2A-style opto -> parallel "NY" compression (density without squash)
//   -> presence / air / tape -> double + harmony stack -> tape echo -> plate / room / chamber
#include "AllInOneBase.h"
#include "ToneBlocks.h"
#include "VoxTune.h"

class OliviaProcessor : public AllInOneBase
{
public:
    OliviaProcessor() : AllInOneBase (layout(), "OLIVIA DEAN VOX", "soft warm neo-soul vocal with natural tuning + harmony")
    {
        rows = {
            { { "TUNE  (natural pitch correction)", { { "tuneOn", "TUNE" }, { "tuneKey", "KEY" }, { "tuneScale", "SCALE" }, { "tuneSpeed", "SPEED" },
                  { "tuneHumanize", "HUMANIZE" }, { "tuneNatural", "VIBRATO" }, { "tuneFlex", "FLEX" }, { "tuneAmount", "AMOUNT" }, { "tuneRange", "VOICE" } } } },
            { { "MIC", { { "mic", "MIC" }, { "hpf", "LOW CUT" }, { "gate", "GATE" } } },
              { "NEVE", { { "warmth", "WARMTH" } } },
              { "SMOOTH", { { "smooth", "SMOOTH" } } },
              { "DE-ESS", { { "deess", "DE-ESS" } } },
              { "LA-2A", { { "opto", "PEAK RED." } } },
              { "PARALLEL", { { "parallel", "DENSITY" } } } },
            { { "TONE", { { "presence", "PRESENCE" }, { "air", "AIR" }, { "tape", "TAPE" } } },
              { "STACK", { { "harmony", "HARMONY" }, { "harmMix", "H. MIX" }, { "double", "DOUBLE" }, { "width", "WIDTH" } } } },
            { { "TAPE ECHO", { { "echo", "MIX" }, { "echoTime", "TIME" }, { "echoFb", "REPEATS" } } },
              { "REVERB", { { "verbType", "TYPE" }, { "verbMix", "MIX" }, { "verbDecay", "DECAY" }, { "predelay", "PRE-DLY" } } },
              { "OUT", { { "output", "OUTPUT" } } } },
        };
        presets = {
            { "Pillow Soft",      { { "output", -0.2f } } },
            { "Neo-Soul Stack",   { { "harmony", 1 }, { "harmMix", 0.4f }, { "double", 0.45f }, { "width", 0.85f }, { "verbMix", 0.24f }, { "output", -0.3f } } },
            { "Sade Room",        { { "verbType", 1 }, { "verbMix", 0.26f }, { "verbDecay", 0.9f }, { "predelay", 12.0f }, { "warmth", 0.55f }, { "air", 0.25f }, { "smooth", 0.5f }, { "output", -0.2f } } },
            { "Motown Plate",     { { "mic", 2 }, { "tape", 0.5f }, { "echo", 0.22f }, { "echoTime", 125.0f }, { "echoFb", 0.1f }, { "verbMix", 0.3f }, { "verbDecay", 1.8f }, { "parallel", 0.45f }, { "output", -1.2f } } },
            { "Bossa Close",      { { "mic", 3 }, { "verbType", 1 }, { "verbMix", 0.12f }, { "verbDecay", 0.7f }, { "predelay", 8.0f }, { "opto", 0.35f }, { "parallel", 0.2f }, { "output", -0.7f } } },
            { "Ballad Hall",      { { "verbType", 2 }, { "verbMix", 0.34f }, { "verbDecay", 3.0f }, { "predelay", 75.0f }, { "echo", 0.16f }, { "echoTime", 420.0f }, { "echoFb", 0.32f }, { "air", 0.55f }, { "output", -0.9f } } },
            { "Live Mic",         { { "mic", 4 }, { "gate", 0.45f }, { "smooth", 0.65f }, { "parallel", 0.25f }, { "verbMix", 0.14f }, { "verbDecay", 1.1f }, { "tape", 0.0f }, { "output", -0.3f } } },
            { "Ad-Lib Throw",     { { "echo", 0.35f }, { "echoTime", 375.0f }, { "echoFb", 0.42f }, { "verbMix", 0.32f }, { "verbDecay", 2.4f }, { "double", 0.25f }, { "output", -1.8f } } },
            { "Tape Soul",        { { "mic", 2 }, { "tape", 0.7f }, { "warmth", 0.65f }, { "air", 0.15f }, { "verbType", 2 }, { "verbMix", 0.22f }, { "echo", 0.15f }, { "echoTime", 140.0f }, { "output", -0.6f } } },
            { "Harmony Wash",     { { "harmony", 2 }, { "harmMix", 0.5f }, { "double", 0.6f }, { "width", 1.0f }, { "verbMix", 0.32f }, { "verbDecay", 2.2f }, { "output", -2.2f } } },
            { "Dry & Tuned",      { { "verbMix", 0.0f }, { "echo", 0.0f }, { "double", 0.0f }, { "tuneSpeed", 20.0f }, { "output", 0.1f } } },
            { "Tune Off",         { { "tuneOn", 0 }, { "output", -0.4f } } },
        };
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        PL v;
        addC (v, "mic", "Mic", { "Clean", "C12 Tube", "47 FET", "Ribbon", "Live Dynamic" }, 1);
        addF (v, "hpf", "Low Cut", 30.0f, 300.0f, 100.0f, "Hz", 0.3f);
        addF (v, "gate", "Gate", 0.0f, 1.0f, 0.3f);
        addF (v, "warmth", "Warmth", 0.0f, 1.0f, 0.35f);
        addF (v, "smooth", "Smooth", 0.0f, 1.0f, 0.4f);
        addF (v, "deess", "De-Ess", 0.0f, 1.0f, 0.5f);
        addF (v, "opto", "LA-2A", 0.0f, 1.0f, 0.5f);
        addF (v, "parallel", "Density", 0.0f, 1.0f, 0.3f);
        addF (v, "presence", "Presence", 0.0f, 1.0f, 0.35f);
        addF (v, "air", "Air", 0.0f, 1.0f, 0.4f);
        addF (v, "tape", "Tape", 0.0f, 1.0f, 0.25f);
        addF (v, "double", "Double", 0.0f, 1.0f, 0.0f);
        addF (v, "width", "Width", 0.0f, 1.0f, 0.7f);
        addF (v, "echo", "Echo Mix", 0.0f, 1.0f, 0.0f);
        addF (v, "echoTime", "Echo Time", 60.0f, 700.0f, 250.0f, "ms", 0.3f);
        addF (v, "echoFb", "Echo Repeats", 0.0f, 0.9f, 0.25f);
        addC (v, "verbType", "Reverb", { "Plate", "Room", "Chamber" }, 0);
        addF (v, "verbMix", "Reverb Mix", 0.0f, 1.0f, 0.2f);
        addF (v, "verbDecay", "Decay", 0.3f, 5.0f, 1.6f, "s", 0.3f);
        addF (v, "predelay", "Pre-Delay", 0.0f, 150.0f, 40.0f, "ms", 0.4f);
        addF (v, "output", "Output", -24.0f, 12.0f, -0.2f, "dB");
        TuneStage::addParams (v, true, true, true);   // high voice, tune ON, with harmony
        return { v.begin(), v.end() };
    }

    float lastSmoothDb = 0.0f, lastDeessDb = 0.0f, lastOptoDb = 0.0f;   // test hooks

    void prepareHost (double sampleRate, int) override { tune.prepare (sampleRate); }
    void processHost (float* const* ch, int nch, int n) override { tune.process (*this, ch, nch, n, harmPresent); }
    int extraLatency() const override { return tune.latency (*this); }

    void prepareCore (double sampleRate) override
    {
        sr = (float) sampleRate;
        for (auto* f : allFilters()) f->reset();
        for (auto& b : band) b.reset();
        for (auto& e : bandEnv) e = 0.0f;
        for (auto& g : bandGr) g = 0.0f;
        for (auto& g : bandSlow) g = 0.0f;
        fullFast = fullSlow = 0.0f;
        sib.reset();
        lastHpf = -1.0f; lastMic = -1; lastEq = -1.0f; lastType = -1;
        gateEnv = gateGain = 0.0f; gateHold = 0;
        sibEnv = fullEnv = deGr = 0.0f; optoEnv = optoGr = optoMem = 0.0f; parEnv = parGr = 0.0f;
        dblL.prepare (sr, 9000.0f); dblR.prepare (sr, 8500.0f);
        echo.prepare (sr);
        pre.setSize ((int) (0.2f * sr));
        harmDelay.setSize ((int) (0.05f * sr));
        fdn.prepare (sr);
        tb::setHP (satDC, sr, 15.0f); tb::setHP (hSatDC, sr, 15.0f);
        tb::setHP (hiA, sr, 5500.0f); tb::setHP (hiB, sr, 5500.0f); tb::setLP (loA, sr, 5500.0f); tb::setLP (loB, sr, 5500.0f);
        tb::setHP (echoHP, sr, 220.0f);
        tb::setLP (hLP, sr, 8500.0f);
    }

    void processCore (float* const* ch, int nch, int n) override
    {
        updateFilters();
        const float gate = p ("gate"), warmth = p ("warmth"), smooth = p ("smooth"), deess = p ("deess"), opto = p ("opto"), par = p ("parallel");
        const float tape = p ("tape"), dbl = p ("double"), width = p ("width");
        const float eMix = p ("echo"), eTime = p ("echoTime"), eFb = p ("echoFb");
        const int type = (int) p ("verbType");
        const float vMix = p ("verbMix"), vDecay = p ("verbDecay"), preMs = p ("predelay");
        const float hMix = harmPresent ? p ("harmMix") : 0.0f;
        const float og = juce::Decibels::decibelsToGain (p ("output"));

        const float gateThr = -82.0f + gate * 60.0f;
        const float wg = 1.0f + warmth * 4.0f, wb = 0.4f * warmth;
        const float wSlope = wg * (1.0f - std::tanh (wb) * std::tanh (wb));
        const float optoThr = -6.0f - opto * 28.0f;
        auto optoStatic = [&] (float lvl)
        {
            const float o = lvl - optoThr, w = 12.0f;
            if (o <= -w * 0.5f) return 0.0f;
            if (o >= w * 0.5f) return o * (2.0f / 3.0f);
            const float k = o + w * 0.5f; return (2.0f / 3.0f) * k * k / (2.0f * w);
        };
        const float optoMake = opto > 0.001f ? optoStatic (-15.0f) : 0.0f;
        auto parStatic = [] (float lvl) { const float o = lvl + 32.0f; return o > 0.0f ? o * (1.0f - 1.0f / 8.0f) : 0.0f; };
        const float parMake = parStatic (-15.0f);
        const float tapeK = 1.0f + tape * 2.0f;

        const float a05 = tb::coef (0.0005f, sr), a1 = tb::coef (0.001f, sr), a2 = tb::coef (0.002f, sr), r40 = tb::coef (0.04f, sr), r60 = tb::coef (0.06f, sr);
        const float a10 = tb::coef (0.01f, sr), r80 = tb::coef (0.08f, sr);
        const float gOpen = tb::coef (0.002f, sr), gClose = tb::coef (0.12f, sr), gateRms = tb::coef (0.008f, sr);
        const float memUp = tb::coef (1.5f, sr), memDn = tb::coef (4.0f, sr);
        const int holdN = (int) (0.09f * sr);
        const float slowC = tb::coef (1.5f, sr);
        static const float bandHz[12] = { 1400.0f, 1658.0f, 1963.0f, 2324.0f, 2752.0f, 3258.0f, 3858.0f, 4568.0f, 5409.0f, 6404.0f, 7583.0f, 8979.0f };

        for (int i = 0; i < n; ++i)
        {
            const float x0 = harmPresent || nch < 2 ? ch[0][i] : 0.5f * (ch[0][i] + ch[1][i]);
            float y = hp2.processSample (hp1.processSample (x0));
            float h = harmPresent && nch > 1 ? hhp2.processSample (hhp1.processSample (ch[1][i])) : 0.0f;

            // ---- gate (RMS detector on the lead)
            gateEnv += gateRms * (y * y - gateEnv);
            {
                const float eDb = 0.5f * juce::Decibels::gainToDecibels (gateEnv, -240.0f);
                float target = 0.0f;
                if (eDb >= gateThr) gateHold = holdN; else if (gateHold > 0) --gateHold; else target = juce::jmax (-24.0f, (eDb - gateThr) * 2.0f);
                if (gate < 0.01f) target = 0.0f;
                gateGain += (target > gateGain ? gOpen : gClose) * (target - gateGain);
            }
            float dyn = juce::Decibels::decibelsToGain (gateGain);   // dynamic gain the harmony follows
            y *= dyn;

            // ---- mic + Neve warmth
            y = micD.processSample (micC.processSample (micB.processSample (micA.processSample (y))));
            if (warmth > 0.001f) y = satDC.processSample ((std::tanh (wg * y + wb) - std::tanh (wb)) / wSlope);
            y = neveLow.processSample (y);
            if (harmPresent)
            {
                h = hmD.processSample (hmC.processSample (hmB.processSample (hmA.processSample (h))));
                if (warmth > 0.001f) h = hSatDC.processSample ((std::tanh (wg * h + wb) - std::tanh (wb)) / wSlope);
                h = hLP.processSample (h);   // harmonies sit a step behind the lead
            }

            // ---- SMOOTH: dynamic resonance tamer. A band gets pulled down when it jumps above ITS OWN usual level
            //      by more than the voice as a whole does (harsh ringing on belted notes), or when it sticks out
            //      above both neighbours (a steady whistle). Cuts are momentary and only where it rings.
            {
                const float a = std::abs (y);
                fullFast += (a > fullFast ? a2 : r60) * (a - fullFast);
                fullSlow += slowC * (fullFast - fullSlow);
            }
            if (smooth > 0.001f)
            {
                constexpr int NB = 12;
                float bp[NB];
                for (int b = 0; b < NB; ++b)
                {
                    band[b].process (y, bandHz[b], 4.5f, sr);
                    bp[b] = band[b].bp * (1.0f / 4.5f);          // unity gain at the centre
                    const float a = std::abs (bp[b]);
                    bandEnv[b] += (a > bandEnv[b] ? a2 : r60) * (a - bandEnv[b]);
                    bandSlow[b] += slowC * (bandEnv[b] - bandSlow[b]);
                }
                const float fullJump = juce::Decibels::gainToDecibels ((fullFast + 1.0e-7f) / (fullSlow + 1.0e-7f), -60.0f);
                float cut = 0.0f, maxGr = 0.0f;
                for (int b = 0; b < NB; ++b)
                {
                    // smooth spectral reference: the two bands either side (a narrow ring stands out; a formant doesn't)
                    float ref = 0.0f; int cnt = 0;
                    for (int d = -2; d <= 2; ++d) if (d != 0 && b + d >= 0 && b + d < NB) { ref += bandEnv[b + d]; ++cnt; }
                    ref /= (float) cnt;
                    const float nbr = juce::Decibels::gainToDecibels ((bandEnv[b] + 1.0e-7f) / (ref + 1.0e-7f), -60.0f) - 4.0f;
                    const float self = juce::Decibels::gainToDecibels ((bandEnv[b] + 1.0e-7f) / (bandSlow[b] + 1.0e-7f), -60.0f) - fullJump - 2.0f;
                    const float over = juce::jmax (nbr, self);
                    const float tgt = smooth * juce::jlimit (0.0f, 12.0f, over * 1.6f);
                    bandGr[b] += (tgt > bandGr[b] ? a2 : r60) * (tgt - bandGr[b]);
                    cut += bp[b] * (1.0f - juce::Decibels::decibelsToGain (-bandGr[b]));
                    maxGr = juce::jmax (maxGr, bandGr[b]);
                }
                y -= cut;
                lastSmoothDb = maxGr;
            }

            // ---- de-esser (LR4 split at 5.5 kHz, keyed on sibilance share of the voice)
            {
                const float hi = hiB.processSample (hiA.processSample (y)), lo = loB.processSample (loA.processSample (y));
                if (deess > 0.001f)
                {
                    sib.process (y, 7500.0f, 1.4f, sr);
                    const float s = std::abs (sib.bp), a = std::abs (y);
                    sibEnv += (s > sibEnv ? a05 : r40) * (s - sibEnv);
                    fullEnv += (a > fullEnv ? a1 : r60) * (a - fullEnv);
                    const float over = juce::Decibels::gainToDecibels (sibEnv / (fullEnv + 1.0e-6f), -120.0f) + 16.0f;
                    const float tgt = juce::jlimit (0.0f, 18.0f, over * 1.8f) * deess;
                    deGr += (tgt > deGr ? a05 : r40) * (tgt - deGr);
                    lastDeessDb = deGr;
                    y = lo + hi * juce::Decibels::decibelsToGain (-deGr);
                }
            }

            // ---- LA-2A
            if (opto > 0.001f)
            {
                const float a = std::abs (y);
                optoEnv += (a > optoEnv ? a1 : r40) * (a - optoEnv);
                const float tgt = optoStatic (juce::Decibels::gainToDecibels (optoEnv, -120.0f));
                optoMem += (optoGr > 3.0f ? memUp : memDn) * ((optoGr > 3.0f ? 1.0f : 0.0f) - optoMem);
                optoGr += (tgt > optoGr ? a10 : tb::coef (0.06f + optoMem * 1.4f, sr)) * (tgt - optoGr);
                lastOptoDb = optoGr;
                const float g = juce::Decibels::decibelsToGain (optoMake - optoGr);
                y *= g; dyn *= g;
            }

            // ---- parallel compression: a squashed copy tucked underneath = density, the transients stay
            if (par > 0.001f)
            {
                const float a = std::abs (y);
                parEnv += (a > parEnv ? a05 : r80) * (a - parEnv);
                const float tgt = parStatic (juce::Decibels::gainToDecibels (parEnv, -120.0f));
                parGr += (tgt > parGr ? a05 : r80) * (tgt - parGr);
                const float g = juce::Decibels::decibelsToGain (parMake - parGr);
                const float mixG = 1.0f + par * 0.6f * g;   // dry + compressed copy
                y = y * (1.0f / (1.0f + par * 0.6f)) * mixG;
            }

            // ---- tone + tape
            y = air.processSample (pres.processSample (y));
            if (tape > 0.001f) y = tapeLP.processSample (tapeBump.processSample (std::tanh (y * tapeK) / tapeK));
            if (harmPresent) h = air2.processSample (pres2.processSample (h)) * dyn;

            // ---- stack: ADT double + harmony (harmony spread across the stereo field)
            float L = y, R = y;
            if (dbl > 0.001f)
            {
                const float dl = dblL.process (y, 0.29f, 19.0f, 1.2f, 1.0f, 0.55f, 0.0f);
                const float dr = dblR.process (y, 0.21f, 27.0f, 1.5f, 1.0f, 0.55f, 0.37f);
                const float g = dbl * 0.7f, keep = 1.0f - dbl * 0.3f;
                L = y * keep + g * (dl * (0.5f + 0.5f * width) + dr * (0.5f - 0.5f * width));
                R = y * keep + g * (dr * (0.5f + 0.5f * width) + dl * (0.5f - 0.5f * width));
            }
            float hs = 0.0f;
            if (harmPresent)
            {
                harmDelay.push (h);
                const float hd = harmDelay.read (0.013f * sr);       // a second "take" of the harmony, 13 ms late
                const float m = 0.5f * (h + hd), sd = 0.5f * (h - hd) * width;
                L += (m + sd) * hMix; R += (m - sd) * hMix;
                hs = h * hMix;
            }

            // ---- tape echo
            float e = 0.0f;
            if (eMix > 0.001f)
            {
                const float ein = echoHP.processSample (y + hs * 0.5f);
                e = echo.process (ein, eTime, eFb, 1.0f) - ein;
                L += e * eMix * 1.2f; R += e * eMix * 1.2f;
            }

            // ---- reverb
            if (vMix > 0.001f)
            {
                const float send = sendHP.processSample (y + hs + e * eMix);
                pre.push (send);
                const float d = pre.read (juce::jmax (1.0f, preMs * 0.001f * sr));
                float vL = 0.0f, vR = 0.0f;
                if (type == 0)
                {
                    fdn.process (d, d, 0.3f, vDecay, 8500.0f, 0.25f, vL, vR);
                    vL *= 2.2f; vR *= 2.2f;
                }
                else
                {
                    const bool room = type == 1;
                    static const float tapRoom[6] = { 2.9f, 5.3f, 7.7f, 10.1f, 13.3f, 17.9f };
                    static const float tapCh[6]   = { 7.1f, 12.9f, 19.3f, 26.7f, 33.1f, 44.3f };
                    static const float tapG[6] = { 0.55f, 0.45f, 0.4f, 0.33f, 0.28f, 0.22f };
                    float eL = 0.0f, eR = 0.0f;
                    for (int t = 0; t < 6; ++t)
                    {
                        const float v = pre.read (juce::jmax (1.0f, (preMs + (room ? tapRoom[t] : tapCh[t])) * 0.001f * sr)) * tapG[t];
                        if (t & 1) eR += v; else eL += v;
                    }
                    fdn.process (d + eL * 0.5f, d + eR * 0.5f, room ? 0.12f : 0.7f, room ? vDecay * 0.6f : vDecay,
                                 room ? 5500.0f : 3600.0f, room ? 0.05f : 0.12f, vL, vR);
                    vL = vL * 2.0f + eL * (room ? 0.9f : 0.6f); vR = vR * 2.0f + eR * (room ? 0.9f : 0.6f);
                }
                vL = retHP.processSample (retLP.processSample (vL));
                vR = retR2.processSample (retR1.processSample (vR));
                const float m = 0.5f * (vL + vR), sd = 0.5f * (vL - vR) * (0.3f + width);
                L += (m + sd) * vMix; R += (m - sd) * vMix;
            }

            ch[0][i] = (nch > 1 ? L : 0.5f * (L + R)) * og;
            if (nch > 1) ch[1][i] = R * og;
        }
    }

private:
    std::vector<tb::IIR*> allFilters()
    {
        return { &hp1, &hp2, &hhp1, &hhp2, &micA, &micB, &micC, &micD, &hmA, &hmB, &hmC, &hmD, &satDC, &hSatDC, &neveLow, &hLP,
                 &hiA, &hiB, &loA, &loB, &pres, &air, &pres2, &air2, &tapeBump, &tapeLP, &echoHP, &sendHP, &retLP, &retHP, &retR1, &retR2 };
    }
    void updateFilters()
    {
        const float hpf = p ("hpf");
        if (std::abs (hpf - lastHpf) > 0.5f)
        {
            lastHpf = hpf;
            tb::setHP (hp1, sr, hpf, 0.54f); tb::setHP (hp2, sr, hpf, 1.31f);
            tb::setHP (hhp1, sr, hpf * 1.3f, 0.54f); tb::setHP (hhp2, sr, hpf * 1.3f, 1.31f);
        }
        const int mic = (int) p ("mic");
        if (mic != lastMic)
        {
            lastMic = mic;
            auto setMic = [&] (tb::IIR& A, tb::IIR& B, tb::IIR& C, tb::IIR& D)
            {
                switch (mic)
                {
                    case 1:  // C12 tube: silky open top, a touch of chest, smooth upper mids
                        tb::setPeak (A, sr, 9500.0f, 0.8f, 3.0f); tb::setHighShelf (B, sr, 14000.0f, 0.7f, 1.5f);
                        tb::setPeak (C, sr, 3500.0f, 1.2f, -1.0f); tb::setLowShelf (D, sr, 200.0f, 0.7f, 1.0f); break;
                    case 2:  // 47 FET: thick low-mids, forward 4-5k
                        tb::setLowShelf (A, sr, 150.0f, 0.7f, 2.0f); tb::setPeak (B, sr, 4500.0f, 1.0f, 2.5f);
                        tb::setPeak (C, sr, 700.0f, 0.8f, 0.8f); tb::setLP (D, sr, 16000.0f, 0.7f); break;
                    case 3:  // ribbon: dark, smooth, close
                        tb::setLowShelf (A, sr, 160.0f, 0.7f, 2.0f); tb::setHighShelf (B, sr, 6500.0f, 0.6f, -4.0f);
                        tb::setLP (C, sr, 13000.0f, 0.6f); tb::setPeak (D, sr, 900.0f, 0.8f, 1.0f); break;
                    case 4:  // live dynamic (stage 58): proximity, presence bump, rolled top
                        tb::setHP (A, sr, 110.0f, 0.7f); tb::setPeak (B, sr, 5000.0f, 1.3f, 4.0f);
                        tb::setPeak (C, sr, 160.0f, 1.0f, 2.0f); tb::setLP (D, sr, 11500.0f, 0.7f); break;
                    default:
                        for (auto* f : { &A, &B, &C, &D }) tb::setPeak (*f, sr, 1000.0f, 1.0f, 0.0f);
                }
            };
            setMic (micA, micB, micC, micD); setMic (hmA, hmB, hmC, hmD);
        }
        const float w = p ("warmth"), pr = p ("presence"), ai = p ("air"), tape = p ("tape");
        const float key = w * 3.1f + pr * 7.3f + ai * 11.7f + tape * 17.9f;
        if (std::abs (key - lastEq) > 1.0e-4f)
        {
            lastEq = key;
            tb::setLowShelf (neveLow, sr, 110.0f, 0.7f, w * 3.0f);
            tb::setPeak (pres, sr, 3200.0f, 0.8f, pr * 5.0f - 1.0f); tb::setPeak (pres2, sr, 3200.0f, 0.8f, pr * 5.0f - 1.0f);
            tb::setHighShelf (air, sr, 12000.0f, 0.6f, ai * 7.0f); tb::setHighShelf (air2, sr, 12000.0f, 0.6f, ai * 4.0f);
            tb::setLowShelf (tapeBump, sr, 85.0f, 0.9f, tape * 2.0f);
            tb::setLP (tapeLP, sr, 20000.0f - tape * 8000.0f, 0.7f);
        }
        const int type = (int) p ("verbType");
        if (type != lastType)
        {
            lastType = type;
            tb::setHP (sendHP, sr, type == 1 ? 200.0f : 300.0f);
            const float lp = type == 0 ? 9500.0f : type == 1 ? 7000.0f : 5500.0f;
            tb::setLP (retLP, sr, lp); tb::setLP (retR1, sr, lp);
            tb::setHP (retHP, sr, 150.0f); tb::setHP (retR2, sr, 150.0f);
        }
    }

    float sr = 48000.0f;
    TuneStage tune; bool harmPresent = false;
    tb::IIR hp1, hp2, hhp1, hhp2, micA, micB, micC, micD, hmA, hmB, hmC, hmD, satDC, hSatDC, neveLow, hLP,
            hiA, hiB, loA, loB, pres, air, pres2, air2, tapeBump, tapeLP, echoHP, sendHP, retLP, retHP, retR1, retR2;
    tb::SVF band[12], sib;
    float bandEnv[12] = {}, bandGr[12] = {}, bandSlow[12] = {}, fullFast = 0.0f, fullSlow = 0.0f;
    tb::ModDelay dblL, dblR;
    tb::TapeEcho echo;
    tb::Delay pre, harmDelay;
    tb::FDN fdn;
    float lastHpf = -1.0f, lastEq = -1.0f; int lastMic = -1, lastType = -1;
    float gateEnv = 0.0f, gateGain = 0.0f; int gateHold = 0;
    float sibEnv = 0.0f, fullEnv = 0.0f, deGr = 0.0f, optoEnv = 0.0f, optoGr = 0.0f, optoMem = 0.0f, parEnv = 0.0f, parGr = 0.0f;
};

#if ! TONE_NO_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OliviaProcessor(); }
#endif
