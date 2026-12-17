#include "MkgeeProcessor.h"
#include "MkgeeEditor.h"
#include "MkgUI.h"

/*  Modelled on the documented Mk.gee chain:
      guitar -> DigiTech Drop (baritone) -> Tascam 424 cassette preamp pushed hard, NO amp / NO cab
             -> elastic compression + a doubled take on a hotter preamp setting
             -> Boss CE-2 BBD chorus + cassette wow/flutter -> dark tape echo -> distorted reverb -> cassette
    Each block is also built as its own pedal plugin so the rig can be laid out like a board in Ableton.
*/

using namespace mkgee;

const char* mkgee::moduleTitle()
{
    switch (MKGEE_MODULE)
    {
        case 1: return "MKG DROP";
        case 2: return "MKG 424";
        case 3: return "MKG CHORUS";
        case 4: return "MKG TAPE ECHO";
        case 5: return "MKG DIRT VERB";
        case 6: return "MKG CASSETTE";
        default: return "MKGEE";
    }
}

const char* mkgee::moduleSubtitle()
{
    switch (MKGEE_MODULE)
    {
        case 1: return "baritone pitch drop";
        case 2: return "cassette 4-track preamp, no amp, no cab";
        case 3: return "BBD chorus + cassette warble";
        case 4: return "dark saturating tape echo";
        case 5: return "reverb, then distortion";
        case 6: return "tape saturation, roll-off, hiss";
        default: return "424 preamp / CE-2 chorus / cassette";
    }
}

namespace
{
    constexpr int numParams = 18;
    const char* ids[numParams] = { "drop", "drive", "tone", "comp", "chorus", "chorusRate", "warble", "echo",
                                   "echoTime", "echoFb", "space", "spaceDirt", "double", "tape", "mix", "output", "verbGate", "low" };
    // which stage owns each parameter (0 = all-in-one only, -1 = every build)
    const int owner[numParams] = { stDrop, stPre, stPre, stPre, stChorus, stChorus, stChorus, stEcho,
                                   stEcho, stEcho, stVerb, stVerb, stPre, stTape, 0, -1, stVerb, stPre };

    bool inThisBuild (int k)
    {
        if (owner[k] == -1) return true;
        if (owner[k] == 0)  return MKGEE_MODULE == 0;
        return has (owner[k]);
    }

