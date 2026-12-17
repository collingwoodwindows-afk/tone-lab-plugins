#pragma once
// The two "button" effects on the all-in-one. Self-contained so they can never touch the core tone code:
// when they are off, MkgeeProcessor doesn't call them at all.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

// ============================================================================ X-VERB
// Modelled on the Rainger FX Reverb-X: the dry guitar is never distorted; a big reverb is fed through an
// overdrive and then a hard noise gate keyed from what you play. Here the reverb is an 8-line feedback
// delay network (smooth, dense, no metallic ring), the drive is band-limited before and after so it glows
// rather than fizzes, and the gate closes with a short release instead of a click.
class XVerbEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        rise=coeff(1.6f); release=coeff(18); swell=coeff(46); shut=coeff(13);
        drift=coeff(92); edgePole=-std::expm1(-6100.f/sr);
        const int maxLen = (int) (0.2f * sr);
        for (auto& l : lines) { l.assign ((size_t) maxLen, 0.0f); }
        pre.assign ((size_t) (0.05f * sr), 0.0f);
        for (auto& a : ap) a.assign ((size_t) (0.02f * sr), 0.0f);
        reset();
        using C = juce::dsp::IIR::Coefficients<float>;
        inHP.coefficients  = C::makeHighPass (sampleRate, 180.0f);
        drvLP.coefficients = C::makeLowPass (sampleRate, 2600.0f);
        drvHP.coefficients = C::makeHighPass (sampleRate, 250.0f);
        postLP.coefficients = C::makeLowPass (sampleRate, juce::jmin (sr * 0.45f, 3800.0f));
        postLP2.coefficients = C::makeLowPass (sampleRate, juce::jmin (sr * 0.45f, 5200.0f));
    }

    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        std::fill (pre.begin(), pre.end(), 0.0f);
        for (auto& a : ap) std::fill (a.begin(), a.end(), 0.0f);
        priorClip=.17808087f; priorDrive=stagePeak=stageSlow=stageWet=lastReturn=0; stageLatch=false; drain=0;
        w = preW = 0; apW[0] = apW[1] = 0;
        for (auto& d : damp) d = 0.0f;
        env = gateGain = onGain = 0.0f; fastEnv = slowEnv = 0.0f; wasOnset = false; holdCount = 0; modPh = 0.0f; dcX = dcY = 0.0f;
        for (auto* f : { &inHP, &drvLP, &drvHP, &postLP, &postLP2 }) f->reset();
    }

    bool drained()const {return drain==0;}
    bool isSilent() const { return onGain <= 0.0f; }

    // mono in (what is about to hit the 424), returns the wet signal to add on top
    float process (float x, bool on, float size, float level, float dirt, float gate, bool stage=false, float send=1.f)
    {
        if(on) drain=int(3.f*sr);
        else if(drain>0)--drain;
        // ---- pre-delay + 2 input allpasses (diffusion)
        pre[(size_t) preW] = inHP.processSample (stage ? (on ? x*send : 0.f) : x);
        int pr = preW - (int) ((stage?.008f:.018f) * sr); if (pr < 0) pr += (int) pre.size();
        float s = pre[(size_t) pr];
        const float early=s;
        if (++preW >= (int) pre.size()) preW = 0;
        const float apLen[2] = { 0.0047f * sr, 0.0113f * sr };
        for (int k = 0; k < 2; ++k)
        {
            auto& b = ap[k];
            int r = apW[k] - (int) apLen[k]; if (r < 0) r += (int) b.size();
            const float d = b[(size_t) r];
            const float v = s + 0.6f * d;
            b[(size_t) apW[k]] = v;
            s = d - 0.6f * v;
            if (++apW[k] >= (int) b.size()) apW[k] = 0;
        }

        // ---- 8-line FDN with Householder feedback
        static const float baseMs[8] = { 31.7f, 37.1f, 41.3f, 47.9f, 53.3f, 59.7f, 67.1f, 73.9f };
        const float scale = 0.7f + size * 0.9f;
        const float rt60 = stage ? .48f + size*2.4f : 1.2f + size * 5.5f;
        const float dampCoef = stage ? -std::expm1(-18700.f/sr) : .35f;                         // one-pole LP inside the loop: darker tails
        modPh += 0.7f / sr; if (modPh >= 1.0f) modPh -= 1.0f;
        float outs[8], sum = 0.0f;
        const int L = (int) lines[0].size();
        for (int i = 0; i < 8; ++i)
        {
            float len = baseMs[i] * 0.001f * sr * scale;
            if (i == 2 || i == 5) len += (0.0004f * sr) * std::sin (juce::MathConstants<float>::twoPi * (modPh + 0.37f * (float) i));
            float rp = (float) w - len; while (rp < 0) rp += (float) L;
            const int i0 = (int) rp; const float t = rp - (float) i0;
            const float a = lines[i][(size_t) i0], bb = lines[i][(size_t) ((i0 + 1) % L)];
            float y = a + t * (bb - a);
            damp[i] += dampCoef * (y - damp[i]);
            y = damp[i];
            const float g = std::pow (10.0f, -3.0f * (len / sr) / rt60);
            outs[i] = y * g;
            sum += outs[i];
        }
        const float hh = sum * (2.0f / 8.0f);
        float wet = 0.0f;
        for (int i = 0; i < 8; ++i)
        {
            const float fb = outs[i] - hh + s;
            lines[i][(size_t) w] = fb;
            wet += outs[i] * ((i & 1) ? -1.0f : 1.0f);
        }
        if (++w >= L) w = 0;
        wet *= 0.6f;
        if(stage)wet=.63f*wet+.19f*s+.08f*early;

        // ---- overdrive on the reverb only. The reverb is boosted ~18 dB INTO the drive (a reverb tail at guitar
        // DI level is far too quiet to break up otherwise), band-limited before and after so it glows, not fizzes,
        // then brought back down so Dirt changes the character, not the volume.
        if(stage){
            float ax=on?std::abs(x*send):0.f;
            stagePeak+=(ax-stagePeak)*(ax>stagePeak?rise:release);
            stageSlow+=(stagePeak-stageSlow)*drift;
            const float threshold=.0035f+.029f*gate*gate;
            if(stagePeak>threshold)stageLatch=true;
            if(stagePeak<threshold*.48f)stageLatch=false;
            // Open on legato as well as pick attacks. Follow the mute with hysteresis.
            const float force=juce::jlimit(0.f,1.f,(stagePeak+.26f*stageSlow-.014f)*7.8f);
            const float target=(!stageLatch && gate>.001f)?0.f:
                (.15f+.85f*force*force*(3.f-2.f*force));
            stageWet+=(target-stageWet)*(target>stageWet?swell:shut);
        }
        const float k = stage ? (4.f+133.f*dirt*dirt)*(.38f+stageWet) : 8.0f * (1.0f + dirt * 12.0f);
        float d = drvHP.processSample (drvLP.processSample (wet)) * k;
        if(stage) {
            // Two evaluations per input sample, with a half-band smoothing step.
            const float half=std::tanh(.5f*(d+priorDrive)+.18f);
            const float current=std::tanh(d+.18f);
            priorDrive=d;
            d=.25f*(priorClip+2.f*half+current)-.17808087f;
            priorClip=current;
        }
        else d = d >= 0.0f ? d / (1.0f + d) : d / (1.0f - 0.8f * d);
        const float dc = d - dcX + 0.995f * dcY; dcX = d; dcY = dc;
        d = postLP2.processSample (postLP.processSample (dc));
        if(stage){
            const float step=1.f/(.008f*sr);
            onGain=juce::jlimit(0.f,1.f,onGain+(on?step:-step));
            // Emphasise the ragged upper edge of a hard return without
            // brightening either the dry pickup or the soft tail.
            lastReturn+=edgePole*(d-lastReturn);
            float edge=d-lastReturn;
            float wash=wet*(1.f-dirt)+dirt*(d*(.051f+.075f*stageWet)+edge*.113f*stageWet);
            return wash*level*2.25f*onGain*stageWet;
        }
        const float mixed = wet * (1.0f - dirt) + d * dirt * .035f;

        // ---- gate: triggered by PICK ATTACKS (fast envelope jumping over the slow one), held open for a set
        // time, then closed with a smooth fade. A note fading out can never re-trigger it, so it can't flicker.
        const float ax = std::abs (x);
        fastEnv += (ax > fastEnv ? 0.3f : 0.0015f) * (ax - fastEnv);
        // the slow follower rises in ~30 ms but falls over ~300 ms, so while a note rings it stays ABOVE the
        // fast one: only a genuinely new pick can jump over it
        slowEnv += (fastEnv > slowEnv ? 30.0f : 3.0f) / sr * (fastEnv - slowEnv);
        const bool onset = fastEnv > slowEnv * 1.5f + 0.002f;
        float g = 1.0f;
        if (gate > 0.001f)
        {
            if (onset && ! wasOnset)
            {
                holdCount = (int) ((0.12f + (1.0f - gate) * 0.9f) * sr);
                if (gateGain < 0.1f) ++gateOpenings;
            }
            if (holdCount > 0) { --holdCount; gateGain += (1.0f - gateGain) * 0.02f; }
            else gateGain *= std::exp (-1.0f / (0.06f * sr));
            g = gateGain;

        }
        wasOnset = onset;

        const float step = 1.0f / (0.02f * sr);
        onGain = on ? juce::jmin (1.0f, onGain + step) : juce::jmax (0.0f, onGain - step);
        return mixed * level * 3.0f * g * onGain;
    }

    int gateOpenings = 0;   // test hook: how many times the gate has re-opened from closed

