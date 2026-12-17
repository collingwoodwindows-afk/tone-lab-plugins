#include "AllInOneBase.h"
#include "StageLevel.h"
#include "Drift/Print.hpp"
namespace drift {
#include "Drift/engine.hpp"
}
using namespace juce;
#define FACTORY(x) AudioProcessor* JUCE_CALLTYPE make##x();
FACTORY(Mkgee) FACTORY(Khruangbin) FACTORY(OceanAlley) FACTORY(Whitehorse)
FACTORY(Mood) FACTORY(Synth) FACTORY(Vox) FACTORY(Olivia) FACTORY(Box)

struct DriftBank final : AllInOneBase {
    drift::Engine core{};
    float v[drift::N]{};
    static auto layout() -> AudioProcessorValueTreeState::ParameterLayout {
        PL params;
        for(int i=0;i<drift::N;i++){
            auto l=drift::labels[i];
            addF(params,l,l,0,100,drift::scenes[0][i],"");
        }
        return {params.begin(),params.end()};
    }
    DriftBank():AllInOneBase(layout(),"DRIFT","dynamic guitar / movement / room"){
        for(int i=0;i<8;i++){
            Preset s{drift::names[i],{}};
            for(int j=0;j<drift::N;j++)s.values[drift::labels[j]]=drift::scenes[i][j];
            presets.push_back(s);
        }
        const char* groups[]={"FRONT END","COLOUR","MOVEMENT","TAIL + TOUCH"};
        for(int i=0;i<4;i++){
            MkgPanelEditor::Group g{groups[i],{}};
            for(int j=0;j<4;j++){auto l=drift::labels[i*4+j];g.controls.push_back({l,l});}
            if(i%2==0)rows.emplace_back();
            rows.back().push_back(g);
        }
    }
    void pull(){for(int j=0;j<drift::N;j++)v[j]=p(drift::labels[j]);}
    void prepareToPlay(double sr,int) override{pull();std::memset(&core,0,sizeof core);core.init((float)sr,v);}
    void prepareCore(double) override{}
    void processCore(float* const*,int,int) override{}
    void processBlock(AudioBuffer<float>& b,MidiBuffer&) override{
        pull();auto l=b.getWritePointer(0),r=b.getWritePointer(1);
        for(int j=0;j<b.getNumSamples();j++)core.tick(.5f*(l[j]+r[j]),l[j],r[j],v);
        meter.store(b.getMagnitude(0,b.getNumSamples()));
    }
};