    struct Preset { const char* name; float v[numParams]; };
    const Preset presets[] = {
        //                    drop  drive tone  comp  chorus rate  warble echo  time    fb    space dirt  double tape  mix  out   gate  low
        { "Stage Clean", { 0.f,.34f,.32f,.045f,.0f,.66f,.0f,.0f,116.f,.12f,.038f,.0f,0.f,.0f,1.f,-2.f,0.f,.62f } },
        { "Stage Rainger", { 0.f,.34f,.32f,.045f,.0f,.66f,.0f,.0f,116.f,.12f,.038f,.0f,0.f,.0f,1.f,-2.f,0.f,.62f } },
        // ---- the record (exactly the first version — LOW at 0 = original voicing)
        { "Dream Police",    {  0.f, .55f, .40f, .60f, .45f, 0.8f, .35f, .22f, 150.f, .25f, .30f, .45f, .45f, .50f, 1.f,  0.f, 0.f, 0.f } },
        { "Baritone",        { -5.f, .50f, .35f, .60f, .40f, 0.7f, .30f, .20f, 140.f, .25f, .30f, .40f, .40f, .45f, 1.f,  0.f, 0.f, 0.f } },
        { "Slimy Clean",     {  0.f, .30f, .50f, .55f, .55f, 0.6f, .40f, .15f, 120.f, .20f, .20f, .20f, .30f, .35f, 1.f,  0.f, 0.f, 0.f } },
        { "424 Pushed",      {  0.f, .85f, .30f, .70f, .30f, 1.0f, .30f, .25f, 180.f, .30f, .25f, .70f, .60f, .75f, 1.f, -4.f, 0.f, 0.f } },
        { "Seasick Tape",    {  0.f, .45f, .35f, .50f, .70f, 0.4f, .80f, .30f, 260.f, .40f, .35f, .50f, .30f, .70f, 1.f,  0.f, 0.f, 0.f } },
        { "Wide Double",     {  0.f, .50f, .45f, .60f, .35f, 0.9f, .30f, .20f, 130.f, .20f, .25f, .40f, .90f, .45f, 1.f, -1.f, 0.f, 0.f } },
        // ---- taking it further — same voicing as the record (LOW stays 0), pushed in different directions
        { "Two Takes Apart", {  0.f, .50f, .40f, .60f, .40f, 0.8f, .30f, .18f, 140.f, .20f, .25f, .40f, 1.0f, .50f, 1.f, -1.f, 0.f, 0.f } },
        { "Cassette Choir",  {  0.f, .40f, .45f, .55f, .75f, .35f, .45f, .25f, 300.f, .35f, .55f, .35f, .55f, .60f, 1.f,  0.f, 0.f, 0.f } },
        { "Gated Ballad",    {  0.f, .45f, .45f, .60f, .45f, 0.8f, .30f, .10f, 120.f, .10f, .70f, .50f, .40f, .45f, 1.f, -1.f, .85f, 0.f } },
        { "Dropped & Dusty", { -3.f, .55f, .35f, .60f, .40f, 0.7f, .35f, .20f, 150.f, .25f, .30f, .45f, .40f, .65f, 1.f,  0.f, 0.f, 0.f } },
        { "Funk Ghost",      {  0.f, .35f, .55f, .75f, .30f, 1.2f, .15f, .35f,  85.f, .05f, .10f, .20f, .25f, .35f, 1.f,  1.f, 0.f, 0.f } },
        { "Melted Clock",    {  0.f, .45f, .30f, .55f, .55f, .25f, 1.0f, .25f, 350.f, .35f, .40f, .40f, .30f, .80f, 1.f,  0.f, 0.f, 0.f } },
        { "Hot 4-Track",     {  0.f, 1.0f, .35f, .80f, .30f, 1.0f, .35f, .20f, 160.f, .25f, .25f, .60f, .50f, 1.0f, 1.f, 1.f, 0.f, 0.f } },
        { "Choir Loft",      {  0.f, .40f, .45f, .55f, .50f, 0.6f, .30f, .15f, 200.f, .20f, .85f, .80f, .40f, .50f, 1.f, -2.f, 0.f, 0.f } },
        { "Long Tape Trail", {  0.f, .50f, .40f, .60f, .40f, 0.8f, .30f, .45f, 375.f, .65f, .30f, .45f, .45f, .55f, 1.f, -1.f, 0.f, 0.f } },
        { "Voice Memo",      {  0.f, .45f, .10f, .65f, .40f, 0.6f, .40f, .15f, 180.f, .20f, .25f, .40f, .30f, .95f, 1.f,  0.f, 0.f, 0.f } },
        { "Bright Jangle",   {  0.f, .40f, .80f, .55f, .50f, 1.0f, .25f, .20f, 130.f, .20f, .20f, .30f, .45f, .40f, 1.f, -1.f, 0.f, 0.f } },
        { "Stutter Slap",    {  0.f, .55f, .40f, .65f, .35f, 0.9f, .25f, .40f,  60.f, .55f, .15f, .40f, .35f, .50f, 1.f, -1.f, 0.f, 0.f } },
        { "Baritone Haze",   { -5.f, .45f, .30f, .55f, .65f, 0.4f, .50f, .30f, 260.f, .35f, .50f, .45f, .50f, .65f, 1.f,  0.f, 0.f, 0.f } },
        { "Seven Down",      { -7.f, .60f, .35f, .65f, .35f, 0.7f, .30f, .15f, 140.f, .20f, .20f, .40f, .30f, .55f, 1.f,  0.f, 0.f, 0.f } },
        { "Squashed Pop",    {  0.f, .50f, .55f, .95f, .45f, 1.6f, .20f, .20f, 120.f, .20f, .25f, .35f, .40f, .45f, 1.f, 2.f, 0.f, 0.f } },
        { "Sunday Tape",     {  0.f, .30f, .45f, .50f, .45f, 0.5f, .40f, .20f, 220.f, .25f, .35f, .25f, .35f, .55f, 1.f,  0.f, 0.f, 0.f } },
        { "Distant Room",    {  0.f, .50f, .35f, .60f, .40f, 0.7f, .30f, .25f, 250.f, .30f, .75f, .65f, .40f, .55f, 1.f, -1.f, .4f, 0.f } },
        { "Wobble Lead",     {  0.f, .70f, .45f, .70f, .60f, 3.5f, .40f, .25f, 170.f, .25f, .25f, .55f, .30f, .55f, 1.f, 0.f, 0.f, 0.f } },
        // clean, squashed, chorused verse tone in the spirit of "Daisies"; hit X-VERB for the dirty sections
        { "Daisies",         {  0.f, .32f, .50f, .75f, .60f, 0.7f, .30f, .15f, 120.f, .15f, .30f, .35f, .40f, .45f, 1.f, 2.f, 0.f, 0.f } },
    };
    constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    constexpr float pi = juce::MathConstants<float>::pi;

    inline void advance (float& ph, float inc) { ph += inc; if (ph >= twoPi) ph -= twoPi; }
    inline float tri (float ph) { const float t = ph / twoPi; return 4.0f * std::abs (t - 0.5f) - 1.0f; }
}

