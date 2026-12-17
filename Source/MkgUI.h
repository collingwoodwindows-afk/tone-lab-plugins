#pragma once
// Shared look + a generic "pedal" editor that lays out any APVTS as knobs / menus / buttons.
#include <juce_audio_processors/juce_audio_processors.h>

namespace mkgcol
{
    const juce::Colour bg     { 0xff17140f };
    const juce::Colour panel  { 0xff221d16 };
    const juce::Colour edge   { 0xff3a3226 };
    const juce::Colour cream  { 0xffeee3cc };
    const juce::Colour dim    { 0xff9c8f78 };
    const juce::Colour amber  { 0xffe39b3d };
    const juce::Colour rust   { 0xffb5532e };
}

class MkgLook : public juce::LookAndFeel_V4
{
public:
    MkgLook()
    {
        using namespace mkgcol;
        setColour (juce::Slider::textBoxTextColourId, cream);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::backgroundColourId, panel);
        setColour (juce::ComboBox::outlineColourId, edge);
        setColour (juce::ComboBox::textColourId, cream);
        setColour (juce::ComboBox::arrowColourId, amber);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, cream);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, amber.withAlpha (0.35f));
        setColour (juce::Label::textColourId, cream);
        setColour (juce::TextButton::buttonColourId, panel);
        setColour (juce::TextButton::buttonOnColourId, amber);
        setColour (juce::TextButton::textColourOffId, cream);
        setColour (juce::TextButton::textColourOnId, bg);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (juce::FontOptions (12.0f));
        l->setColour (juce::Label::textColourId, mkgcol::dim);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        return l;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override
    {
        using namespace mkgcol;
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float ang = start + pos * (end - start);

        juce::Path track, val;
        track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, end, true);
        val.addCentredArc   (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, ang, true);
        g.setColour (edge);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (amber);
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r - 9.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3328), c.x, c.y - br,
                                                 juce::Colour (0xff15120d), c.x, c.y + br, false));
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

        juce::Path p;
        p.addRoundedRectangle (-1.5f, -br + 3.0f, 3.0f, br * 0.45f, 1.5f);
        g.setColour (cream);
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }
};

// Generic editor: rows of controls grouped into titled panels.
class MkgPanelEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    struct Control { const char* id; const char* label; };
    struct Group { const char* title; std::vector<Control> controls; };

    MkgPanelEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state,
                    juce::String titleText, juce::String subText, std::vector<std::vector<Group>> rowsIn,
                    std::function<float()> meterFn = {}, bool showPresets = false)
        : AudioProcessorEditor (p), apvts (state), title (std::move (titleText)), sub (std::move (subText)),
          meter (std::move (meterFn))
    {
        setLookAndFeel (&look);
        if (showPresets && p.getNumPrograms() > 1)
        {
            for (int i = 0; i < p.getNumPrograms(); ++i) presets.addItem (p.getProgramName (i), i + 1);
            presets.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
            presets.onChange = [this, &p] { p.setCurrentProgram (presets.getSelectedId() - 1); };
            addAndMakeVisible (presets);
        }
        int maxRowW = 0;
        for (auto& rowGroups : rowsIn)
        {
            Row row;
            int rowW = 0;
            for (auto& gdef : rowGroups)
            {
                GroupUI g;
                g.title = gdef.title;
                for (auto& c : gdef.controls) g.items.push_back (makeItem (c));
                rowW += (int) g.items.size() * cellW + 28;
                row.groups.push_back (std::move (g));
            }
            maxRowW = juce::jmax (maxRowW, rowW);
            rows.push_back (std::move (row));
        }
        setSize (juce::jmax (520, maxRowW + 32), 80 + (int) rows.size() * 170);
        startTimerHz (30);
    }

    ~MkgPanelEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        using namespace mkgcol;
        g.fillAll (bg);
        auto top = getLocalBounds().removeFromTop (70).reduced (24, 0);
        g.setColour (cream);
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.drawText (title, top.removeFromLeft (230), juce::Justification::centredLeft);
        if (meter)
        {
            auto m = top.removeFromRight (150).withSizeKeepingCentre (150, 12).toFloat();
            const float db = juce::Decibels::gainToDecibels (shown, -60.0f);
            g.setColour (edge); g.fillRoundedRectangle (m, 3.0f);
            g.setColour (shown > 0.98f ? rust : amber);
            g.fillRoundedRectangle (m.withWidth (m.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f)), 3.0f);
        }
        g.setColour (dim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (sub, presets.isVisible() ? top.withWidth (juce::jmax (0, getWidth() / 2 - 270)) : top, juce::Justification::centredLeft);

        for (auto& row : rows)
            for (auto& gr : row.groups)
            {
                auto a = gr.area.toFloat();
                g.setColour (panel); g.fillRoundedRectangle (a, 10.0f);
                g.setColour (edge);  g.drawRoundedRectangle (a, 10.0f, 1.0f);
                g.setColour (amber);
                g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                g.drawText (gr.title, gr.area.withHeight (26).reduced (14, 0), juce::Justification::centredLeft);
            }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16);
        if (presets.isVisible())
            presets.setBounds (area.withHeight (54).withSizeKeepingCentre (230, 30).withX (getWidth() / 2 + 20));
        area.removeFromTop (60);
        for (auto& row : rows)
        {
            auto r = area.removeFromTop (160);
            area.removeFromTop (10);
            for (auto& gr : row.groups)
            {
                gr.area = r.removeFromLeft ((int) gr.items.size() * cellW + 16);
                r.removeFromLeft (12);
                auto inner = gr.area.reduced (8).withTrimmedTop (20);
                for (auto& it : gr.items)
                {
                    auto cell = inner.removeFromLeft (cellW);
                    it->label.setBounds (cell.removeFromTop (18));
                    if (it->slider)      it->slider->setBounds (cell.reduced (4, 0));
                    else if (it->combo)  it->combo->setBounds (cell.withSizeKeepingCentre (cellW - 8, 28));
                    else if (it->button) it->button->setBounds (cell.withSizeKeepingCentre (cellW - 12, 44));
                }
            }
        }
    }