private:
    float coeff(float ms)const {return -std::expm1(-1000.f/(ms*sr));}
    float rise=0,release=0,swell=0,shut=0,drift=0;
    float priorDrive=0,priorClip=.17808087f;
    float stagePeak=0,stageSlow=0,stageWet=0;
    bool stageLatch=false;
    int drain=0;
    float lastReturn=0,edgePole=0;
    float fastEnv = 0.0f, slowEnv = 0.0f;
    bool wasOnset = false;
    float sr = 48000.0f;
    std::array<std::vector<float>, 8> lines;
    std::vector<float> pre;
    std::array<std::vector<float>, 2> ap;
    int w = 0, preW = 0, apW[2] = { 0, 0 };
    float damp[8] = {};
    float env = 0.0f, gateGain = 0.0f, onGain = 0.0f, modPh = 0.0f, dcX = 0.0f, dcY = 0.0f;
    int holdCount = 0;
    juce::dsp::IIR::Filter<float> inHP, drvLP, drvHP, postLP, postLP2;
};

// ============================================================================ MOOD texture
// Not a hold-a-loop looper. It keeps grabbing short slices of what you just played and throws them back
// as "ghosts": stutters, half-speed (an octave down), reverse, double-speed, or time-stretched smears,
// at random moments, blurred into its own reverb / delay. FREEZE stops listening so it keeps mangling
// the moment you were on. Sits near the end of the chain.
class MoodTexture
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int len = (int) (3.0f * sr);
        for (auto& h : hist) h.assign ((size_t) len, 0.0f);
        for (auto& d : dly) d.assign ((size_t) (0.5f * sr), 0.0f);
        smearVerb.setSampleRate (sampleRate);
        using C = juce::dsp::IIR::Coefficients<float>;
        for (auto& f : clockLP) f.coefficients = C::makeLowPass (sampleRate, 6000.0f);
        for (auto& f : dlyLP) f.coefficients = C::makeLowPass (sampleRate, 3000.0f);
        reset();
    }

    void reset()
    {
        for (auto& h : hist) std::fill (h.begin(), h.end(), 0.0f);
        for (auto& d : dly) std::fill (d.begin(), d.end(), 0.0f);
        hw = dw = 0; gapLeft = 0;
        for (auto& v : voices) v = Voice();
        smearVerb.reset();
        onGain = 0.0f; holdPh = 0.0f; held[0] = held[1] = 0.0f; lastClock = -1.0f;
        for (auto& f : clockLP) f.reset();
        for (auto& f : dlyLP) f.reset();
    }

    // always record (so there is material the moment you switch it on), even when off
    void listen (const float* l, const float* r, int n, bool freeze)
    {
        if (freeze) return;
        const int len = (int) hist[0].size();
        for (int i = 0; i < n; ++i)
        {
            hist[0][(size_t) hw] = l[i];
            hist[1][(size_t) hw] = r != nullptr ? r[i] : l[i];
            if (++hw >= len) hw = 0;
        }
    }

    bool isSilent() const { return onGain <= 0.0f; }

    // renders the ghosts for this block into outL / outR (overwrites)
    void render (float* outL, float* outR, int n, bool on, float slice, float chaos, float smear, float clock, bool freeze)
    {
        const float step = 1.0f / (0.05f * sr);
        if (std::abs (clock - lastClock) > 0.002f)
        {
            lastClock = clock;
            const float fc = juce::jmin (sr * 0.45f, 2500.0f + (1.0f - clock) * 9000.0f);
            for (auto& f : clockLP) f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass ((double) sr, fc);
        }
        const float hold = 1.0f + clock * clock * 6.0f;
        const float q = std::pow (2.0f, 14.0f - clock * 7.0f);

        for (int i = 0; i < n; ++i)
        {
            onGain = on ? juce::jmin (1.0f, onGain + step) : juce::jmax (0.0f, onGain - step);
            float s[2] = { 0.0f, 0.0f };

            for (int vi = 0; vi < 2; ++vi)
            {
                auto& v = voices[vi];
                if (! v.active)
                {
                    if (on && vi == 0 && --gapLeft <= 0) startEvent (v, slice, chaos, freeze);
                    else if (on && vi == 1 && voices[0].active && rnd.nextFloat() < 0.00002f + chaos * 0.00008f) startEvent (v, slice, chaos, freeze);
                    if (! v.active) continue;
                }
                const float env = window (v);
                for (int c = 0; c < 2; ++c) s[c] += read (c, v) * env;
                advance (v);
            }

            // clock: lower fidelity (sample-rate + bits), like running the pedal slow
            if (clock > 0.01f)
            {
                holdPh += 1.0f;
                if (holdPh >= hold) { holdPh -= hold; held[0] = s[0]; held[1] = s[1]; }
                for (int c = 0; c < 2; ++c) s[c] = clockLP[c].processSample (std::round (held[c] * q) / q);
            }

            // smear: blur the ghosts into a dark delay (the reverb part is added per block below)
            const int dl = (int) dly[0].size();
            int r = dw - (int) (0.31f * sr); if (r < 0) r += dl;
            for (int c = 0; c < 2; ++c)
            {
                const float rep = dlyLP[c].processSample (dly[c][(size_t) ((r + c * 997) % dl)]);
                dly[c][(size_t) dw] = s[c] + rep * smear * 0.55f;
                s[c] += rep * smear * 0.6f;
            }
            if (++dw >= dl) dw = 0;

            outL[i] = s[0] * onGain;
            if (outR != nullptr) outR[i] = s[1] * onGain;
        }

        juce::Reverb::Parameters rp;
        rp.roomSize = 0.75f; rp.damping = 0.55f; rp.width = 1.0f;
        rp.wetLevel = (1.0f / 3.0f) * smear; rp.dryLevel = 0.5f * (1.0f - 0.4f * smear);
        smearVerb.setParameters (rp);
        if (outR != nullptr) smearVerb.processStereo (outL, outR, n);
        else smearVerb.processMono (outL, n);
    }

