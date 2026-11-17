#include "MkgeeEditor.h"

namespace col
{
    const juce::Colour bg     { 0xff17140f };
    const juce::Colour panel  { 0xff221d16 };
    const juce::Colour edge   { 0xff3a3226 };
    const juce::Colour cream  { 0xffeee3cc };
    const juce::Colour dim    { 0xff9c8f78 };
    const juce::Colour amber  { 0xffe39b3d };
    const juce::Colour rust   { 0xffb5532e };
}

MkgeeLook::MkgeeLook()
{
    setColour (juce::Slider::textBoxTextColourId, col::cream);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, col::panel);
    setColour (juce::ComboBox::outlineColourId, col::edge);
    setColour (juce::ComboBox::textColourId, col::cream);
    setColour (juce::ComboBox::arrowColourId, col::amber);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::amber.withAlpha (0.35f));
    setColour (juce::Label::textColourId, col::cream);
}

juce::Label* MkgeeLook::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (12.0f));
    l->setColour (juce::Label::textColourId, col::dim);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

void MkgeeLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float start, float end, juce::Slider&)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);

    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, end, true);
    val.addCentredArc   (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, ang, true);
    g.setColour (col::edge);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::amber);
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float br = r - 9.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3328), c.x, c.y - br,
                                             juce::Colour (0xff15120d), c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

    juce::Path p;
    p.addRoundedRectangle (-1.5f, -br + 3.0f, 3.0f, br * 0.45f, 1.5f);
    g.setColour (col::cream);
    g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

namespace
{
    constexpr int knobW = 100;
}

MkgeeEditor::MkgeeEditor (MkgeeProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);

    struct Def { const char* id; const char* name; int section; };
    const Def defs[] = {
        { "drop", "DROP", 0 }, { "drive", "424 GAIN", 0 }, { "tone", "TONE", 0 }, { "comp", "SQUASH", 0 },
        { "chorus", "CHORUS", 1 }, { "chorusRate", "RATE", 1 }, { "warble", "WARBLE", 1 }, { "double", "DOUBLE", 1 },
        { "echo", "ECHO", 2 }, { "echoTime", "TIME", 2 }, { "echoFb", "REPEATS", 2 }, { "space", "SPACE", 2 }, { "spaceDirt", "VERB DIRT", 2 }, { "verbGate", "GATE", 2 },
        { "tape", "TAPE", 3 }, { "mix", "MIX", 3 }, { "output", "OUTPUT", 3 },
    };
    const char* titles[] = { "PREAMP", "WOBBLE", "SPACE", "CASSETTE" };

    int lastSection = -1;
    for (auto& d : defs)
    {
        auto* param = proc.apvts.getParameter (d.id);
        if (param == nullptr) continue;

        if (d.section != lastSection)
        {
            sections.push_back ({ titles[d.section], (int) knobs.size(), 0, {} });
            lastSection = d.section;
        }
        sections.back().count++;

        auto k = std::make_unique<Knob>();
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
        k->label.setText (d.name, juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        k->label.setColour (juce::Label::textColourId, col::cream);
        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);
        k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, d.id, k->slider);
        k->slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
        knobs.push_back (std::move (k));
    }

    // a pedal is one panel titled after itself
    if (MKGEE_MODULE != 0)
    {
        sections.clear();
        sections.push_back ({ mkgee::moduleTitle(), 0, (int) knobs.size(), {} });
    }

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    if (MKGEE_MODULE == 0) setSize (1000, 470);
    else                   setSize (juce::jmax (560, (int) knobs.size() * knobW + 64), 290);
    startTimerHz (30);
}

MkgeeEditor::~MkgeeEditor() { setLookAndFeel (nullptr); }

void MkgeeEditor::timerCallback()
{
    grShown  = juce::jmax (proc.grMeter.load(), grShown * 0.9f);
    outShown = juce::jmax (proc.outMeter.load(), outShown * 0.92f);
    repaint (getLocalBounds().removeFromTop (70));
}

void MkgeeEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);

    auto top = getLocalBounds().removeFromTop (70).reduced (24, 0);
    g.setColour (col::cream);
    g.setFont (juce::FontOptions (MKGEE_MODULE == 0 ? 34.0f : 24.0f, juce::Font::bold));
    const int titleW = MKGEE_MODULE == 0 ? 170 : 200;
    g.drawText (mkgee::moduleTitle(), top.removeFromLeft (titleW), juce::Justification::centredLeft);

    // meters: squash (gain reduction) when there is a compressor, plus output
    auto meters = top.removeFromRight (170).reduced (0, 20);
    auto drawMeter = [&] (juce::Rectangle<int> r, const char* label, float frac, juce::Colour c)
    {
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (label, r.removeFromLeft (44), juce::Justification::centredLeft);
        auto bar = r.reduced (0, 4).toFloat();
        g.setColour (col::edge);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (c);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, frac)), 3.0f);
    };
    const float outDb = juce::Decibels::gainToDecibels (outShown, -60.0f);
    if (mkgee::has (mkgee::stPre))
    {
        drawMeter (meters.removeFromTop (meters.getHeight() / 2), "SQUASH", grShown / 20.0f, col::rust);
        drawMeter (meters, "OUT", (outDb + 60.0f) / 60.0f, outShown > 0.98f ? col::rust : col::amber);
    }
    else
        drawMeter (meters.withSizeKeepingCentre (meters.getWidth(), 14), "OUT", (outDb + 60.0f) / 60.0f,
                   outShown > 0.98f ? col::rust : col::amber);

    if (MKGEE_MODULE == 0)
    {
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (mkgee::moduleSubtitle(), top.removeFromLeft (260), juce::Justification::centredLeft);
    }

    for (auto& s : sections)
    {
        auto a = s.area.toFloat();
        g.setColour (col::panel);
        g.fillRoundedRectangle (a, 10.0f);
        g.setColour (col::edge);
        g.drawRoundedRectangle (a, 10.0f, 1.0f);
        g.setColour (col::amber);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        const juce::String t = MKGEE_MODULE == 0 ? s.title : juce::String (mkgee::moduleSubtitle()).toUpperCase();
        g.drawText (t, s.area.withHeight (26).reduced (14, 0), juce::Justification::centredLeft);
    }
}

void MkgeeEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    auto header = area.removeFromTop (54);
    if (MKGEE_MODULE == 0)
        presetBox.setBounds (header.withSizeKeepingCentre (220, 30).withX (header.getCentreX() + 40));
    else
        presetBox.setVisible (false); // pedals follow the rig; presets live on the all-in-one

    auto layoutRow = [&] (juce::Rectangle<int> row, std::vector<int> secIdx)
    {
        for (int si : secIdx)
        {
            auto& s = sections[(size_t) si];
            s.area = row.removeFromLeft (s.count * knobW + 16);
            row.removeFromLeft (12);
            auto inner = s.area.reduced (8).withTrimmedTop (20);
            for (int k = 0; k < s.count; ++k)
            {
                auto cell = inner.removeFromLeft (knobW);
                auto& kn = *knobs[(size_t) (s.first + k)];
                kn.label.setBounds (cell.removeFromTop (18));
                kn.slider.setBounds (cell.reduced (4, 0));
            }
        }
    };
    area.removeFromTop (6);
    if (sections.size() == 4)
    {
        const int rowH = (area.getHeight() - 12) / 2;
        layoutRow (area.removeFromTop (rowH), { 0, 1 });
        area.removeFromTop (12);
        layoutRow (area.removeFromTop (rowH), { 2, 3 });
    }
    else
    {
        layoutRow (area, { 0 });
    }
}
