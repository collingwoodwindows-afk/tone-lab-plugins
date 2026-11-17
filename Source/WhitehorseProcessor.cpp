// WHITEHORSE — Luke Doucet's rig behind a Gretsch White Falcon (Filter'Trons + Bigsby: the real guitar does that part):
//   clean boost (his one pedal) -> amp
//   -> Victoria Reverberato (blackface-Twin spring reverb + brownface harmonic vibrato; placed after the amp so the
//      reverb tail stays clean instead of being re-distorted)
//   -> little '59 Gibson combo driven hard (or the Blackface Deluxe from the records) -> Danelectro-style stutter trem
//   -> slap echo -> room mic.
#include "AllInOneBase.h"
#include "ToneBlocks.h"

class WhitehorseProcessor : public AllInOneBase
{
public:
    WhitehorseProcessor() : AllInOneBase (layout(), "WHITEHORSE", "White Falcon rig: clean boost / Reverberato / little Gibson")
    {
        rows = {
            { { "CLEAN BOOST", { { "boostOn", "BOOST" }, { "boost", "LEVEL" }, { "boostBright", "BRIGHT" } } },
              { "STUTTER TREM", { { "danoOn", "TREM" }, { "danoRate", "SPEED" }, { "danoDepth", "DEPTH" } } } },
            { { "REVERBERATO", { { "springMix", "REVERB" }, { "dwell", "DWELL" }, { "springTone", "TONE" },
                                 { "vibOn", "VIBRATO" }, { "vibRate", "SPEED" }, { "vibDepth", "INTENSITY" } } } },
            { { "AMP", { { "ampType", "AMP" }, { "ampVol", "VOLUME" }, { "ampBass", "BASS" }, { "ampTreble", "TREBLE" } } },
              { "STUDIO", { { "echo", "SLAP" }, { "echoTime", "TIME" }, { "echoFb", "REPEATS" }, { "room", "ROOM" } } },
              { "OUT", { { "output", "OUTPUT" } } } },
        };
        presets = {
            { "Falcon & Gibson",   { { "output", -0.8f } } },
            { "Gibson Cranked",    { { "boost", 0.85f }, { "ampVol", 0.8f }, { "springMix", 0.25f }, { "room", 0.2f }, { "output", 0.4f } } },
            { "Clean Gibson",      { { "boostOn", 0 }, { "ampVol", 0.3f }, { "springMix", 0.3f }, { "output", 2.3f } } },
            { "Reverberato Drip",  { { "springMix", 0.7f }, { "dwell", 0.75f }, { "ampVol", 0.4f }, { "output", -3.4f } } },
            { "Harmonic Pulse",    { { "vibOn", 1 }, { "vibRate", 3.5f }, { "vibDepth", 0.75f }, { "springMix", 0.4f }, { "output", -0.3f } } },
            { "Dano Stutter",      { { "danoOn", 1 }, { "danoRate", 8.0f }, { "danoDepth", 0.95f }, { "springMix", 0.3f }, { "output", -1.2f } } },
            { "Deluxe Record",     { { "ampType", 1 }, { "ampVol", 0.5f }, { "springMix", 0.4f }, { "room", 0.3f }, { "output", -1.1f } } },
            { "Slapback Twang",    { { "echo", 0.38f }, { "echoTime", 115.0f }, { "echoFb", 0.1f }, { "springMix", 0.25f }, { "boostBright", 0.6f }, { "output", -1.1f } } },
            { "Spaghetti Western", { { "springMix", 0.65f }, { "vibOn", 1 }, { "vibRate", 2.4f }, { "vibDepth", 0.5f }, { "echo", 0.25f }, { "echoTime", 380.0f }, { "echoFb", 0.32f }, { "output", -1.5f } } },
            { "Desert Night",      { { "ampVol", 0.4f }, { "room", 0.45f }, { "echo", 0.18f }, { "echoTime", 450.0f }, { "echoFb", 0.25f }, { "vibOn", 1 }, { "vibRate", 2.0f }, { "vibDepth", 0.3f }, { "output", -2.5f } } },
            { "Duet Ballad",       { { "boostOn", 0 }, { "ampVol", 0.32f }, { "springMix", 0.45f }, { "vibOn", 1 }, { "vibRate", 2.8f }, { "vibDepth", 0.25f }, { "room", 0.25f }, { "output", 1.9f } } },
        };
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        PL v;
        addB (v, "boostOn", "Boost", true);
        addF (v, "boost", "Boost Level", 0.0f, 1.0f, 0.55f);
        addF (v, "boostBright", "Bright", 0.0f, 1.0f, 0.3f);
        addB (v, "danoOn", "Stutter Trem", false);
        addF (v, "danoRate", "Trem Speed", 2.0f, 14.0f, 7.0f, "Hz", 0.4f);
        addF (v, "danoDepth", "Trem Depth", 0.0f, 1.0f, 0.8f);
        addF (v, "springMix", "Reverb", 0.0f, 1.0f, 0.35f);
        addF (v, "dwell", "Dwell", 0.0f, 1.0f, 0.5f);
        addF (v, "springTone", "Reverb Tone", 0.0f, 1.0f, 0.5f);
        addB (v, "vibOn", "Vibrato", false);
        addF (v, "vibRate", "Vibrato Speed", 0.8f, 9.0f, 3.5f, "Hz", 0.35f);
        addF (v, "vibDepth", "Intensity", 0.0f, 1.0f, 0.6f);
        addC (v, "ampType", "Amp", { "'59 Gibson", "Blackface Deluxe" }, 0);
        addF (v, "ampVol", "Volume", 0.0f, 1.0f, 0.55f);
        addF (v, "ampBass", "Bass", 0.0f, 1.0f, 0.45f);
        addF (v, "ampTreble", "Treble", 0.0f, 1.0f, 0.55f);
        addF (v, "echo", "Slap", 0.0f, 1.0f, 0.0f);
        addF (v, "echoTime", "Echo Time", 60.0f, 700.0f, 120.0f, "ms", 0.3f);
        addF (v, "echoFb", "Repeats", 0.0f, 0.9f, 0.15f);
        addF (v, "room", "Room", 0.0f, 1.0f, 0.15f);
        addF (v, "output", "Output", -24.0f, 12.0f, -0.9f, "dB");
        return { v.begin(), v.end() };
    }