juce::AudioProcessorValueTreeState::ParameterLayout MkgeeProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    using A = juce::AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    const auto pct = A().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; });
    const auto& d = presets[0].v;

    struct Def { const char* name; R range; A attr; };
    const Def defs[numParams] = {
        { "Drop",        R (-7.0f, 0.0f, 1.0f),           A().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " st"; }) },
        { "424 Gain",    R (0.0f, 1.0f),                  pct },
        { "Tone",        R (0.0f, 1.0f),                  pct },
        { "Squash",      R (0.0f, 1.0f),                  pct },
        { "Chorus",      R (0.0f, 1.0f),                  pct },
        { "Chorus Rate", R (0.1f, 6.0f, 0.0f, 0.5f),      A().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " Hz"; }) },
        { "Warble",      R (0.0f, 1.0f),                  pct },
        { "Echo",        R (0.0f, 1.0f),                  pct },
        { "Echo Time",   R (40.0f, 700.0f, 0.0f, 0.5f),   A().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; }) },
        { "Repeats",     R (0.0f, 0.9f),                  pct },
        { "Space",       R (0.0f, 1.0f),                  pct },
        { "Verb Dirt",   R (0.0f, 1.0f),                  pct },
        { "Double",      R (0.0f, 1.0f),                  pct },
        { "Tape",        R (0.0f, 1.0f),                  pct },
        { "Mix",         R (0.0f, 1.0f),                  pct },
        { "Output",      R (-24.0f, 12.0f),               A().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; }) },
        { "Verb Gate",   R (0.0f, 1.0f),                  pct },
        { "Low",         R (0.0f, 1.0f),                  pct },
    };
    for (int k = 0; k < numParams; ++k)
        if (inThisBuild (k))
        {
            // pedal builds start their output at unity; the all-in-one uses the preset value
            const float def = (k == 15 && MKGEE_MODULE != 0) ? 0.0f : d[k];
            p.push_back (std::make_unique<P> (juce::ParameterID { ids[k], 1 }, defs[k].name, defs[k].range, def, defs[k].attr));
        }
   #if MKGEE_MODULE == 0
    {
        using B = juce::AudioParameterBool; using C = juce::AudioParameterChoice;
        p.push_back(std::make_unique<P>(juce::ParameterID{"send",1},"Pedal send",R(0.f,1.f),1.f,pct));
        p.push_back(std::make_unique<P>(juce::ParameterID{"flange",1},"Flanger",R(0.f,1.f),0.f,pct));
        p.push_back(std::make_unique<P>(juce::ParameterID{"midDb",1},"Mid gain",R(-12.f,12.f),0.f));
        p.push_back(std::make_unique<P>(juce::ParameterID{"midHz",1},"Mid Hz",R(250.f,5000.f,1.f,.45f),740.f));
        p.push_back(std::make_unique<P>(juce::ParameterID{"fader",1},"Channel fader",R(-36.f,6.f),0.f));
        // X-VERB: Reverb-X style. Dry stays clean; a distorted, hard-gated reverb blooms behind it (before the 424)
        p.push_back (std::make_unique<B> (juce::ParameterID { "xOn", 1 }, "X-Verb", false));
        p.push_back (std::make_unique<P> (juce::ParameterID { "xSize", 1 }, "X Size", R (0.0f, 1.0f), 0.6f, pct));
        p.push_back (std::make_unique<P> (juce::ParameterID { "xLevel", 1 }, "X Level", R (0.0f, 1.0f), 0.65f, pct));
        p.push_back (std::make_unique<P> (juce::ParameterID { "xDirt", 1 }, "X Dirt", R (0.0f, 1.0f), 0.65f, pct));
        p.push_back (std::make_unique<P> (juce::ParameterID { "xGate", 1 }, "X Gate", R (0.0f, 1.0f), 0.35f, pct));
        // MOOD: grabs short slices of what you just played and throws them back as ghosts (near the end of the chain)
        p.push_back (std::make_unique<B> (juce::ParameterID { "moodOn", 1 }, "Mood", false));
        p.push_back (std::make_unique<B> (juce::ParameterID { "moodFreeze", 1 }, "Freeze", false));
        p.push_back (std::make_unique<P> (juce::ParameterID { "moodSlice", 1 }, "Mood Slice", R (0.0f, 1.0f), 0.4f, pct));
        p.push_back (std::make_unique<P> (juce::ParameterID { "moodChaos", 1 }, "Mood Chaos", R (0.0f, 1.0f), 0.4f, pct));
        p.push_back (std::make_unique<P> (juce::ParameterID { "moodSmear", 1 }, "Mood Smear", R (0.0f, 1.0f), 0.5f, pct));
        p.push_back (std::make_unique<P> (juce::ParameterID { "moodClock", 1 }, "Mood Clock", R (0.0f, 1.0f), 0.2f, pct));
        p.push_back (std::make_unique<P> (juce::ParameterID { "moodMix", 1 }, "Mood Mix", R (0.0f, 1.0f), 0.7f, pct));
    }
   #endif
    return { p.begin(), p.end() };
}

float MkgeeProcessor::param (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    return juce::String (id) == "mix" ? 1.0f : 0.0f;
}

MkgeeProcessor::MkgeeProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MKGEE", createLayout())
{
    ch[1].chorusPhase = 1.3f;
    ch[1].wowPhase = 1.7f;
    rng.setSeed (20261117);
}

bool MkgeeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::mono() && o != juce::AudioChannelSet::stereo()) return false;
    return in == juce::AudioChannelSet::mono() || in == o;
}

void MkgeeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    srf = (float) sr;
    pitchBuf.setSize ((int) (0.1 * sr));
    dblBuf.setSize ((int) (0.05 * sr));
    pitchD = 0.0f;
    flangeLine.setSize(int(.015*sr)); flangeFeedback=flangePhase=0;
    channelMid=StageBand{};
    for(auto* m:{&pressure,&flangeMix,&midDb,&midTune,&channelLevel})m->reset(sr,.018);
    pressure.setCurrentAndTargetValue(param("send"));
    flangeMix.setCurrentAndTargetValue(param("flange"));
    midDb.setCurrentAndTargetValue(param("midDb"));
    midTune.setCurrentAndTargetValue(param("midHz"));
    channelLevel.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(param("fader")));
    inHP.reset(); stageVoice.prepare(srf);
    for (auto& t : take)
    {
        for (auto* f : { &t.preHP, &t.midBump, &t.toneLP, &t.postHP, &t.lowShelf }) f->reset();
        t.dcX = t.dcY = 0.0f;
    }
    for (auto& c : ch)
    {
        c.chorus.setSize ((int) (0.03 * sr));
        c.warble.setSize ((int) (0.03 * sr));
        c.echo.setSize ((int) (0.8 * sr));
        for (auto* f : { &c.bbdLP, &c.echoLP, &c.echoHP, &c.tapeLP, &c.hissLP, &c.verbLP, &c.verbHP, &c.headBump }) f->reset();
    }
    reverb.setSampleRate (sr);
    xv.prepare (sr);
    mood.prepare (sr);
    moodL.assign ((size_t) juce::jmax (4096, samplesPerBlock), 0.0f);
    moodR.assign ((size_t) juce::jmax (4096, samplesPerBlock), 0.0f);
    reverb.reset();

    for (auto* s : { &sDrive, &sMix, &sOut, &sEcho, &sChorus, &sWarble, &sDouble }) s->reset (sr, 0.05);
    sEchoTime.reset (sr, 0.25); // slow glide = tape-machine pitch bend when you sweep echo time
    sDrive.setCurrentAndTargetValue (param ("drive"));
    sMix.setCurrentAndTargetValue (param ("mix"));
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("output")));
    sEchoTime.setCurrentAndTargetValue (juce::jmax (40.0f, param ("echoTime")));
    sEcho.setCurrentAndTargetValue (param ("echo"));
    sChorus.setCurrentAndTargetValue (param ("chorus"));
    sWarble.setCurrentAndTargetValue (param ("warble"));
    sDouble.setCurrentAndTargetValue (param ("double"));

    // sized generously up front: hosts can deliver bigger blocks than they announce, and growing these
    // inside processBlock means allocating memory on the audio thread (= a dropout/pop under load)
    dry.setSize (2, juce::jmax (8192, samplesPerBlock));
    verbSend.setSize (2, juce::jmax (8192, samplesPerBlock));
    compEnv = 0.0f;
    updateFilters();
}

void MkgeeProcessor::updateFilters()
{
    const float tone = param ("tone"), tape = param ("tape"), low = param ("low");
    lastTone = tone; lastTape = tape; lastLow = low;
    const float nyq = srf * 0.45f;
    auto lp = [&] (float f) { return Coefs::makeLowPass (sr, juce::jmin (nyq, f)); };

    // LOW = 0 is exactly the first version's voicing. Turning it up lowers the low cuts and adds body
    // after the clipping (so the bass stays round), on the MAIN take only — the double keeps its original
    // low cut so stacking the two takes can't go phasey in the bass.
    inHP.coefficients = Coefs::makeHighPass (sr, 60.0f - 20.0f * low);

    auto preHP  = Coefs::makeHighPass (sr, 110.0f);
    auto preHPA = Coefs::makeHighPass (sr, 110.0f - 35.0f * low);
    auto mid    = Coefs::makePeakFilter (sr, 950.0f, 0.7f, juce::Decibels::decibelsToGain (4.5f - tone * 1.5f));
    auto toneA  = lp (2500.0f * std::pow (4.0f, tone));
    auto toneB  = lp (2000.0f * std::pow (3.5f, tone));    // the double take is a little darker
    auto postHP = Coefs::makeHighPass (sr, 90.0f);
    auto postHPA= Coefs::makeHighPass (sr, 90.0f - 45.0f * low);
    auto lowSh  = Coefs::makeLowShelf (sr, 140.0f, 0.75f, juce::Decibels::decibelsToGain (low * 8.0f));
    auto flat   = Coefs::makeLowShelf (sr, 140.0f, 0.75f, 1.0f);
    for (int i = 0; i < 2; ++i)
    {
        take[i].preHP.coefficients = i == 0 ? preHPA : preHP; take[i].midBump.coefficients = mid;
        take[i].toneLP.coefficients = i == 0 ? toneA : toneB; take[i].postHP.coefficients = i == 0 ? postHPA : postHP;
        take[i].lowShelf.coefficients = i == 0 ? lowSh : flat;
    }

    auto bbd = lp (4800.0f);
    auto eLP = lp (2600.0f), eHP = Coefs::makeHighPass (sr, 180.0f);
    auto tLP = lp (16000.0f - tape * 10500.0f), hLP = lp (7000.0f);
    auto vLP = lp (4500.0f), vHP = Coefs::makeHighPass (sr, 220.0f);
    // cassette head bump: tape machines swell up around 80-100 Hz
    auto bump = Coefs::makePeakFilter (sr, 90.0f, 0.9f, juce::Decibels::decibelsToGain (tape * low * 3.5f));
    for (auto& c : ch)
    {
        c.headBump.coefficients = bump;
        c.bbdLP.coefficients = bbd;
        c.echoLP.coefficients = eLP; c.echoHP.coefficients = eHP;
        c.tapeLP.coefficients = tLP; c.hissLP.coefficients = hLP;
        c.verbLP.coefficients = vLP; c.verbHP.coefficients = vHP;
    }
}

