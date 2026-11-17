#pragma once
// Natural real-time pitch correction + in-key harmony, built the way the "invisible" tuners work:
//   * YIN pitch tracking (on a decimated copy, so it's cheap)
//   * corrects the CENTRE of the note (Melodyne "pitch center"), so vibrato and expression ride on top
//   * Retune Speed (Auto-Tune), Humanize (sustained notes get gentler correction), Flex (bends/slides far from
//     a note are left alone), Amount
//   * pitch-synchronous overlap-add (TD-PSOLA) shifting: formants stay put, so the voice keeps its character
// Runs at the host sample rate. Latency = 2 periods of the lowest note in the chosen range + one hop.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <vector>
#include <array>

namespace pt
{
    constexpr int RING = 1 << 15, MASK = RING - 1;

    inline float smoothstep (float a, float b, float x) { const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }

    // scales as semitone masks from the key
    inline const std::array<std::array<bool, 12>, 6>& scaleTable()
    {
        static const std::array<std::array<bool, 12>, 6> t { {
            { 1,1,1,1,1,1,1,1,1,1,1,1 },   // chromatic
            { 1,0,1,0,1,1,0,1,0,1,0,1 },   // major
            { 1,0,1,1,0,1,0,1,1,0,1,0 },   // minor
            { 1,0,1,0,1,0,0,1,0,1,0,0 },   // major pentatonic
            { 1,0,0,1,0,1,0,1,0,0,1,0 },   // minor pentatonic
            { 1,0,1,1,0,1,0,1,0,1,1,0 },   // dorian (soul / neo-soul staple)
        } };
        return t;
    }
    inline juce::StringArray scaleNames() { return { "Chromatic", "Major", "Minor", "Major Penta", "Minor Penta", "Dorian" }; }
    inline juce::StringArray keyNames() { return { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; }

    struct Settings
    {
        int key = 0, scale = 0;
        float retuneMs = 30.0f;     // 0 = hard/robotic, 20-50 natural, 100+ very gentle
        float humanize = 0.5f;      // 0..1
        float natural = 1.0f;       // 0..1: 1 = only the pitch centre is corrected (vibrato kept)
        float flex = 0.0f;          // 0..1: 0 = correct everything, 1 = only notes already close get pulled
        float amount = 1.0f;        // 0..1
        bool lowVoice = true;       // range: low (80 Hz+) or high (140 Hz+); high = lower latency
        int harmony = 0;            // 0 off, else scale-degree steps (+2 = third above, -2 = third below, +4 fifth, -3 sixth below)
    };

    class Engine
    {
    public:
        void prepare (double sampleRate, bool lowVoice)
        {
            sr = (float) sampleRate;
            low = lowVoice;
            fmin = low ? 80.0f : 140.0f;
            fmax = low ? 900.0f : 1300.0f;
            pMax = sr / fmin;
            hop = juce::jmax (32, (int) std::round (sr * 128.0 / 48000.0));
            latency = latencyFor (sampleRate, low);
            dec = juce::jmax (1, (int) std::round (sr / 24000.0f));
            sd = sr / (float) dec;
            maxLag = (int) std::ceil (sd / fmin) + 2;
            minLag = juce::jmax (2, (int) std::floor (sd / fmax));
            W = maxLag;
            dbuf.assign ((size_t) (W + maxLag), 0.0f);
            dRing.assign ((size_t) (W + maxLag), 0.0f); dW = 0;
            dfn.assign ((size_t) (maxLag + 2), 0.0f);
            in.assign (RING, 0.0f);
            info.assign (RING, Info{});
            for (auto& v : voices) v.reset();
            marks.assign (2048, Mark{}); mHead = mCount = 0; mFirst = 0;
            n = 0; aNext = 0.0; hopCount = 0; decCount = 0; decAcc = 0.0f;
            juce::dsp::IIR::Coefficients<float>::Ptr c = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, juce::jmin (5000.0f, sd * 0.45f));
            aa1.coefficients = c; aa2.coefficients = c; aa1.reset(); aa2.reset();
            cur = Info{}; cur.period = sr / 180.0f;
            mSmooth = 0.0f; corr = 0.0f; harmCorr = 0.0f; target = -1; noteAge = 0.0f; voicedRun = 0; jumpHops = 0; lastPeriod = 0.0f;
            centreDelay = (float) ((W + maxLag) * dec) * 0.5f;
        }

        int getLatency() const { return latency; }
        static int latencyFor (double sampleRate, bool lowVoice)
        {
            const float s = (float) sampleRate, pm = s / (lowVoice ? 80.0f : 140.0f);
            return (int) std::ceil (2.0f * pm) + juce::jmax (32, (int) std::round (sampleRate * 128.0 / 48000.0)) + 8;
        }
        Settings set;

        // detection results, exposed for tests / meters
        float lastMidi = 0.0f, lastCorr = 0.0f; bool lastVoiced = false;

        // process one sample: returns corrected lead (and harmony via out param), both delayed by getLatency()
        float process (float x, float& harmOut)
        {
            in[(size_t) (n & MASK)] = x;
            // ---- decimate for the detector
            const float f = aa2.processSample (aa1.processSample (x));
            if (++decCount >= dec) { decCount = 0; dRing[(size_t) dW] = f; dW = (dW + 1) % (int) dRing.size(); }
            info[(size_t) (n & MASK)] = cur;
            ++n;
            if (++hopCount >= hop) { hopCount = 0; analyse(); for (int64_t t = n - hop; t < n; ++t) info[(size_t) (t & MASK)] = cur; }

            makeAnalysisMarks();
            const int64_t o = n - latency;
            float lead = 0.0f; harmOut = 0.0f;
            if (o >= 0)
            {
                synth (voices[0], o, false);
                lead = voices[0].emit (o);
                if (set.harmony != 0) { synth (voices[1], o, true); harmOut = voices[1].emit (o); }
                else { voices[1].emit (o); voices[1].sNext = juce::jmax (voices[1].sNext, (double) o + 1.0 + pMax); }
            }
            return lead;
        }

    private:
        struct Info { float period = 240.0f; bool voiced = false; float ratio = 1.0f, hratio = 1.0f; };
        struct Mark { double pos = 0.0; float period = 240.0f; };
        struct Voice
        {
            std::vector<float> acc, wsum; double sNext = 0.0; int64_t k = 0;
            void reset() { acc.assign (RING, 0.0f); wsum.assign (RING, 0.0f); sNext = 0.0; k = 0; }
            float emit (int64_t o)
            {
                const size_t i = (size_t) (o & MASK);
                const float w = wsum[i], v = acc[i];
                acc[i] = 0.0f; wsum[i] = 0.0f;
                return w > 1.0e-6f ? v / juce::jmax (w, 0.35f) : 0.0f;
            }
        };

        float readIn (double p) const
        {
            const int64_t i = (int64_t) std::floor (p); const float t = (float) (p - (double) i);
            const float a = in[(size_t) (i & MASK)], b = in[(size_t) ((i + 1) & MASK)];
            return a + t * (b - a);
        }
        const Info& infoAt (double contentTime) const
        {
            int64_t t = (int64_t) (contentTime + centreDelay);
            t = juce::jlimit<int64_t> (n - RING + 1, n - 1, t);
            return info[(size_t) (t & MASK)];
        }

        // ---------------------------------------------------------------- analysis marks: one per period
        void makeAnalysisMarks()
        {
            for (;;)
            {
                const float P = juce::jlimit (8.0f, pMax, infoAt (aNext).period);
                if (aNext + P + 2.0 > (double) (n - 1)) break;
                marks[(size_t) (mHead % (int64_t) marks.size())] = { aNext, P };
                ++mHead; mCount = juce::jmin<int64_t> (mCount + 1, (int64_t) marks.size());
                aNext += P;
            }
        }
        const Mark& markAt (int64_t idx) const { return marks[(size_t) (idx % (int64_t) marks.size())]; }

        // ---------------------------------------------------------------- PSOLA synthesis for one voice
        void synth (Voice& v, int64_t o, bool harm)
        {
            const int64_t oldest = mHead - mCount;
            while (v.sNext <= (double) o + 1.0 + pMax)
            {
                const double s = v.sNext;
                const Info& inf = infoAt (s);
                const float r = juce::jlimit (0.5f, 2.0f, harm ? inf.hratio : inf.ratio);
                double a = s; float P = juce::jlimit (8.0f, pMax, inf.period);
                if (mCount > 0)
                {
                    if (v.k < oldest) v.k = oldest;
                    while (v.k + 1 < mHead && std::abs (markAt (v.k + 1).pos - s) <= std::abs (markAt (v.k).pos - s)) ++v.k;
                    const Mark& m = markAt (v.k);
                    if (std::abs (m.pos - s) < 1.5 * m.period) { a = m.pos; P = m.period; }
                }
                // grain: Hann, two periods wide, centred on the analysis mark, placed at the synthesis mark
                const int64_t i0 = (int64_t) std::ceil (s - P), i1 = (int64_t) std::floor (s + P);
                const float invP = 1.0f / P;
                for (int64_t i = juce::jmax (i0, o + 1); i <= i1; ++i)
                {
                    const float xw = (float) ((double) i - s) * invP;
                    const float w = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * xw);
                    const float val = readIn (a + ((double) i - s)) * (harm && ! inf.voiced ? 0.0f : 1.0f);   // harmony only sings voiced sounds
                    v.acc[(size_t) (i & MASK)] += w * val;
                    v.wsum[(size_t) (i & MASK)] += w;
                }
                v.sNext = s + (double) (P / r);
            }
        }

