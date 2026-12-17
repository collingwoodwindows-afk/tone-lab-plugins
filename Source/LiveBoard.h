#pragma once
#include "MkgUI.h"

// A performance surface for the existing channel. The full editor and this
// view attach to the same parameters, so editing either has a single owner.
struct LiveBoard final : juce::Component,private juce::Timer {
    using Param=juce::RangedAudioParameter;
    struct Dial {
        juce::Slider knob;
        juce::Label caption;
        std::unique_ptr<juce::SliderParameterAttachment> binding;
    };
    std::array<Dial,15> dials;
    juce::TextButton stomp{"REVERB X"},cloud{"MOOD"},hold{"FREEZE"};
    std::unique_ptr<juce::ButtonParameterAttachment> bx,bm,bh;
    juce::AudioProcessor& source;
    Param& find(const juce::String& id){
        for(auto* p:source.getParameters())
            if(auto* r=dynamic_cast<Param*>(p);r && r->getParameterID()==id)return *r;
        jassertfalse;
        return *dynamic_cast<Param*>(source.getParameters()[0]);
    }
    MkgLook boardLook;
    ~LiveBoard()override{stopTimer();setLookAndFeel(nullptr);}
    explicit LiveBoard(juce::AudioProcessor& src):source(src){
        setLookAndFeel(&boardLook);
        using namespace juce;
        const char* ids[]={"drop","flange","moodMix","echo","space","send","xSize","xDirt","xGate","xLevel","drive","low","midHz","midDb","fader"};
        const char* labels[]={"DROP","FLANGER","MOOD MIX","ECHO","ROOM","SEND","SIZE","DIRT","GATE","RETURN","TRIM","BODY","MID HZ","MID dB","FADER"};
        for(int i=0;i<15;++i){
            auto& dial=dials[i];auto& k=dial.knob;auto& p=find(ids[i]);
            addAndMakeVisible(k);addAndMakeVisible(dial.caption);
            dial.caption.setText(labels[i],dontSendNotification);
            dial.caption.setJustificationType(Justification::centred);
            dial.caption.setFont(FontOptions(13.f,Font::bold));
            k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle(Slider::TextBoxBelow,false,87,20);
            dial.binding=std::make_unique<SliderParameterAttachment>(p,k);
            k.setDoubleClickReturnValue(true,p.convertFrom0to1(p.getDefaultValue()));
            if(i>=12){
                k.textFromValueFunction=[i](double x){return String(x,i==12?0:1)+(i==12?" Hz":" dB");};
                k.updateText();
            }
            k.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
            k.setColour(Slider::textBoxTextColourId,Colour(0xffc9c0ae));
        }
        auto wire=[this](TextButton& b,const char* id){
            addAndMakeVisible(b);b.setClickingTogglesState(true);
            return std::make_unique<ButtonParameterAttachment>(find(id),b);
        };
        bx=wire(stomp,"xOn");bm=wire(cloud,"moodOn");bh=wire(hold,"moodFreeze");
        setSize(1016,555); startTimerHz(16);
    }
    void timerCallback()override{repaint(0,177,245,197);}
    void resized()override{
        for(int i=0;i<15;++i){
            int x=240+153*(i%5),y=185*(i/5);
            dials[i].caption.setBounds(x,y+17,153,23);
            dials[i].knob.setBounds(x+9,y+39,135,127);
        }
        cloud.setBounds(25,118,94,36);hold.setBounds(125,118,92,36);
        stomp.setBounds(25,290,192,49);
    }
    void paint(juce::Graphics& g)override{
        using namespace juce;using namespace mkgcol;
        const char* titles[]={"Motion","Rainger","Portastudio"};
        const char* notes[]={"01    /    INPUT & SPACE","02    /    GATED RETURN","03    /    MIXER CHANNEL"};
        for(int i=0;i<3;++i){
            int y=185*i;
            g.setColour(i==1?Colour(0xff17282b):panel);
            g.fillRoundedRectangle(4.f,float(y+4),1008.f,176.f,12.f);
            g.setColour(i==1?Colour(0xff87d6cd):amber);g.setFont(FontOptions(13.f,Font::bold));
            g.drawText(notes[i],25,y+22,207,20,Justification::centredLeft);
            g.setColour(cream);g.setFont(FontOptions(30.f,Font::bold));
            g.drawText(titles[i],24,y+48,202,42,Justification::centredLeft);
            g.setColour(cream.withAlpha(.12f));g.fillRect(232,y+25,1,133);
        }
        g.setColour(stomp.getToggleState()?Colour(0xff88ffda):edge);
        g.fillEllipse(196.f,248.f,11.f,11.f);
        g.setColour(dim);g.setFont(FontOptions(14.f));
        g.drawText("Trim sets breakup",25,477,201,22,Justification::centredLeft);
        g.drawText("Fader sets level",25,500,201,22,Justification::centredLeft);
    }
};