float MkgeeProcessor::Take::process (float x, float g1, float g2, float norm)
{
    float y = preHP.processSample (x);
    y = std::tanh (g1 * y);                                     // mic pre, pushed
    y = std::tanh (g2 * y + 0.2f) - std::tanh (0.2f);           // op-amp stage, asymmetric = even harmonics
    const float dc = y - dcX + 0.995f * dcY; dcX = y; dcY = dc; // DC block
    y = midBump.processSample (dc);
    y = toneLP.processSample (y);
   #if ! MKGEE_REFERENCE
    y = lowShelf.processSample (y);
   #endif
    return postHP.processSample (y) * norm;
}

// ---------------------------------------------------------------- DigiTech Drop style pitch drop
void MkgeeProcessor::doDrop (juce::AudioBuffer<float>& buf, int n, int nch, int numIn)
{
    const float drop = std::round (param ("drop"));
    const bool active = drop < -0.5f;
    const float ratio = std::pow (2.0f, drop / 12.0f);
    const float W = 0.06f * srf;
    for (int i = 0; i < n; ++i)
    {
        float x = 0.0f;
        for (int c = 0; c < numIn; ++c) x += buf.getSample (c, i);
        x /= (float) numIn;
        pitchBuf.push (x);
        if (active)
        {
            // two crossfaded grains reading a steadily growing delay
            pitchD += 1.0f - ratio;
            if (pitchD >= W) pitchD -= W;
            float d2 = pitchD + 0.5f * W; if (d2 >= W) d2 -= W;
            const float w1 = juce::square (std::sin (pi * pitchD / W));
            const float w2 = juce::square (std::sin (pi * d2 / W));
            x = pitchBuf.read (pitchD + 2.0f) * w1 + pitchBuf.read (d2 + 2.0f) * w2;
        }
        for (int c = 0; c < nch; ++c) buf.setSample (c, i, x);
    }
}

// ---------------------------------------------------------------- Tascam 424 preamp + squash + double take
void MkgeeProcessor::doPre (juce::AudioBuffer<float>& buf, int n, int nch, int numIn)
{
    const float comp = param ("comp");
    const bool stage = currentProgram.load() < 2;
    midDb.setTargetValue(param("midDb")); midTune.setTargetValue(param("midHz"));
    channelLevel.setTargetValue(juce::Decibels::decibelsToGain(param("fader")));
    const float colour=param ("tone"), weight=param ("low");
    const float atk = std::exp (-1.0f / (0.008f * srf));   // lets the pick snap through...
    const float rel = std::exp (-1.0f / (0.25f * srf));    // ...then sags back up: the "elastic" feel
    const float thr = -14.0f - comp * 24.0f;
    const float makeup = comp * 12.0f;
    float maxGr = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        dblDrift += (dblDriftTarget - dblDrift) * 0.00005f;

        const float d = sDrive.getNextValue();
        const float g1 = 1.0f + d * d * 20.0f, g2 = 1.0f + d * 2.5f;
        const float g1b = g1 * 1.8f + 1.5f, g2b = g2 * 1.3f;      // double take: hotter preamp setting
        const float normA = 1.0f / (0.35f + 0.65f * std::sqrt (g1 * g2));
        const float normB = 1.0f / (0.35f + 0.65f * std::sqrt (g1b * g2b));
        const float dbl = sDouble.getNextValue();

        float x = 0.0f;
        for (int c = 0; c < numIn; ++c) x += buf.getSample (c, i);
        x = inHP.processSample (x / (float) numIn);

        dblBuf.push (x);
        const float xb = dblBuf.read (0.017f * srf + 0.002f * srf * dblDrift);

        float a=stage ? stageVoice.tick(x,d,colour,weight)
                      : take[0].process(x,g1,g2,normA);
        if(stage){
            // Channel EQ and fader follow the input overload, so the fader
            // changes output level without undoing the playing dynamics.
            channelMid.tune(srf,midTune.getNextValue(),.88f);
            float unused;
            a+=(juce::Decibels::decibelsToGain(midDb.getNextValue())-1.f)*channelMid.tick(a,unused);
            a*=channelLevel.getNextValue();
        }
        float b = take[1].process (xb, g1b, g2b, normB);

        const float det = std::abs (a);
        compEnv = det > compEnv ? atk * compEnv + (1.0f - atk) * det : rel * compEnv + (1.0f - rel) * det;
        const float over = juce::Decibels::gainToDecibels (compEnv + 1.0e-9f) - thr;
        const float gr = over > 0.0f ? over * (stage ? comp*.85f : .75f) : 0.0f;  // 4:1
        maxGr = juce::jmax (maxGr, gr);
        const float cg = juce::Decibels::decibelsToGain (makeup - gr);
        a *= cg; b *= cg;

        if (nch == 2)
        {
            buf.setSample (0, i, a + b * dbl * 0.35f);
            buf.setSample (1, i, a * (1.0f - 0.45f * dbl) + b * dbl * 0.85f);
        }
        else buf.setSample (0, i, a + b * dbl * 0.5f);
    }
    grMeter.store (maxGr);
}