        // ---------------------------------------------------------------- YIN on the decimated signal
        void analyse()
        {
            const int L = (int) dRing.size();
            for (int j = 0; j < L; ++j) dbuf[(size_t) j] = dRing[(size_t) ((dW + j) % L)];
            double energy = 0.0;
            for (int j = 0; j < L; ++j) energy += (double) dbuf[(size_t) j] * dbuf[(size_t) j];
            const float rmsDb = juce::Decibels::gainToDecibels ((float) std::sqrt (energy / L), -150.0f);

            dfn[0] = 1.0f;
            double running = 0.0;
            int best = -1; float bestVal = 1.0e9f;
            for (int tau = 1; tau <= maxLag; ++tau)
            {
                double d = 0.0;
                const float* xa = dbuf.data(); const float* xb = dbuf.data() + tau;
                for (int j = 0; j < W; ++j) { const float e = xa[j] - xb[j]; d += (double) e * e; }
                running += d;
                dfn[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;
            }
            for (int tau = minLag; tau < maxLag; ++tau)
                if (dfn[(size_t) tau] < 0.15f)
                {
                    while (tau + 1 < maxLag && dfn[(size_t) (tau + 1)] < dfn[(size_t) tau]) ++tau;
                    best = tau; bestVal = dfn[(size_t) tau]; break;
                }
            if (best < 0)
                for (int tau = minLag; tau < maxLag; ++tau)
                    if (dfn[(size_t) tau] < bestVal) { bestVal = dfn[(size_t) tau]; best = tau; }

            const bool voiced = best > 0 && bestVal < 0.3f && rmsDb > -60.0f;
            const float hopSec = (float) hop / sr;
            if (voiced)
            {
                float tauF = (float) best;
                if (best > 1 && best < maxLag)
                {
                    const float y0 = dfn[(size_t) (best - 1)], y1 = dfn[(size_t) best], y2 = dfn[(size_t) (best + 1)];
                    const float den = y0 - 2.0f * y1 + y2;
                    if (std::abs (den) > 1.0e-9f) tauF += juce::jlimit (-0.5f, 0.5f, 0.5f * (y0 - y2) / den);
                }
                const float period = tauF * (float) dec;
                const float midi = 69.0f + 12.0f * std::log2 (sr / (period * 440.0f));
                lastPeriod = period;
                if (voicedRun == 0) { mSmooth = midi; noteAge = 0.0f; }
                // a real note change (not vibrato): snap the centre to it so we never pull toward the old note
                jumpHops = std::abs (midi - mSmooth) > 0.85f ? jumpHops + 1 : 0;
                if (jumpHops >= 4) { mSmooth = midi; jumpHops = 0; }
                ++voicedRun;
                // pitch centre: a ~130 ms average strips vibrato (5-7 Hz) but follows the melody
                mSmooth += (1.0f - std::exp (-hopSec / 0.13f)) * (midi - mSmooth);

                // nearest allowed note to the centre, with hysteresis
                const int t = nearestNote (mSmooth);
                if (target < 0 || (t != target && std::abs (mSmooth - (float) t) + 0.2f < std::abs (mSmooth - (float) target)))
                { target = t; noteAge = 0.0f; }
                noteAge += hopSec;

                const float base = midi + set.natural * (mSmooth - midi);       // natural=1 -> correct the centre only
                float need = ((float) target - base);
                // flex: only pull notes that are already close; big deliberate bends pass through
                if (set.flex > 0.0f)
                {
                    const float dist = std::abs ((float) target - mSmooth);
                    const float zone = juce::jmap (set.flex, 0.0f, 1.0f, 0.55f, 0.18f);
                    need *= 1.0f - smoothstep (zone * 0.6f, zone, dist);
                }
                need = juce::jlimit (-1.2f, 1.2f, need * set.amount);
                // humanize: sustained notes get slower correction so they stay alive
                const float hum = 1.0f + set.humanize * 4.0f * smoothstep (0.12f, 0.6f, noteAge);
                const float tc = juce::jmax (0.0005f, set.retuneMs * 0.001f * hum);
                corr += (1.0f - std::exp (-hopSec / tc)) * (need - corr);

                // harmony: a scale-degree step from the target note, landing exactly in tune
                if (set.harmony != 0)
                {
                    // interval from the (corrected) lead, so the harmony moves with the lead's vibrato
                    const float interval = (float) (stepInScale (target, set.harmony) - target);
                    harmCorr += (1.0f - std::exp (-hopSec / 0.02f)) * (interval - harmCorr);
                }
                cur.voiced = true; cur.period = period;
                lastMidi = midi; lastVoiced = true;
            }
            else
            {
                voicedRun = 0; target = -1;
                corr += (1.0f - std::exp (-hopSec / 0.04f)) * (0.0f - corr);
                cur.voiced = false;
                cur.period = juce::jlimit (8.0f, pMax, lastPeriod > 0.0f ? lastPeriod : sr / 180.0f);
                lastVoiced = false;
            }
            cur.ratio = std::pow (2.0f, corr / 12.0f);
            cur.hratio = std::pow (2.0f, (corr + harmCorr) / 12.0f);
            lastCorr = corr;
        }

        bool inScale (int note) const
        {
            const auto& s = scaleTable()[(size_t) juce::jlimit (0, 5, set.scale)];
            return s[(size_t) (((note - set.key) % 12 + 12) % 12)];
        }
        int nearestNote (float m) const
        {
            const int c = (int) std::round (m);
            for (int d = 0; d <= 6; ++d)
            {
                const int a = c - d, b = c + d;
                const bool ia = inScale (a), ib = inScale (b);
                if (ia && ib) return std::abs (m - (float) a) <= std::abs (m - (float) b) ? a : b;
                if (ia) return a;
                if (ib) return b;
            }
            return c;
        }
        int stepInScale (int note, int steps) const
        {
            // harmony needs a key: in Chromatic it follows the major scale of KEY
            const auto& tbl = scaleTable()[(size_t) (set.scale == 0 ? 1 : juce::jlimit (0, 5, set.scale))];
            auto ok = [&] (int m) { return tbl[(size_t) (((m - set.key) % 12 + 12) % 12)]; };
            int x = note; const int dir = steps > 0 ? 1 : -1;
            for (int s = 0; s != steps; s += dir) { do x += dir; while (! ok (x)); }
            return x;
        }

        float sr = 48000.0f, sd = 24000.0f, fmin = 80.0f, fmax = 900.0f, pMax = 600.0f, centreDelay = 600.0f;
        bool low = true;
        int hop = 128, latency = 1400, dec = 2, maxLag = 300, minLag = 20, W = 300, dW = 0, hopCount = 0, decCount = 0;
        float decAcc = 0.0f;
        std::vector<float> in, dbuf, dRing, dfn;
        std::vector<Info> info; Info cur;
        std::vector<Mark> marks; int64_t mHead = 0, mCount = 0, mFirst = 0;
        std::array<Voice, 2> voices;
        int64_t n = 0; double aNext = 0.0;
        juce::dsp::IIR::Filter<float> aa1, aa2;
        float mSmooth = 0.0f, corr = 0.0f, harmCorr = 0.0f, noteAge = 0.0f, lastPeriod = 0.0f; int target = -1, voicedRun = 0, jumpHops = 0;
    };
}