    void prepareCore (double sampleRate) override
    {
        sr = (float) sampleRate;
        amp.prepare (sr); echo.prepare (sr);
        springA.prepare (sr, 33.0f); springB.prepare (sr, 41.0f);
        fdn.prepare (sr);
        for (auto* f : { &inHP, &boostShelf, &boostDC, &vibSplit, &dwellHP, &wetLP, &roomHP, &roomLP, &roomR1, &roomR2 }) f->reset();
        tb::setHP (inHP, sr, 35.0f); tb::setHP (boostDC, sr, 20.0f); tb::setHP (dwellHP, sr, 180.0f);
        tb::setLP (vibSplit, sr, 700.0f);
        tb::setHP (roomHP, sr, 150.0f); tb::setLP (roomLP, sr, 6000.0f); tb::setHP (roomR1, sr, 150.0f); tb::setLP (roomR2, sr, 6000.0f);
        danoPh = vibPh = 0.0f; lastBright = lastTone = -1.0f;
    }

    void processCore (float* const* ch, int nch, int n) override
    {
        const float bright = p ("boostBright"), tone = p ("springTone");
        if (std::abs (bright - lastBright) > 1.0e-3f) { lastBright = bright; tb::setHighShelf (boostShelf, sr, 2500.0f, 0.7f, bright * 6.0f); }
        if (std::abs (tone - lastTone) > 1.0e-3f) { lastTone = tone; tb::setLP (wetLP, sr, 2500.0f + tone * 5000.0f); }
        const int at = (int) p ("ampType");
        amp.setup (at == 0 ? tb::gibsonGA18 : tb::blackfaceDeluxe, p ("ampBass"), p ("ampTreble"), p ("ampVol"));

        const bool boostOn = on ("boostOn"), dano = on ("danoOn"), vib = on ("vibOn");
        const float bGain = juce::Decibels::decibelsToGain (p ("boost") * 18.0f);
        const float dRate = p ("danoRate"), dDepth = p ("danoDepth");
        const float sMix = p ("springMix"), dwell = p ("dwell");
        const float vRate = p ("vibRate"), vDepth = p ("vibDepth");
        const float vol = p ("ampVol");
        const float eMix = p ("echo"), eTime = p ("echoTime"), eFb = p ("echoFb"), room = p ("room");
        const float og = juce::Decibels::decibelsToGain (p ("output"));
        const float sDecay = 0.35f + dwell * 0.5f;

        for (int i = 0; i < n; ++i)
        {
            const float x0 = nch > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
            float y = inHP.processSample (x0);

            // ---- clean boost: lots of clean gain into the amp, a little top, JFET-soft only at the very top
            if (boostOn)
            {
                y = boostShelf.processSample (y) * bGain;
                y = boostDC.processSample (std::tanh (y * 0.6f + 0.05f) / 0.6f - std::tanh (0.05f) / 0.6f);
            }

            // ---- amp
            y = amp.process (y, vol);

            // ---- Reverberato: spring tank (clean drive: DWELL sets how hard the tank is hit, never fuzzes the send),
            //      then the harmonic vibrato over everything. Sits after the amp so the tail stays clean.
            {
                const float send = dwellHP.processSample (y) * (0.6f + dwell * 0.9f);
                float wet = 0.6f * springA.process (send, sDecay) + 0.6f * springB.process (send, sDecay * 0.92f);
                wet = wetLP.processSample (wet);
                y += wet * sMix * 0.45f;   // 50% = reverb ~9 dB under the guitar, like an outboard tank at noon
            }
            if (vib)
            {
                // brownface harmonic vibrato: lows and highs swell in opposite phase -> a soft, phasey pulse
                vibPh += vRate / sr; if (vibPh >= 1.0f) vibPh -= 1.0f;
                const float l = std::sin (tb::twoPi * vibPh);
                const float lo = vibSplit.processSample (y), hi = y - lo;
                y = lo * (1.0f - vDepth * 0.5f * (1.0f + l)) + hi * (1.0f - vDepth * 0.5f * (1.0f - l));
                y *= 1.0f + vDepth * 0.35f;   // keep the average level where it was
            }


            // ---- stutter tremolo: hard, choppy, fast (after the amp so the amp's compression can't smooth the chop)
            if (dano)
            {
                danoPh += dRate / sr; if (danoPh >= 1.0f) danoPh -= 1.0f;
                const float sq = std::tanh (4.0f * std::sin (tb::twoPi * danoPh));          // near-square
                y *= (1.0f - dDepth * (0.5f + 0.5f * sq)) * (1.0f + dDepth * 0.6f);
            }

            // ---- studio: slapback, room mic
            if (eMix > 0.001f) y = echo.process (y, eTime, eFb, eMix);
            float L = y, R = y;
            if (room > 0.001f)
            {
                float rl, rr;
                fdn.process (y, y, 0.12f, 0.6f, 5500.0f, 0.08f, rl, rr);
                rl = roomLP.processSample (roomHP.processSample (rl)); rr = roomR2.processSample (roomR1.processSample (rr));
                L += rl * room * 2.0f; R += rr * room * 2.0f;
            }
            ch[0][i] = (nch > 1 ? L : 0.5f * (L + R)) * og;
            if (nch > 1) ch[1][i] = R * og;
        }
    }

private:
    float sr = 48000.0f, danoPh = 0.0f, vibPh = 0.0f, lastBright = -1.0f, lastTone = -1.0f;
    tb::Amp amp; tb::TapeEcho echo; tb::SpringTank springA, springB; tb::FDN fdn;
    tb::IIR inHP, boostShelf, boostDC, vibSplit, dwellHP, wetLP, roomHP, roomLP, roomR1, roomR2;
};

#if ! TONE_NO_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WhitehorseProcessor(); }
#endif