// ---------------------------------------------------------------- CE-2 chorus + cassette wow/flutter
void MkgeeProcessor::doChorus (juce::AudioBuffer<float>& buf, int n, int nch)
{
    const bool directStage=currentProgram.load()<2;
    const float chorInc = twoPi * param ("chorusRate") / srf;
    const float wowInc[2] = { twoPi * 0.55f / srf, twoPi * 0.47f / srf };
    const float flutInc = twoPi * 7.0f / srf;
    for (int i = 0; i < n; ++i)
    {
        const float cho = sChorus.getNextValue();
        const float wb = sWarble.getNextValue();
        const float flut = std::sin (flutPhase);
        for (int c = 0; c < nch; ++c)
        {
            auto& s = ch[c];
            s.drift += (s.driftTarget - s.drift) * 0.00005f;
            float y = buf.getSample (c, i);

            // triangle-swept BBD delay mixed with dry, wet darkened by the bucket brigade
            s.chorus.push (y);
            const float cd = 0.006f * srf + 0.0032f * srf * tri (s.chorusPhase) * (0.4f + 0.6f * cho);
            const float wet = s.bbdLP.processSample (s.chorus.read (cd));
            y = (y + cho * wet) / (1.0f + 0.5f * cho);
            advance (s.chorusPhase, chorInc);

            // cassette wow + flutter; each side drifts on its own, never quite in tune
            const float lfo = 0.7f * std::sin (s.wowPhase) + 0.5f * s.drift;
            s.warble.push (y);
            const float delayed=s.warble.read (0.004f * srf + wb * (0.0022f * srf * lfo + 0.00008f * srf * flut));
            y += (delayed-y)*(directStage ? juce::jmin(1.f,wb*4.f) : 1.f);
            advance (s.wowPhase, wowInc[c]);

            buf.setSample (c, i, y);
        }
        advance (flutPhase, flutInc);
    }
}

// ---------------------------------------------------------------- dark saturating tape echo
void MkgeeProcessor::doEcho (juce::AudioBuffer<float>& buf, int n, int nch)
{
    const float fb = param ("echoFb");
    for (int i = 0; i < n; ++i)
    {
        const float echoMix = sEcho.getNextValue();
        const float echoMs = sEchoTime.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            auto& s = ch[c];
            float y = buf.getSample (c, i);
            const float t = echoMs * 0.001f * srf * (1.0f + 0.003f * std::sin (s.wowPhase) + 0.002f * s.drift);
            const float r = s.echo.read (t);
            s.echo.push (s.echoLP.processSample (s.echoHP.processSample (y + std::tanh (r * fb * 1.1f) / 1.1f)));
            buf.setSample (c, i, y + r * echoMix * 0.85f);
        }
        if (! has (stChorus)) // keep the echo's own wow moving when the chorus stage isn't in this build
            for (int c = 0; c < nch; ++c) advance (ch[c].wowPhase, twoPi * 0.5f / srf);
    }
}

// ---------------------------------------------------------------- distorted reverb
void MkgeeProcessor::doVerb (juce::AudioBuffer<float>& buf, int n, int nch)
{
    const float space = param ("space"), dirt = param ("spaceDirt");
    if (space <= 0.001f) { reverb.reset(); return; }

    for (int c = 0; c < nch; ++c) verbSend.copyFrom (c, 0, buf, c, 0, n);
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.55f + space * 0.3f;
    rp.damping = 0.5f;
    rp.wetLevel = 1.0f / 3.0f;   // juce::Reverb scales wet by 3
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    reverb.setParameters (rp);
    if (nch == 2) reverb.processStereo (verbSend.getWritePointer (0), verbSend.getWritePointer (1), n);
    else          reverb.processMono (verbSend.getWritePointer (0), n);

    // gate: the tail is chopped off shortly after you stop hitting the strings (80s gated verb)
    const float gate = param ("verbGate");
    const int holdLen = (int) ((0.06f + (1.0f - gate) * 0.45f) * srf);
    const float att = std::exp (-1.0f / (0.002f * srf)), relE = std::exp (-1.0f / (0.05f * srf));
    const float closeStep = 1.0f / (0.025f * srf);

    const float k = 1.0f + dirt * 12.0f;
    const float kn = 1.0f / std::pow (k, 0.7f);
    for (int i = 0; i < n; ++i)
    {
        float g = 1.0f;
        if (gate > 0.001f)
        {
            float det = 0.0f;
            for (int c = 0; c < nch; ++c) det = juce::jmax (det, std::abs (buf.getSample (c, i)));
            gateEnv = det > gateEnv ? att * gateEnv + (1.0f - att) * det : relE * gateEnv + (1.0f - relE) * det;
            if (gateEnv > 0.02f) gateCount = holdLen;
            if (gateCount > 0) { --gateCount; gateGain = 1.0f; }
            else gateGain = juce::jmax (0.0f, gateGain - closeStep);
            g = gateGain;
        }
        for (int c = 0; c < nch; ++c)
        {
            auto& s = ch[c];
            float w = std::tanh (verbSend.getSample (c, i) * k) * kn;
            w = s.verbLP.processSample (s.verbHP.processSample (w));
            buf.addSample (c, i, w * space * 0.8f * g);
        }
    }
}