private:
    enum Mode { Stutter, Half, Reverse, Double, Stretch };
    struct Voice
    {
        bool active = false;
        int mode = 0;
        double start = 0.0, pos = 0.0, speed = 1.0;
        int len = 0, age = 0, dur = 0;
        double grainPos = 0.0; int grainAge = 0; double grainStart[2] = { 0.0, 0.0 };
    };

    void startEvent (Voice& v, float slice, float chaos, bool freeze)
    {
        // silence between ghosts unless chaos is high (or frozen: then it keeps going)
        if (! freeze && rnd.nextFloat() < 0.3f * (1.0f - chaos))
        {
            gapLeft = (int) ((0.1f + rnd.nextFloat() * 0.5f) * (1.2f - chaos) * sr);
            return;
        }
        const float baseLen = (0.06f + slice * slice * 0.94f) * sr;
        v.len = juce::jmax (256, (int) (baseLen * (1.0f + (rnd.nextFloat() - 0.5f) * 0.6f * chaos)));
        const float r = rnd.nextFloat() * 12.0f;
        v.mode = r < 3 ? Stutter : r < 6 ? Half : r < 9 ? Reverse : r < 10 ? Double : Stretch;
        const double now = (double) hw;
        v.age = 0;
        switch (v.mode)
        {
            case Stutter: v.start = now - v.len; v.speed = 1.0; v.dur = v.len * (2 + rnd.nextInt (3)); break;
            case Half:    v.start = now - v.len; v.speed = 0.5; v.dur = v.len * 2; break;
            case Reverse: v.start = now - 2;     v.speed = -1.0; v.dur = v.len; break;
            case Double:  v.start = now - 2.0 * v.len; v.speed = 2.0; v.dur = v.len; break;
            default:      v.start = now - v.len; v.speed = 1.0; v.dur = v.len * 3; v.grainPos = 0.0; v.grainAge = 0; break;
        }
        v.pos = 0.0;
        v.active = true;
        gapLeft = 0;
    }

    float sampleAt (int c, double p) const
    {
        const int len = (int) hist[0].size();
        p = std::fmod (p, (double) len); if (p < 0) p += len;
        const int i = (int) p; const float t = (float) (p - i);
        const auto& h = hist[(size_t) c];
        return h[(size_t) i] + t * (h[(size_t) ((i + 1) % len)] - h[(size_t) i]);
    }

    float read (int c, Voice& v) const
    {
        if (v.mode == Stretch)
        {
            const double gl = 0.08 * sr;
            float y = 0.0f;
            for (int g = 0; g < 2; ++g)
            {
                const double age = std::fmod ((double) v.grainAge + g * gl * 0.5, gl);
                const float wv = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) (age / gl));
                y += wv * sampleAt (c, v.start + v.grainStart[g] + age);
            }
            return y;
        }
        if (v.mode == Stutter) return sampleAt (c, v.start + std::fmod (v.pos, (double) v.len));
        return sampleAt (c, v.start + v.pos);
    }

    void advance (Voice& v)
    {
        if (v.mode == Stretch)
        {
            const double gl = 0.08 * sr;
            for (int g = 0; g < 2; ++g)
                if (std::fmod ((double) v.grainAge + g * gl * 0.5, gl) < 1.0) v.grainStart[g] = v.grainPos;
            ++v.grainAge; v.grainPos += 0.33;                   // ~3x slower, same pitch
        }
        v.pos += v.speed;
        if (++v.age >= v.dur) v.active = false;
    }

    float window (const Voice& v) const
    {
        const int fade = juce::jmin (v.dur / 3, (int) (0.008f * sr));
        float g = 1.0f;
        if (v.age < fade) g = (float) v.age / (float) fade;
        else if (v.dur - v.age < fade) g = (float) (v.dur - v.age) / (float) fade;
        if (v.mode == Stutter)
        {
            const int inSlice = (int) std::fmod (v.pos, (double) v.len);
            const int f2 = juce::jmin (v.len / 4, (int) (0.004f * sr));
            if (inSlice < f2) g *= (float) inSlice / (float) f2;
            else if (v.len - inSlice < f2) g *= (float) (v.len - inSlice) / (float) f2;
        }
        return g * 0.9f;
    }

    float sr = 48000.0f;
    std::array<std::vector<float>, 2> hist, dly;
    int hw = 0, dw = 0, gapLeft = 0;
    Voice voices[2];
    juce::Reverb smearVerb;
    juce::Random rnd { 4321 };
    float onGain = 0.0f, holdPh = 0.0f, held[2] = { 0, 0 }, lastClock = -1.0f;
    juce::dsp::IIR::Filter<float> clockLP[2], dlyLP[2];
};