struct One final : AudioProcessor, private AudioProcessorParameter::Listener {
    using AP=AudioProcessor;
    const StringArray titles {"Mk.gee","Khruangbin","Ocean Alley","Whitehorse","Drift / Shakey Graves","Mood","Guitar synth","Old School Vox","Olivia Dean Vox","Drum box","Print only"};
    OwnedArray<AP> banks;
    capture::Print print;
    AudioParameterChoice* bank;
    AudioParameterBool *pedal,*rainger;
    AudioProcessorParameter* inner=nullptr;
    void parameterValueChanged(int idx,float v)override{
        auto other=idx==rainger->getParameterIndex()?inner:static_cast<AudioProcessorParameter*>(rainger);
        if(other && other->getValue()!=v)other->setValueNotifyingHost(v);
    }
    void parameterGestureChanged(int,bool)override{}
    ~One()override{
        rainger->removeListener(this);
        if(inner)inner->removeListener(this);
    }
    AudioParameterFloat *trim,*level;
    AudioBuffer<float> scratch;
    SmoothedValue<float> input,output,blend;
    int chunk=512,previous=-1;
    std::atomic<float> peak{0};
    StageLevel fit;
    std::atomic<int> requestFit{0}, fitTicks{0};
    std::atomic<float> measured{0};
    double rate=48000;
    One():AP(BusesProperties().withInput("Guitar",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){
        for(auto fn:{makeMkgee,makeKhruangbin,makeOceanAlley,makeWhitehorse})banks.add(fn());
        banks.add(new DriftBank);
        for(auto fn:{makeMood,makeSynth,makeVox,makeOlivia,makeBox})banks.add(fn());
        for(auto b:banks)b->setCurrentProgram(0);
        addParameter(bank=new AudioParameterChoice(ParameterID{"bank",1},"Rig",titles,0));
        addParameter(pedal=new AudioParameterBool(ParameterID{"print",1},"Print",false));
        addParameter(trim=new AudioParameterFloat(ParameterID{"input",1},"Input dB",-24,24,0));
        addParameter(level=new AudioParameterFloat(ParameterID{"master",1},"Master dB",-36,12,0));
        addParameter(rainger=new AudioParameterBool(ParameterID{"rainger",1},"Rainger X",false));
        for(auto p:banks[0]->getParameters())if(p->getName(80)=="X-Verb")inner=p;
        if(inner)inner->addListener(this);
        rainger->addListener(this);
    }
    const String getName()const override{return "Tone Lab One";}
    double getTailLengthSeconds()const override{return 10;}
    bool acceptsMidi()const override{return false;}
    bool producesMidi()const override{return false;}
    bool hasEditor()const override{return true;}
    AudioProcessorEditor* createEditor()override;
    int getNumPrograms()override{return 1;}
    int getCurrentProgram()override{return 0;}
    void setCurrentProgram(int)override{}
    const String getProgramName(int)override{return "Session";}
    void changeProgramName(int,const String&)override{}
    bool isBusesLayoutSupported(const BusesLayout& l)const override{
        return (l.getMainInputChannelSet()==AudioChannelSet::mono()||l.getMainInputChannelSet()==AudioChannelSet::stereo())
            && (l.getMainOutputChannelSet()==AudioChannelSet::stereo()||l.getMainOutputChannelSet()==AudioChannelSet::mono());
    }
    void prepareToPlay(double sr,int maxBlock)override{
        rate=sr; fit.remaining=0; fitTicks=0;
        chunk=jlimit(32,8192,maxBlock);
        scratch.setSize(4,chunk);
        for(auto b:banks){b->setRateAndBufferSizeDetails(sr,chunk);b->prepareToPlay(sr,chunk);}
        print.prepare(sr);
        for(auto s:{&input,&output,&blend})s->reset(sr,.012);
        input.setCurrentAndTargetValue(Decibels::decibelsToGain(trim->get()));
        output.setCurrentAndTargetValue(Decibels::decibelsToGain(level->get()));
        blend.setCurrentAndTargetValue(pedal->get()||bank->getIndex()==10?1.f:0.f);
        previous=-1;
    }
    void releaseResources()override{for(auto b:banks)b->releaseResources();}
    void processBlock(AudioBuffer<float>& buf,MidiBuffer&)override{
        ScopedNoDenormals guard;
        int k=bank->getIndex(); auto b=k<banks.size()?banks[k]:nullptr;
        if(b)b->setPlayHead(getPlayHead());
        if(k!=previous){if(previous>=0)output.setCurrentAndTargetValue(0);previous=k;}
        input.setTargetValue(Decibels::decibelsToGain(trim->get()));
        output.setTargetValue(Decibels::decibelsToGain(level->get()));
        blend.setTargetValue((pedal->get()&&k!=9)||k==10?1.f:0.f);
        int action=requestFit.exchange(0);
        if(action==1)fit.start(rate);
        if(action==-1){fit.remaining=0;fitTicks=0;}
        bool measuring=fit.remaining>0;
        float pk=0;
        for(int start=0;start<buf.getNumSamples();start+=chunk){
            int n=jmin(chunk,buf.getNumSamples()-start);
            auto a=scratch.getArrayOfWritePointers();
            for(int i=0;i<n;i++){
                if(measuring)fit.push(getTotalNumInputChannels()>1?
                    .5f*(buf.getSample(0,start+i)+buf.getSample(1,start+i)):buf.getSample(0,start+i));
                float g=input.getNextValue();
                a[0][i]=buf.getSample(0,start+i)*g;
                a[1][i]=buf.getSample(getTotalNumInputChannels()>1?1:0,start+i)*g;
                pk=jmax(pk,std::abs(a[0][i]),std::abs(a[1][i]));
            }
            if(blend.isSmoothing()||blend.getCurrentValue()>0){
                const float* src[]={a[0],a[1]};
                print.run(src,a+2,(unsigned)n);
                for(int i=0;i<n;i++){float t=blend.getNextValue();for(int c=0;c<2;c++)a[c][i]+=t*(a[2][i]-a[c][i]);}
            }
            AudioBuffer<float> stereo(a,2,n);MidiBuffer midi;
            if(b)b->processBlock(stereo,midi);
            for(int i=0;i<n;i++){
                float g=output.getNextValue();
                for(int c=0;c<buf.getNumChannels();c++){
                    float y=(buf.getNumChannels()==1?.5f*(a[0][i]+a[1][i]):a[c][i])*g;
                    buf.setSample(c,start+i,std::isfinite(y)?jlimit(-1.f,1.f,y):0.f);
                }
            }
        }
        if(measuring){
            if(!fit.remaining)measured=fit.result();
            fitTicks=fit.remaining?fit.remaining:-1;
        }
        int latency=b?b->getLatencySamples():0;
        if(latency!=getLatencySamples())setLatencySamples(latency);
        peak.store(jmax(pk,peak.load()*.93f));
    }
    void getStateInformation(MemoryBlock& data)override{
        XmlElement xml("ToneLabOne");
        for(auto p:getParameters())xml.setAttribute(String("param")+String(p->getParameterIndex()),p->getValue());
        int j=0;for(auto b:banks){MemoryBlock mem;b->getStateInformation(mem);xml.setAttribute("rig"+String(j++),mem.toBase64Encoding());}
        copyXmlToBinary(xml,data);
    }
    void setStateInformation(const void* d,int n)override{
        auto x=getXmlFromBinary(d,n);if(!x||!x->hasTagName("ToneLabOne"))return;
        int j=0;for(auto b:banks){MemoryBlock m;if(m.fromBase64Encoding(x->getStringAttribute("rig"+String(j++)))&&m.getSize())b->setStateInformation(m.getData(),(int)m.getSize());}
        for(auto p:getParameters()){
            auto key=String("param")+String(p->getParameterIndex());
            if(x->hasAttribute(key))p->setValueNotifyingHost((float)x->getDoubleAttribute(key));
        }
    }
};

struct Studio final : AudioProcessorEditor, private Timer {
    One& unit;
    MkgLook look;
    ComboBox rigs;
    bool fitting=false;
    TextButton learn{"Set input"},clean{"Stage clean"},rainger{"Rainger X"},print{"Print"},apply{"Apply"};
    TextEditor text;
    Slider trim,master;
    Label info;
    Viewport view;
    std::unique_ptr<AudioProcessorEditor> panel;
    int displayed=-1;
    Studio(One& u):AudioProcessorEditor(u),unit(u){
        setLookAndFeel(&look);
        for(auto c:std::initializer_list<Component*>{&learn,&rigs,&clean,&rainger,&print,&text,&apply,&trim,&master,&info,&view})addAndMakeVisible(c);
        rigs.addItemList(u.titles,1);
        rigs.onChange=[this]{choose(rigs.getSelectedItemIndex());};
        learn.onClick=[this]{
            fitting=!fitting;
            unit.fitTicks=0;
            unit.requestFit=fitting?1:-1;
            learn.setButtonText(fitting?"Cancel":"Set input");
            info.setText(fitting?"Play several hard chords for 5 seconds. Enable monitoring if the timer stays here.":"Input unchanged",dontSendNotification);
        };
        clean.onClick=[this]{stage(false);};
        rainger.onClick=[this]{stage(true);};
        print.onClick=[this]{*unit.pedal=!unit.pedal->get();};
        for(auto s:{&trim,&master}){
            s->setSliderStyle(Slider::LinearHorizontal);s->setTextBoxStyle(Slider::TextBoxRight,false,70,23);
            s->setRange(s==&trim?-24:-36,s==&trim?24:12,.1);s->setTextValueSuffix(" dB");
            s->setDoubleClickReturnValue(true,0);
        }
        trim.onValueChange=[this]{*unit.trim=(float)trim.getValue();};
        master.onValueChange=[this]{*unit.level=(float)master.getValue();};
        text.setTextToShowWhenEmpty("Find a preset or try: Mk.gee clean, Rainger, Shakey Graves, less drive",mkgcol::dim);
        text.onReturnKey=apply.onClick=[this]{request();};
        setResizable(true,true);setResizeLimits(820,510,1900,1350);setSize(1090,775);
        timerCallback();startTimerHz(20);
    }
    ~Studio()override{if(fitting)unit.requestFit=-1;stopTimer();view.setViewedComponent(nullptr,false);panel.reset();setLookAndFeel(nullptr);}
    void choose(int i){
        if(i<0||i>=unit.titles.size())return;
        *unit.bank=i;timerCallback();
    }
    void stage(bool wet){
        auto* mk=unit.banks[0];
        *unit.pedal=false;
        if(mk->getCurrentProgram()<2){
            unit.rainger->beginChangeGesture();
            *unit.rainger=wet;
            unit.rainger->endChangeGesture();
        }else mk->setCurrentProgram(wet?1:0);
        displayed=-1;choose(0);
        info.setText(wet?"Drive on the reverb return":"Dig in for breakup",dontSendNotification);
    }
    void request(){
        auto s=text.getText().toLowerCase().trim();
        if(s.isEmpty())return;
        if(s=="clean"||s.contains("stage clean")||s=="mk.gee clean"||s=="mkgee clean"){stage(false);return;}
        if(s.contains("rainger")||s.contains("ranger")){stage(true);return;}
        int k=unit.bank->getIndex();
        bool found=false;
        for(int i=0;i<unit.titles.size();i++)if(s.contains(unit.titles[i].toLowerCase())){k=i;found=true;}
        if(s.contains("mkgee")){k=0;found=true;}
        if(s.contains("shakey")||s.contains("drift")){k=4;found=true;}
        int preset=-1;
        for(int i=0;i<unit.banks.size();i++){
            if(found&&k!=i)continue;
            auto b=unit.banks[i];
            for(int j=0;j<b->getNumPrograms();j++){
                auto name=b->getProgramName(j).toLowerCase();
                if(name.isNotEmpty()&&name!="default"&&s.contains(name)){preset=j;k=i;found=true;break;}
            }
            if(preset>=0)break;
        }
        if(preset<0&&s.contains("shakey"))preset=s.contains("departed")?3:2;
        if(preset>=0){unit.banks[k]->setCurrentProgram(preset);displayed=-1;}
        if(found)choose(k);
        if(k<unit.banks.size()){
            for(auto p:unit.banks[k]->getParameters()){
                auto id=p->getName(80).toLowerCase();
                if(s.contains("drive")&&id=="424 gain")id="drive";
                if(s.contains("warmer")&&(id=="tone"||id=="air"))id="warmer";
                if(!s.contains(id)||id.isEmpty())continue;
                bool off=s.contains("no ")||s.contains("remove");
                bool down=s.contains("less")||s.contains("warmer");
                if(!off&&!down&&!s.contains("more"))continue;
                p->setValueNotifyingHost(off?0.f:jlimit(0.f,1.f,p->getValue()+(down?-.12f:.12f)));found=true;
            }
        }
        info.setText(found?"Applied to "+unit.titles[k]:"Try a rig or preset name",dontSendNotification);
    }
    void timerCallback()override{
        int k=unit.bank->getIndex();
        if(k!=displayed){
            displayed=k;
            rigs.setSelectedItemIndex(k,dontSendNotification);
            view.setViewedComponent(nullptr,false);panel.reset();
            if(k<unit.banks.size()){
                panel.reset(unit.banks[k]->createEditor());
                view.setViewedComponent(panel.get(),false);
            }
            info.setText(k==10?"Learned overdrive":unit.titles[k],dontSendNotification);
            resized();
        }
        if(fitting){
            int ticks=unit.fitTicks.load();
            if(ticks>0)info.setText("Play hard chords    /    "+String(.02*ticks,1)+" s remaining",dontSendNotification);
            if(ticks==-1){
                float db=unit.measured.load();
                fitting=false;learn.setButtonText("Set input");
                if(db<-90)info.setText(db<-100?"Input near clipping. Lower interface gain and retry.":"Too little guitar signal. Check monitoring and retry.",dontSendNotification);
                else{
                    unit.trim->beginChangeGesture(); *unit.trim=db; unit.trim->endChangeGesture();
                    info.setText("Input set to "+String(db,1)+" dB. Play softly, then dig in.",dontSendNotification);
                }
            }
        }
        bool stageSelected=k==0 && unit.banks[0]->getCurrentProgram()<2;
        clean.setToggleState(stageSelected&&!unit.rainger->get(),dontSendNotification);
        rainger.setToggleState(stageSelected&&unit.rainger->get(),dontSendNotification);
        print.setEnabled(k!=9&&k!=10);
        print.setToggleState(unit.pedal->get()||k==10,dontSendNotification);
        trim.setValue(unit.trim->get(),dontSendNotification);
        master.setValue(unit.level->get(),dontSendNotification);
        repaint(0,0,getWidth(),110);
    }
    void paint(Graphics& g)override{
        using namespace mkgcol;
        g.fillAll(bg);g.setColour(cream);g.setFont(FontOptions(20.f,Font::bold));g.drawText("TONE LAB  /  ONE",18,10,183,36,Justification::centredLeft);
        g.setFont(FontOptions(13.f));g.drawText("IN",getWidth()-406,12,34,30,Justification::centredLeft);
        g.drawText("OUT",getWidth()-212,12,34,30,Justification::centredLeft);
        float x=unit.peak.load();g.setColour(edge);g.fillRect(18,50,getWidth()-36,3);g.setColour(x>.92f?rust:amber);g.fillRect(18,50,(int)((getWidth()-36)*jlimit(0.f,1.f,1.f+Decibels::gainToDecibels(x)/50.f)),3);
        if(displayed==10){g.setFont(FontOptions(36.f));g.drawText("DRIFT PRINT",getLocalBounds(),Justification::centred);g.setFont(FontOptions(16.f));g.drawText("Play softly, then dig in. Use IN to push the captured overdrive.",getLocalBounds().translated(0,44),Justification::centred);}
    }
    void resized()override{
        int w=getWidth();
        rigs.setBounds(200,10,w-620,33);trim.setBounds(w-380,10,160,33);master.setBounds(w-177,10,160,33);
        clean.setBounds(18,62,105,32);rainger.setBounds(128,62,104,32);print.setBounds(237,62,66,32);
        learn.setBounds(309,62,94,32);text.setBounds(410,62,w-506,32);apply.setBounds(w-90,62,72,32);
        info.setBounds(14,getHeight()-29,w-30,25);
        view.setBounds(6,104,w-12,getHeight()-136);
        if(panel)panel->setTransform(AffineTransform::scale(jmin(1.25f,float(view.getWidth()-18)/panel->getWidth(),jmax(.79f,float(view.getHeight()-12)/panel->getHeight()))));
    }
};
AudioProcessorEditor* One::createEditor(){return new Studio(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new One();}
