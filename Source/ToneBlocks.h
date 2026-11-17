#pragma once
// Shared, self-contained DSP blocks for the KHRUANGBIN and OCEAN ALLEY all-in-ones.
// Nothing here is used by MKGEE, so the MKGEE tone can't be affected by changes to this file.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <cmath>

namespace tb
{
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    using Coefs = juce::dsp::IIR::Coefficients<float>;
    using IIR = juce::dsp::IIR::Filter<float>;

    inline float clampFc (float fc, float sr) { return juce::jlimit (20.0f, sr * 0.45f, fc); }
    inline void setLP (IIR& f, float sr, float fc, float q = 0.7071f) { f.coefficients = Coefs::makeLowPass (sr, clampFc (fc, sr), q); }
    inline void setHP (IIR& f, float sr, float fc, float q = 0.7071f) { f.coefficients = Coefs::makeHighPass (sr, clampFc (fc, sr), q); }
    inline void setPeak (IIR& f, float sr, float fc, float q, float db) { f.coefficients = Coefs::makePeakFilter (sr, clampFc (fc, sr), q, juce::Decibels::decibelsToGain (db)); }
    inline void setLowShelf (IIR& f, float sr, float fc, float q, float db) { f.coefficients = Coefs::makeLowShelf (sr, clampFc (fc, sr), q, juce::Decibels::decibelsToGain (db)); }
    inline void setHighShelf (IIR& f, float sr, float fc, float q, float db) { f.coefficients = Coefs::makeHighShelf (sr, clampFc (fc, sr), q, juce::Decibels::decibelsToGain (db)); }

    // ------------------------------------------------------------------ state-variable filter (per-sample cutoff)
    struct SVF
    {
        float ic1 = 0, ic2 = 0, lp = 0, bp = 0, hp = 0;
        void process (float x, float fc, float q, float sr)
        {
            const float g = std::tan (pi * clampFc (fc, sr) / sr);
            const float k = 1.0f / q;
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
        void reset() { ic1 = ic2 = lp = bp = hp = 0; }
    };