private:
    static constexpr int cellW = 96;

    struct Item
    {
        juce::Label label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::TextButton> button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
    };
    struct GroupUI { juce::String title; std::vector<std::unique_ptr<Item>> items; juce::Rectangle<int> area; };
    struct Row { std::vector<GroupUI> groups; };

    std::unique_ptr<Item> makeItem (const Control& c)
    {
        auto it = std::make_unique<Item>();
        it->label.setText (c.label, juce::dontSendNotification);
        it->label.setJustificationType (juce::Justification::centred);
        it->label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        addAndMakeVisible (it->label);
        auto* prm = apvts.getParameter (c.id);
        jassert (prm != nullptr);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (prm))
        {
            it->combo = std::make_unique<juce::ComboBox>();
            it->combo->addItemList (choice->choices, 1);
            addAndMakeVisible (*it->combo);
            it->ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, c.id, *it->combo);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (prm) != nullptr)
        {
            it->button = std::make_unique<juce::TextButton> (c.label);
            it->button->setClickingTogglesState (true);
            addAndMakeVisible (*it->button);
            it->ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, c.id, *it->button);
            it->label.setText ("", juce::dontSendNotification);
        }
        else
        {
            it->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            it->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
            addAndMakeVisible (*it->slider);
            it->sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, c.id, *it->slider);
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                it->slider->setDoubleClickReturnValue (true, (double) rp->convertFrom0to1 (rp->getDefaultValue()));
        }
        return it;
    }

    void timerCallback() override
    {
        if (presets.isVisible() && title=="MKGEE" && !presets.isPopupActive()){
            int id=getAudioProcessor()->getCurrentProgram()+1;
            if(id!=presets.getSelectedId())presets.setSelectedId(id,juce::dontSendNotification);
        }
        if (! meter) return;
        shown = juce::jmax (meter(), shown * 0.92f);
        repaint (getLocalBounds().removeFromTop (70));
    }

    juce::AudioProcessorValueTreeState& apvts;
    MkgLook look;
    juce::String title, sub;
    std::function<float()> meter;
    float shown = 0.0f;
    juce::ComboBox presets;
    std::vector<Row> rows;
};