// ---------------------------------------------------------------- cassette tape
void MkgeeProcessor::doTape (juce::AudioBuffer<float>& buf, int n, int nch)
{
    const float tape = param ("tape");
    const float k = 1.0f + tape * 2.0f;
    for (int i = 0; i < n; ++i)
    {
        const float noise = (rng.nextFloat() * 2.0f - 1.0f) * tape * 0.0012f;
        for (int c = 0; c < nch; ++c)
        {
            auto& s = ch[c];
            float y = std::tanh (buf.getSample (c, i) * k) / k;
            #if MKGEE_REFERENCE
            buf.setSample (c, i, s.tapeLP.processSample (y) + s.hissLP.processSample (noise));
           #else
            buf.setSample (c, i, s.headBump.processSample (s.tapeLP.processSample (y)) + s.hissLP.processSample (noise));
           #endif
        }
    }
}

void MkgeeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    int numIn = juce::jlimit (1, 2, getTotalNumInputChannels());
    const int nch = juce::jmin (2, buffer.getNumChannels());
    if (n == 0 || nch == 0) return;

    if (numIn == 1 && nch == 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    if (dry.getNumSamples() < n) { dry.setSize (2, n, false, false, true); verbSend.setSize (2, n, false, false, true); }
    for (int c = 0; c < nch; ++c) dry.copyFrom (c, 0, buffer, c, 0, n);
    numIn = juce::jmin (numIn, nch);

    if (std::abs (param ("tone") - lastTone) > 0.002f || std::abs (param ("tape") - lastTape) > 0.002f
        || std::abs (param ("low") - lastLow) > 0.01f) updateFilters();

    sDrive.setTargetValue (param ("drive"));
    sMix.setTargetValue (param ("mix"));
    sOut.setTargetValue (juce::Decibels::decibelsToGain (param ("output")));
    sEchoTime.setTargetValue (juce::jmax (40.0f, param ("echoTime")));
    sEcho.setTargetValue (param ("echo"));
    sChorus.setTargetValue (param ("chorus"));
    sWarble.setTargetValue (param ("warble"));
    sDouble.setTargetValue (param ("double"));

    // slow random drift targets for the "never quite in tune" movement
    driftCounter -= n;
    if (driftCounter <= 0)
    {
        for (auto& c : ch) c.driftTarget = rng.nextFloat() * 2.0f - 1.0f;
        dblDriftTarget = rng.nextFloat() * 2.0f - 1.0f;
        driftCounter = (int) (srf * 0.4f);
    }

    if (has (stDrop))   doDrop (buffer, n, nch, numIn);
   #if MKGEE_MODULE == 0 && ! MKGEE_REFERENCE
    if(currentProgram.load()<2)board(buffer,n,nch);
    doXVerb (buffer, n, nch);
   #endif
    if (has (stPre))    doPre (buffer, n, nch, has (stDrop) ? 1 : numIn);
    if (has (stChorus)) doChorus (buffer, n, nch);
    if (has (stEcho))   doEcho (buffer, n, nch);
    if (has (stVerb))   doVerb (buffer, n, nch);
   #if MKGEE_MODULE == 0 && ! MKGEE_REFERENCE
    doMood (buffer, n, nch);
   #endif
    if (has (stTape) && (currentProgram.load()>=2 || param("tape")>0.f))
        doTape (buffer, n, nch);

    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float m = sMix.getNextValue();
        const float og = sOut.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            const float y = (dry.getSample (c, i) * (1.0f - m) + buffer.getSample (c, i) * m) * og;
            buffer.setSample (c, i, y);
            peak = juce::jmax (peak, std::abs (y));
        }
    }
    outMeter.store (peak);

    for (int c = nch; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

int MkgeeProcessor::getNumPrograms() { return numPresets; }

const juce::String MkgeeProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, numPresets) ? presets[i].name : "";
}

void MkgeeProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, numPresets)) return;
    currentProgram = i;
    if (i < 2 || apvts.getRawParameterValue ("xOn")->load() > 0.5f)
    {
        for (auto id : {"xOn", "moodOn", "moodFreeze"})
            apvts.getParameter (id)->setValueNotifyingHost (0.f);
        if (i < 2)
        {
            for(auto id:{"send","flange","midDb","midHz","fader"}){
                auto* v=apvts.getParameter(id);v->setValueNotifyingHost(v->getDefaultValue());
            }
            apvts.getParameter ("xSize")->setValueNotifyingHost (.23f);
            apvts.getParameter ("xLevel")->setValueNotifyingHost (.67f);
            apvts.getParameter ("xDirt")->setValueNotifyingHost (.91f);
            apvts.getParameter ("xGate")->setValueNotifyingHost (.73f);
            apvts.getParameter ("xOn")->setValueNotifyingHost (i == 1 ? 1.f : 0.f);
        }
    }
    for (int k = 0; k < numParams; ++k)
    {
        if (k == 15 && MKGEE_MODULE != 0) continue; // pedals keep their own output level
        if (auto* p = apvts.getParameter (ids[k]))
            p->setValueNotifyingHost (p->convertTo0to1 (presets[i].v[k]));
    }
}

void MkgeeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void MkgeeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) vt.getProperty ("program", 0);
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* MkgeeProcessor::createEditor()
{
   #if MKGEE_MODULE == 0
    return new MkgPanelEditor (*this, apvts, "MKGEE", "424 preamp / CE-2 chorus / cassette",
        { { { "PREAMP", { { "drop", "DROP" }, { "drive", "424 GAIN" }, { "tone", "TONE" }, { "comp", "SQUASH" } } },
            { "WOBBLE", { { "chorus", "CHORUS" }, { "chorusRate", "RATE" }, { "warble", "WARBLE" }, { "double", "DOUBLE" } } } },
          { { "SPACE", { { "echo", "ECHO" }, { "echoTime", "TIME" }, { "echoFb", "REPEATS" }, { "space", "SPACE" }, { "spaceDirt", "VERB DIRT" }, { "verbGate", "GATE" } } },
            { "CASSETTE", { { "tape", "TAPE" }, { "mix", "MIX" }, { "output", "OUTPUT" } } } },
          { { "X-VERB", { { "xOn", "X-VERB" }, { "xSize", "SIZE" }, { "xLevel", "LEVEL" }, { "xDirt", "DIRT" }, { "xGate", "GATE" } } },
            { "MOOD", { { "moodOn", "MOOD" }, { "moodFreeze", "FREEZE" }, { "moodSlice", "SLICE" }, { "moodChaos", "CHAOS" }, { "moodSmear", "SMEAR" }, { "moodClock", "CLOCK" }, { "moodMix", "MIX" } } } } },
        [this] { return outMeter.load(); }, true);
   #else
    return new MkgeeEditor (*this);
   #endif
}

// ---------------------------------------------------------------- X-VERB (only runs when switched on / ringing out)
void MkgeeProcessor::board(juce::AudioBuffer<float>& buf,int n,int nch)
{
    flangeMix.setTargetValue(param("flange"));
    for(int i=0;i<n;++i){
        float x=buf.getSample(0,i), m=flangeMix.getNextValue();
        const float delay=srf*(.0022f+.00184f*std::sin(flangePhase));
        float sweep=flangeLine.read(delay);
        flangeFeedback+=.53f*(sweep-flangeFeedback);
        flangeLine.push(x-.64f*flangeFeedback*m);
        advance(flangePhase,twoPi*.185f/srf);
        float y=(x+.87f*m*sweep)/(1.f+.42f*m);
        for(int c=0;c<nch;c++)buf.setSample(c,i,y);
    }
}

void MkgeeProcessor::doXVerb (juce::AudioBuffer<float>& buf, int n, int nch)
{
    pressure.setTargetValue(param("send"));
    const bool on = param ("xOn") > 0.5f;
    const bool stage=currentProgram.load()<2;
    if (!on && xv.isSilent() && (!stage || xv.drained())) return;
    const float size = param ("xSize"), lvl = param ("xLevel"), dirt = param ("xDirt"), gate = param ("xGate");
    for (int i = 0; i < n; ++i)
    {
        float x = 0.0f;
        for (int c = 0; c < nch; ++c) x += buf.getSample (c, i);
        const float out = xv.process (x / (float) nch, on, size, lvl, dirt, gate, stage, pressure.getNextValue());
        for (int c = 0; c < nch; ++c) buf.addSample (c, i, out);
    }
}

// ---------------------------------------------------------------- MOOD ghosts (listens always, adds only when on)
void MkgeeProcessor::doMood (juce::AudioBuffer<float>& buf, int n, int nch)
{
    const bool freeze = param ("moodFreeze") > 0.5f;
    const bool on = param ("moodOn") > 0.5f || freeze;      // FREEZE switches MOOD on by itself
    mood.listen (buf.getReadPointer (0), nch > 1 ? buf.getReadPointer (1) : nullptr, n, freeze);   // read-only
    if (! on && mood.isSilent()) return;                    // off = buffer untouched
    if ((int) moodL.size() < n) { moodL.resize ((size_t) n); moodR.resize ((size_t) n); }
    mood.render (moodL.data(), nch > 1 ? moodR.data() : nullptr, n, on,
                 param ("moodSlice"), param ("moodChaos"), param ("moodSmear"), param ("moodClock"), freeze);
    const float mix = param ("moodMix") * 1.8f;
    for (int i = 0; i < n; ++i)
    {
        buf.addSample (0, i, moodL[(size_t) i] * mix);
        if (nch > 1) buf.addSample (1, i, moodR[(size_t) i] * mix);
    }
}


#if ! MKGEE_NO_PLUGIN_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MkgeeProcessor(); }
#endif