    // ------------------------------------------------------------------ fractional delay line
    struct Delay
    {
        std::vector<float> b; int w = 0;
        void setSize (int n) { b.assign ((size_t) juce::jmax (8, n), 0.0f); w = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        void push (float x) { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
        float read (float d) const
        {
            const int n = (int) b.size();
            d = juce::jlimit (1.0f, (float) (n - 3), d);
            float p = (float) w - 1.0f - d; if (p < 0) p += (float) n;
            const int i = (int) p; const float t = p - (float) i;
            return b[(size_t) i] + t * (b[(size_t) ((i + 1) % n)] - b[(size_t) i]);
        }
    };

    struct Env   // simple peak follower
    {
        float v = 0.0f;
        float process (float x, float att, float rel) { const float a = std::abs (x); v += (a > v ? att : rel) * (a - v); return v; }
    };
    inline float coef (float seconds, float sr) { return 1.0f - std::exp (-1.0f / juce::jmax (1.0f, seconds * sr)); }

    // ------------------------------------------------------------------ Cry Baby style wah (resonant, parked or swept)
    struct Wah
    {
        SVF f; IIR inHP;
        float sr = 48000.0f;
        void prepare (float s) { sr = s; f.reset(); setHP (inHP, sr, 60.0f); inHP.reset(); }
        // pos 0 = heel (~350 Hz) .. 1 = toe (~2.2 kHz)
        float process (float x, float pos)
        {
            const float fc = 350.0f * std::pow (6.3f, juce::jlimit (0.0f, 1.0f, pos));
            f.process (inHP.processSample (x), fc, 4.5f, sr);
            return f.bp * 1.6f + f.lp * 0.35f;   // the inductor wah: a resonant band with a little low end left in
        }
    };

    // ------------------------------------------------------------------ Boss DS-1 style distortion
    struct DS1
    {
        IIR inHP, toneLP, toneHP, outLP; float sr = 48000.0f;
        void prepare (float s) { sr = s; setHP (inHP, sr, 30.0f); setLP (toneLP, sr, 1100.0f); setHP (toneHP, sr, 650.0f); setLP (outLP, sr, 6500.0f);
                                 for (auto* f : { &inHP, &toneLP, &toneHP, &outLP }) f->reset(); }
        float process (float x, float dist, float tone, float level)
        {
            const float g = 4.0f + dist * dist * 400.0f;             // even "off" the DS-1 has gain (Speer's boost trick)
            float y = std::tanh (inHP.processSample (x) * g * 0.5f); // transistor + op-amp stage
            y = y / std::pow (1.0f + std::pow (std::abs (y * 1.6f), 4.0f), 0.25f) * 1.6f; // silicon diodes to ground: hard-ish clip
            const float t = toneLP.processSample (y) * (1.0f - tone) + toneHP.processSample (y) * tone * 1.4f;
            return outLP.processSample (t) * level * 0.9f;
        }
    };

    // ------------------------------------------------------------------ Tube Screamer style overdrive (mid hump)
    struct Screamer
    {
        IIR hp720, toneLP, outHP; float sr = 48000.0f;
        void prepare (float s) { sr = s; setHP (hp720, sr, 720.0f); setHP (outHP, sr, 40.0f); for (auto* f : { &hp720, &toneLP, &outHP }) f->reset(); }
        float process (float x, float gain, float tone, float level)
        {
            // gain is only applied above ~720 Hz (that's the hump), the lows pass clean under it
            const float hi = hp720.processSample (x);
            const float lo = x - hi;
            const float g = 1.0f + gain * gain * 120.0f;
            const float clipped = std::tanh (hi * g) / (1.0f + gain * 1.5f);
            setLP (toneLP, sr, 700.0f + tone * 4300.0f);
            return outHP.processSample (toneLP.processSample (lo * 0.6f + clipped * 1.3f)) * level * 0.5f;
        }
    };

    // ------------------------------------------------------------------ compressor (squishy pedal style)
    struct Comp
    {
        float env = 0.0f, sr = 48000.0f;
        void prepare (float s) { sr = s; env = 0.0f; }
        float process (float x, float amount)
        {
            const float a = std::abs (x);
            env += (a > env ? coef (0.008f, sr) : coef (0.22f, sr)) * (a - env);
            const float thr = juce::Decibels::decibelsToGain (-18.0f - amount * 18.0f);
            const float over = env / thr;
            const float ratio = 3.0f + amount * 6.0f;
            const float gr = over > 1.0f ? std::pow (over, 1.0f / ratio - 1.0f) : 1.0f;
            return x * gr * juce::Decibels::decibelsToGain (amount * 15.0f);
        }
    };

    // ------------------------------------------------------------------ phasers
    struct AllpassStage { float z = 0.0f; float process (float x, float a) { const float y = a * x + z; z = x - a * y; return y; } };

    struct Phaser   // Boss PH-3 / MXR Phase 90 style: 4 stages, optional feedback, 50/50 mix
    {
        AllpassStage st[6]; float fb = 0.0f, ph = 0.0f, sr = 48000.0f;
        void prepare (float s) { sr = s; for (auto& a : st) a.z = 0.0f; fb = 0.0f; ph = 0.0f; }
        float process (float x, float rate, float depth, float feedback, int stages = 4)
        {
            ph += rate / sr; if (ph >= 1.0f) ph -= 1.0f;
            const float tri = 1.0f - std::abs (2.0f * ph - 1.0f);
            const float lfo = (std::exp (tri * 2.2f) - 1.0f) / (std::exp (2.2f) - 1.0f);   // swept like a JFET phaser
            const float fc = 180.0f * std::pow (12.0f, lfo * depth);
            const float t = std::tan (pi * clampFc (fc, sr) / sr);
            const float a = (t - 1.0f) / (t + 1.0f);
            float y = x + fb * feedback;
            for (int i = 0; i < stages; ++i) y = st[i].process (y, a);
            fb = y;
            return 0.5f * (x + y);
        }
    };

    struct UniVibe   // 4 staggered photocell stages, lopsided "bulb" LFO, plus a little throb
    {
        AllpassStage st[4]; float ph = 0.0f, bulb = 0.0f, sr = 48000.0f;
        void prepare (float s) { sr = s; for (auto& a : st) a.z = 0.0f; ph = 0.0f; bulb = 0.0f; }
        float process (float x, float rate, float depth, bool vibrato)
        {
            ph += rate / sr; if (ph >= 1.0f) ph -= 1.0f;
            const float s = 0.5f + 0.5f * std::sin (twoPi * ph);
            bulb += (s > bulb ? coef (0.006f, sr) : coef (0.035f, sr)) * (s - bulb);   // lamp heats fast, cools slow
            const float l = std::pow (bulb, 1.6f) * depth;
            static const float base[4] = { 90.0f, 260.0f, 620.0f, 1500.0f };
            float y = x;
            for (int i = 0; i < 4; ++i)
            {
                const float fc = base[i] * (1.0f + l * 6.0f);
                const float t = std::tan (pi * clampFc (fc, sr) / sr);
                y = st[i].process (y, (t - 1.0f) / (t + 1.0f));
            }
            const float throb = 1.0f - 0.18f * depth * l;
            return (vibrato ? y : 0.5f * (x + y)) * throb;
        }
    };

    // ------------------------------------------------------------------ BBD chorus / vibrato / warp
    struct ModDelay
    {
        Delay d; IIR wetLP; float ph = 0.0f, drift = 0.0f, driftT = 0.0f, sr = 48000.0f; int cnt = 0; juce::Random r { 99 };
        void prepare (float s, float darken = 6000.0f) { sr = s; d.setSize ((int) (0.05f * sr)); setLP (wetLP, sr, darken); wetLP.reset(); ph = drift = driftT = 0.0f; cnt = 0; }
        // centreMs/depthMs in ms; mix 0..1 (1 = pure vibrato); randomness adds slow drift (warped-record feel)
        float process (float x, float rate, float centreMs, float depthMs, float mix, float randomness = 0.0f, float phaseOffset = 0.0f)
        {
            ph += rate / sr; if (ph >= 1.0f) ph -= 1.0f;
            if (--cnt <= 0) { driftT = r.nextFloat() * 2.0f - 1.0f; cnt = (int) (0.6f * sr); }
            drift += coef (0.4f, sr) * (driftT - drift);
            const float lfo = std::sin (twoPi * (ph + phaseOffset)) * (1.0f - randomness) + drift * randomness;
            d.push (x);
            const float wet = wetLP.processSample (d.read ((centreMs + depthMs * lfo) * 0.001f * sr));
            return x * (1.0f - mix) + wet * mix;
        }
    };

    // ------------------------------------------------------------------ echoes
    struct TapeEcho   // El Capistan style: wow & flutter, saturating, darkening repeats; can run away into dub
    {
        Delay d; IIR loopLP, loopHP; float ph1 = 0.0f, ph2 = 0.0f, sr = 48000.0f; float smoothT = 0.0f;
        void prepare (float s) { sr = s; d.setSize ((int) (1.6f * sr)); setLP (loopLP, sr, 2800.0f); setHP (loopHP, sr, 120.0f); loopLP.reset(); loopHP.reset(); ph1 = ph2 = 0.0f; smoothT = 0.0f; }
        float process (float x, float timeMs, float repeats, float mix)
        {
            if (smoothT <= 0.0f) smoothT = timeMs;
            smoothT += coef (0.25f, sr) * (timeMs - smoothT);         // knob moves = tape pitch bend
            ph1 += 0.55f / sr; if (ph1 >= 1.0f) ph1 -= 1.0f;
            ph2 += 6.3f / sr;  if (ph2 >= 1.0f) ph2 -= 1.0f;
            const float wobble = 1.0f + 0.0035f * std::sin (twoPi * ph1) + 0.0008f * std::sin (twoPi * ph2);
            const float r = d.read (smoothT * 0.001f * sr * wobble);
            const float fbk = std::tanh (r * repeats * 1.15f);         // >100% just saturates: dub runaway, never explodes
            d.push (loopLP.processSample (loopHP.processSample (x + fbk)));
            return x + r * mix;
        }
    };

    struct AnalogDelay   // Carbon Copy style: dark BBD repeats with a touch of modulation
    {
        Delay d; IIR loopLP, loopHP; float ph = 0.0f, sr = 48000.0f, smoothT = 0.0f;
        void prepare (float s) { sr = s; d.setSize ((int) (0.8f * sr)); setLP (loopLP, sr, 2200.0f); setHP (loopHP, sr, 150.0f); loopLP.reset(); loopHP.reset(); ph = 0.0f; smoothT = 0.0f; }
        float process (float x, float timeMs, float repeats, float mix)
        {
            if (smoothT <= 0.0f) smoothT = timeMs;
            smoothT += coef (0.15f, sr) * (timeMs - smoothT);
            ph += 0.45f / sr; if (ph >= 1.0f) ph -= 1.0f;
            const float r = d.read (smoothT * 0.001f * sr * (1.0f + 0.002f * std::sin (twoPi * ph)));
            d.push (loopLP.processSample (loopHP.processSample (x + std::tanh (r * repeats))));
            return x + r * mix;
        }
    };

    // ------------------------------------------------------------------ reverbs
    struct SpringTank   // dispersive allpass chain ("drip"/"boing") inside a damped feedback loop
    {
        static constexpr int numAP = 48;
        AllpassStage ap[numAP]; Delay loop; IIR inHP, loopLP, outHP, outLP; float fbz = 0.0f, sr = 48000.0f, lenMs = 37.0f;
        void prepare (float s, float lengthMs)
        {
            sr = s; lenMs = lengthMs;
            for (auto& a : ap) a.z = 0.0f;
            loop.setSize ((int) (0.12f * sr));
            setHP (inHP, sr, 250.0f); setLP (loopLP, sr, 4200.0f); setHP (outHP, sr, 180.0f); setLP (outLP, sr, 5500.0f);
            for (auto* f : { &inHP, &loopLP, &outHP, &outLP }) f->reset();
            fbz = 0.0f;
        }
        float process (float x, float decay)
        {
            float y = inHP.processSample (x) + fbz * (0.75f + decay * 0.22f);
            for (auto& a : ap) y = a.process (y, 0.62f);              // dispersion: high frequencies arrive first = the chirp
            loop.push (y);
            fbz = loopLP.processSample (loop.read (lenMs * 0.001f * sr));
            return outLP.processSample (outHP.processSample (y));
        }
    };

    struct FDN   // smooth dense hall/plate (8 lines, Householder), damping + modulation
    {
        std::array<Delay, 8> lines; float damp[8] = {}; float ph = 0.0f, sr = 48000.0f;
        void prepare (float s) { sr = s; for (auto& l : lines) l.setSize ((int) (0.25f * sr)); for (auto& d : damp) d = 0.0f; ph = 0.0f; }
        // size 0..1, rt60 seconds, dampHz = darkness, mod = chorus on the tail
        void process (float inL, float inR, float size, float rt60, float dampHz, float mod, float& outL, float& outR)
        {
            static const float baseMs[8] = { 29.7f, 37.1f, 41.1f, 47.9f, 53.3f, 61.7f, 67.1f, 79.3f };
            const float scale = 0.6f + size * 1.3f;
            const float dc = 1.0f - std::exp (-twoPi * dampHz / sr);
            ph += 0.6f / sr; if (ph >= 1.0f) ph -= 1.0f;
            float o[8], sum = 0.0f;
            for (int i = 0; i < 8; ++i)
            {
                float len = baseMs[i] * 0.001f * sr * scale;
                len += mod * 0.0012f * sr * std::sin (twoPi * (ph + 0.13f * (float) i));
                float y = lines[(size_t) i].read (len);
                damp[i] += dc * (y - damp[i]);
                o[i] = damp[i] * std::pow (10.0f, -3.0f * (len / sr) / juce::jmax (0.2f, rt60));
                sum += o[i];
            }
            const float hh = sum * 0.25f;
            outL = outR = 0.0f;
            for (int i = 0; i < 8; ++i)
            {
                lines[(size_t) i].push (o[i] - hh + ((i & 1) ? inR : inL) * 0.5f);
                if (i & 1) outR += o[i]; else outL += o[i] * ((i & 2) ? -1.0f : 1.0f);
            }
            outL *= 0.8f; outR *= 0.8f;
        }
    };

    // ------------------------------------------------------------------ amps + cabs
    struct AmpVoice
    {
        float preMin, preMax;          // preamp gain range
        float asym;                    // even-harmonic bias (class A / single-ended feel)
        float bassHz, midHz, midQ, midDb, trebleHz;
        float sag;                     // power-amp compression
        float powerDrive;              // how hard the output stage gets hit
        // cab
        float cabHP, cabResHz, cabResDb, cabPeakHz, cabPeakDb, cabLP, cabLP2;
        float trimDb;                  // level-matches the amps against each other (measured)
    };
    //                         pre   preMax asym   bass  midHz midQ midDb treble  sag   pDrive cabHP res  resDb peak  pkDb  LP     LP2
    inline const AmpVoice blackfaceDeluxe { 1.0f, 14.0f, 0.06f, 100.f, 480.f, 0.7f, -5.0f, 2600.f, 0.45f, 1.0f, 75.f, 110.f, 3.0f, 2200.f, 3.0f, 5200.f, 7000.f,  2.0f };
    inline const AmpVoice twinReverb      { 0.8f,  6.0f, 0.03f, 90.f,  500.f, 0.7f, -6.0f, 3000.f, 0.15f, 0.6f, 70.f, 95.f, 2.0f, 2600.f, 2.5f, 6200.f, 8500.f, 12.0f };
    inline const AmpVoice ac30TopBoost    { 1.2f, 20.0f, 0.12f, 110.f, 900.f, 0.9f,  1.5f, 3200.f, 0.55f, 1.3f, 90.f, 120.f, 2.0f, 2800.f, 4.5f, 5000.f, 6800.f,  1.0f };
    inline const AmpVoice bluesbreaker    { 1.5f, 28.0f, 0.08f, 100.f, 700.f, 0.8f,  3.0f, 2500.f, 0.50f, 1.4f, 80.f, 105.f, 3.0f, 1800.f, 3.5f, 4300.f, 6000.f, -1.0f };
    // small late-50s Gibson combo (GA-18 class): single-ended feel, breaks up early, fat mids, saggy, little 10" speaker
    inline const AmpVoice gibsonGA18      { 1.6f, 26.0f, 0.22f, 110.f, 800.f, 0.8f,  2.5f, 2200.f, 0.75f, 1.7f, 95.f, 135.f, 3.5f, 1900.f, 4.0f, 4600.f, 6200.f, -1.1f };

    struct Amp
    {
        IIR bass, mid, treble, bright, cabHP, cabRes, cabPeak, cabLP, cabLP2, dcHP;
        float sr = 48000.0f, sagEnv = 0.0f, lb = -1.0f, lt = -1.0f, lv = -1.0f, trim = 1.0f;
        const AmpVoice* v = nullptr;
        void prepare (float s) { sr = s; sagEnv = 0.0f; v = nullptr; for (auto* f : { &bass, &mid, &treble, &bright, &cabHP, &cabRes, &cabPeak, &cabLP, &cabLP2, &dcHP }) f->reset(); }
        void setup (const AmpVoice& voice, float bassKnob, float trebleKnob, float volume)
        {
            if (v == &voice && std::abs (bassKnob - lb) < 0.002f && std::abs (trebleKnob - lt) < 0.002f && std::abs (volume - lv) < 0.002f) return;
            v = &voice; lb = bassKnob; lt = trebleKnob; lv = volume;
            setLowShelf (bass, sr, v->bassHz, 0.7f, (bassKnob - 0.5f) * 14.0f);
            setPeak (mid, sr, v->midHz, v->midQ, v->midDb);
            setHighShelf (treble, sr, v->trebleHz, 0.7f, (trebleKnob - 0.5f) * 16.0f);
            setHighShelf (bright, sr, 1800.0f, 0.7f, (1.0f - volume) * 4.0f);   // Fender bright cap: matters most at low volume
            setHP (cabHP, sr, v->cabHP, 0.8f);
            setPeak (cabRes, sr, v->cabResHz, 1.2f, v->cabResDb);
            setPeak (cabPeak, sr, v->cabPeakHz, 1.0f, v->cabPeakDb);
            setLP (cabLP, sr, v->cabLP, 0.8f);
            setLP (cabLP2, sr, v->cabLP2, 0.6f);
            setHP (dcHP, sr, 25.0f);
            trim = juce::Decibels::decibelsToGain (v->trimDb);
        }
        float process (float x, float volume)
        {
            const float pre = v->preMin + (v->preMax - v->preMin) * volume * volume;
            float y = bright.processSample (x) * pre;
            y = std::tanh (y + v->asym) - std::tanh (v->asym);                 // preamp triode
            y = treble.processSample (mid.processSample (bass.processSample (y)));   // tone stack after the first stage
            // power amp with sag: loud playing pulls the supply down and the amp compresses / blooms
            sagEnv += (std::abs (y) > sagEnv ? coef (0.01f, sr) : coef (0.15f, sr)) * (std::abs (y) - sagEnv);
            const float sagGain = 1.0f / (1.0f + v->sag * sagEnv * 1.5f);
            y = std::tanh (y * v->powerDrive * sagGain * 1.2f) / 1.2f;
            y = dcHP.processSample (y);
            // speaker cabinet
            y = cabLP2.processSample (cabLP.processSample (cabPeak.processSample (cabRes.processSample (cabHP.processSample (y)))));
            return y * (0.55f / (0.4f + 0.6f * std::sqrt (pre))) * trim;
        }
    };
}
