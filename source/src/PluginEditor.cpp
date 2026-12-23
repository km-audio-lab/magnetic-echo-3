// SPDX-License-Identifier: AGPL-3.0-only
#include "PluginEditor.hpp"
#include <algorithm>
#include <cmath>

namespace
{
using namespace magnetic;
using namespace juce;
constexpr int width=1060, tall=676, shortHeight=548;
const Colour chassis(0xff1c211f), slab(0xff242b27), inset(0xff151b19), divider(0xff3e4941);
const Colour cream(0xfff0e9da), quiet(0xffaab2a4), amber(0xffe7af79), green(0xffadd49c), red(0xffde8877);
Font face(float height,bool bold=false){return Font(FontOptions(height,bold?Font::bold:Font::plain));}

void written(Graphics& g,const String& text,Rectangle<int> area,float size,Colour colour,
             Justification alignment=Justification::centredLeft,bool bold=false)
{
    g.setColour(colour);
    g.setFont(face(size,bold));
    g.drawFittedText(text,area,alignment,1);
}
void frame(Graphics& g,Rectangle<float> area,Colour fill)
{
    g.setColour(fill);g.fillRoundedRectangle(area,7.f);
    g.setColour(divider);g.drawRoundedRectangle(area.reduced(.5f),7.f,1.f);
}
void meter(Graphics& g,Rectangle<float> area,float amplitude,Colour fill)
{
    const auto value=std::clamp(static_cast<float>((20.0*std::log10(std::max(1e-6f,amplitude))+60.0)/60.0),0.f,1.f);
    g.setColour(inset);g.fillRoundedRectangle(area,2.f);
    g.setColour(fill);g.fillRoundedRectangle(area.withWidth(value*area.getWidth()),2.f);
}
void reel(Graphics& g,Point<float> point,float radius,float phase)
{
    const auto box=Rectangle<float>(radius*2.f,radius*2.f).withCentre(point);
    g.setColour(Colour(0xff2b2720));g.fillEllipse(box.expanded(3));
    g.setGradientFill(ColourGradient(Colour(0xff5c4a37),point.x,box.getY(),Colour(0xff242a24),point.x,box.getBottom(),false));
    g.fillEllipse(box);
    g.setColour(Colour(0xff756454));g.drawEllipse(box,1.1f);
    g.setColour(Colour(0xff353c34));g.fillEllipse(box.reduced(5.3f));
    for(int i=0;i<3;++i)
    {
        const auto a=phase+MathConstants<float>::twoPi*i/3.0f;
        const auto spoke=point+Point<float>{std::cos(a),std::sin(a)}*(radius*.52f);
        auto cut=Rectangle<float>(radius*.51f,radius*.23f).withCentre(spoke);
        Path p;p.addRoundedRectangle(cut,3.f);
        p.applyTransform(AffineTransform::rotation(a,spoke.x,spoke.y));
        g.setColour(inset);g.fillPath(p);
        g.setColour(divider);g.strokePath(p,PathStrokeType(.8f));
    }
    g.setColour(Colour(0xff9a7757));g.fillEllipse(box.reduced(radius*.79f));
    g.setColour(inset);g.fillEllipse(box.reduced(radius*.90f));
}

class Style final : public LookAndFeel_V4
{
public:
    Style()
    {
        setColour(ComboBox::textColourId,cream);
        setColour(PopupMenu::backgroundColourId,slab);
        setColour(PopupMenu::textColourId,cream);
        setColour(PopupMenu::highlightedBackgroundColourId,amber);
        setColour(PopupMenu::highlightedTextColourId,inset);
        setColour(Slider::textBoxTextColourId,cream);
        setColour(Slider::textBoxBackgroundColourId,inset);
        setColour(Slider::textBoxOutlineColourId,divider);
        setColour(TextEditor::textColourId,cream);
        setColour(TextEditor::backgroundColourId,inset);
        setColour(TextEditor::highlightColourId,amber.withAlpha(.5f));
        setColour(TextEditor::focusedOutlineColourId,green);
        setColour(Label::textColourId,cream);
        setColour(TooltipWindow::backgroundColourId,inset);
        setColour(TooltipWindow::textColourId,cream);
    }
    void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool highlighted,bool pressed) override
    {
        auto box=b.getLocalBounds().toFloat().reduced(.5f);
        const auto on=b.getToggleState();
        const auto tint=b.getName()=="bypass"?red:amber;
        auto colour=on?tint.withMultipliedBrightness(.32f):inset;
        if(highlighted||pressed) colour=colour.brighter(pressed?.25f:.12f);
        g.setColour(colour);g.fillRoundedRectangle(box,5.f);
        g.setColour(on?tint:b.hasKeyboardFocus(false)?green:divider);
        g.drawRoundedRectangle(box,5.f,1.f);
    }
    void drawButtonText(Graphics& g,TextButton& b,bool,bool) override
    {
        written(g,b.getButtonText(),b.getLocalBounds().reduced(4),13.f,b.isEnabled()?cream:quiet.withAlpha(.48f),
                Justification::centred,true);
    }
    Font getComboBoxFont(ComboBox&) override {return face(14.f,true);}
    Font getPopupMenuFont() override {return face(15.f);}
    void drawComboBox(Graphics& g,int w,int h,bool,int,int,int,int,ComboBox& b) override
    {
        const auto box=Rectangle<float>(.5f,.5f,static_cast<float>(w-1),static_cast<float>(h-1));
        frame(g,box,inset);
        if(b.hasKeyboardFocus(false)){g.setColour(green);g.drawRoundedRectangle(box,7.f,1.f);}
        Path triangle;const float cx=w-16.f,cy=h*.5f;
        triangle.addTriangle(cx-4.f,cy-2.f,cx+4.f,cy-2.f,cx,cy+3.f);
        g.setColour(amber);g.fillPath(triangle);
    }
    void positionComboBoxText(ComboBox& box, Label& lab) override
    {
        lab.setBounds(10,0,box.getWidth()-31,box.getHeight());
        lab.setFont(getComboBoxFont(box));
    }
    void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float dial,float begin,float end,Slider& slider) override
    {
        const auto bounds=Rectangle<float>(static_cast<float>(x),static_cast<float>(y),static_cast<float>(w),static_cast<float>(h));
        const auto c=bounds.getCentre();
        const auto r=0.47f*std::min(bounds.getWidth(),bounds.getHeight())-4.f;
        if(r<4.f) return;
        const auto axis=[](float a){return Point<float>{std::sin(a),-std::cos(a)};};
        const auto accent=slider.findColour(Slider::rotarySliderFillColourId);
        const auto angle=begin+(end-begin)*dial;
        for(int i=0;i<=12;++i)
        {
            const auto ray=axis(begin+(end-begin)*i/12.f);
            g.setColour(i%3==0?quiet:divider);
            g.drawLine({c+ray*(r+.8f),c+ray*(r+(i%3==0?4.f:2.4f))},1.f);
        }
        Path sweep;sweep.addCentredArc(c.x,c.y,r-4.f,r-4.f,0,begin,end,true);
        g.setColour(inset);g.strokePath(sweep,PathStrokeType(3.f));
        if(dial>0)
        {
            Path fill;fill.addCentredArc(c.x,c.y,r-4.f,r-4.f,0,begin,angle,true);
            g.setColour(accent);g.strokePath(fill,PathStrokeType(2.3f,PathStrokeType::curved,PathStrokeType::rounded));
        }
        const auto cap=Rectangle<float>(r*1.46f,r*1.46f).withCentre(c);
        g.setColour(Colour(0xff131714));g.fillEllipse(cap.expanded(1.7f).translated(0,1.5f));
        g.setGradientFill(ColourGradient(Colour(0xff687068),c.x,cap.getY(),Colour(0xff2a302b),c.x,cap.getBottom(),false));
        g.fillEllipse(cap);
        g.setColour(Colour(0xff79807a));g.drawEllipse(cap,.9f);
        g.setGradientFill(ColourGradient(Colour(0xff444b42),c.x,cap.getY(),Colour(0xff292f28),c.x,cap.getBottom(),false));
        g.fillEllipse(cap.reduced(r*.14f));
        g.setColour(cream);g.drawLine({c+axis(angle)*(r*.43f),c+axis(angle)*(r*.66f)},2.45f);
        if(slider.hasKeyboardFocus(false)){g.setColour(green);g.drawEllipse(cap.expanded(1.8f),1.15f);}
    }
};
}

class MagneticEditor::Deck final : public juce::Component,private juce::Timer
{
public:
    Deck(MagneticEditor& parent,MagneticProcessor& proc)
        : editor(parent),processor(proc),tooltips(this,525)
    {
        setLookAndFeel(&style);
        setSize(width,tall);
        const std::array<Index,12> knobsToUse{magnetic::Time,Repeats,Mix,Age,Wow,Spring,Crinkle,Bias,Contour,Boost,InputDb,OutputDb};
        for(std::size_t i=0;i<knobs.size();++i)
        {
            const auto index=knobsToUse[i];
            auto& knob=knobs[i];
            knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle(juce::Slider::TextBoxBelow,false,i<6?68:62,20);
            knob.setDoubleClickReturnValue(true,descriptors[index].initial);
            knob.setRotaryParameters(3.8f,8.77f,true);
            knob.setColour(juce::Slider::rotarySliderFillColourId,i==2||i==5?green:amber);
            knob.setName(descriptors[index].name);
            knob.setTitle(descriptors[index].name);
            knob.setTooltip(index==magnetic::Time?"Tape speed or record-head position. In Sound on Sound, left of noon doubles speed.":descriptors[index].name);
            knob.setWantsKeyboardFocus(true);
            addAndMakeVisible(knob);
            links[i]=std::make_unique<SliderAttachment>(processor.parameters,descriptors[index].id,knob);
        }
        for(int i=0;i<3;++i)
        {
            button(machine[i],std::array<const char*,3>{"FIXED","MULTI","SINGLE"}[i],[this,i]{processor.edit(Machine,static_cast<float>(i));update();});
            button(modes[i],std::array<const char*,3>{"A","B","C"}[i],[this,i]{processor.edit(Mode,static_cast<float>(i));update();});
        }

        for(int i=0;i<processor.getNumPrograms();++i) programs.addItem(processor.getProgramName(i),i+1);
        programs.onChange=[this]{shownProgram=programs.getSelectedId();if(shownProgram>0) processor.recall(shownProgram-1); update();};
        programs.setTitle("Factory presets");addAndMakeVisible(programs);
        for(int i=0;i<static_cast<int>(divisions.size());++i) clockGrid.addItem(divisions[i],i+1);
        clockGrid.onChange=[this]{shownDivision=clockGrid.getSelectedId();if(shownDivision>0)processor.edit(Division,static_cast<float>(shownDivision-1));};
        clockGrid.setTitle("Base clock division");addAndMakeVisible(clockGrid);

        button(save,"Save",[this]{chooseFile(true);});
        button(load,"Load",[this]{chooseFile(false);});
        button(tap,"Tap",[this]{processor.fire(Tap);});
        button(splice,"Splice",[this]{processor.fire(Splice);});
        button(clear,"Clear",[this]{processor.fire(Erase);});
        button(clock,"Sync",[this]{toggle(Sync);});
        button(infinite,"Infinite",[this]{toggle(Infinite);});
        button(bypass,"Bypass",[this]{toggle(Bypass);});
        bypass.setName("bypass");
        button(trails,"Trails",[this]{toggle(Trails);});
        button(record,"Overdub",[this]{toggle(Record);});
        button(fast,"Fast",[this]{toggle(Fast);});
        button(mechanics,"Tape mechanics",[this]{expanded=!expanded;editor.showMechanics(expanded);});
        mechanics.setTooltip("Show or hide Bias, Crinkle, Low End Contour and gain controls.");
        tap.setTooltip("Tap quarter notes for tempo. In Sound on Sound, each tap advances the splice sequence.");
        splice.setTooltip("Mark the loop start, then the end. A third splice erases the tape.");
        clear.setTooltip("Erase the Sound on Sound tape and restore full length.");
        clock.setTooltip("Follow host tempo, then MIDI clock, then manual tap.");
        infinite.setTooltip("Hold high regeneration until toggled off.");
        trails.setTooltip("Keep echoes and spring decay audible after bypass.");
        fast.setTooltip("Force double speed for Sound on Sound. Time left of noon also selects double speed.");
        update();
        startTimerHz(30);
    }
    ~Deck() override {stopTimer();chooser.reset();setLookAndFeel(nullptr);}
    void setHeight(int height)
    {
        setSize(width,height);
        for(std::size_t i=6;i<knobs.size();++i) knobs[i].setVisible(expanded);
        mechanics.setToggleState(expanded,juce::dontSendNotification);
    }
    void resized() override
    {
        programs.setBounds(664,34,230,34);
        save.setBounds(904,34,58,34);
        load.setBounds(970,34,58,34);
        for(int i=0;i<3;++i)
        {
            machine[i].setBounds(40+79*i,141,73,31);
            modes[i].setBounds(40+79*i,199,73,30);
        }
        clockGrid.setBounds(840,226,182,31);
        for(int i=0;i<6;++i)
        {
            const auto x=36+i*165;
            knobs[i].setBounds(x+26,350,106,111);
            knobs[i+6].setBounds(x+29,583,101,76);
        }
        tap.setBounds(37,481,67,31);
        infinite.setBounds(112,481,76,31);
        clock.setBounds(196,481,65,31);
        trails.setBounds(269,481,65,31);
        bypass.setBounds(342,481,79,31);
        splice.setBounds(458,481,73,31);
        clear.setBounds(538,481,65,31);
        record.setBounds(610,481,82,31);
        fast.setBounds(700,481,62,31);
        mechanics.setBounds(839,481,183,31);
    }
    void paint(juce::Graphics& g) override
    {
        using namespace juce;
        g.fillAll(chassis);
        g.setGradientFill(ColourGradient(Colour(0xff303931),0.f,0.f,chassis,0.f,300.f,false));
        g.fillRect(getLocalBounds().removeFromTop(289));
        g.setColour(amber);g.fillRoundedRectangle(28,25,3,43,1);
        written(g,"Magnetic Echo 3",{40,24,590,42},33.f,cream,Justification::centredLeft,true);
        written(g,"KM Audio Lab  |  1.0.1-beta.1",{40,68,590,17},10.6f,quiet,Justification::centredLeft,false);
        written(g,"FACTORY PRESETS",{666,16,230,17},10.6f,quiet,Justification::centredLeft,true);

        frame(g,{26.f,94.f,258.f,191.f},slab);
        written(g,"TAPE MACHINE",{40,103,220,29},12.f,quiet,Justification::centredLeft,true);
        written(g,"MODE",{40,174,220,23},11.f,quiet,Justification::centredLeft,true);
        const auto model=selected(values,Machine), setting=selected(values,Mode);
        const auto label=String(model==0?"Fixed":model==1?"Multi":"Single")+" "+String::charToString(U'A'+setting);
        written(g,label,{40,235,227,17},13.f,cream,Justification::centredLeft,true);
        written(g,modeNames[3*model+setting],{40,254,227,18},12.3f,amber);

        frame(g,{296.f,94.f,512.f,191.f},inset);
        const float phase=meters.tapePhase*MathConstants<float>::twoPi;
        const juce::Point<float> first(391,162),last(712,162);
        g.setColour(Colour(0xff87664c));
        g.drawLine(391,123,712,123,1.5f);
        g.drawLine(391,201,712,201,2.6f);
        reel(g,first,39.f,phase);
        reel(g,last,39.f,phase*.87f+.11f);
        const float speed=meters.tapeSpeed>0.001f?meters.tapeSpeed:static_cast<float>(geometry(values).speed);
        written(g,model==2?"SINGLE TRACK":"TAPE PATH",{449,133,202,22},12.f,quiet,Justification::centred,true);
        written(g,String(speed,2)+"×  speed",{449,155,202,23},18.f,cream,Justification::centred,true);
        const auto mask=masks[3*model+setting];
        for(int i=0;i<4;++i)
        {
            const float hx=437.f+77.f*i,hy=218.f;
            const auto on=i==0 ? !enabled(values,Bypass)&&(!soundOnSound(values)||enabled(values,Record))
                               : (mask&(1<<(i-1)))!=0;
            g.setColour(on?(i==0?red:green):divider);
            g.fillEllipse(hx-4.5f,hy-4.5f,9.f,9.f);
            written(g,i==0?"REC":String(i),{static_cast<int>(hx)-22,224,44,17},11.5f,on?cream:quiet,Justification::centred,true);
        }
        const auto loopState=meters.loopStage==1?"Splice in set":meters.loopStage==2?"Loop spliced":"Full tape";
        const auto line=soundOnSound(values)?String(loopState)+(enabled(values,Record)?"  /  Overdub":"  /  Play only")
                        :(model==2?"Sliding record head":"Shared tape speed");
        written(g,line,{310,244,484,26},13.f,quiet,Justification::centred);

        frame(g,{821.f,94.f,213.f,191.f},slab);
        const auto loop=soundOnSound(values);
        written(g,loop?"LOOP LENGTH":"ECHO TIME",{840,107,182,22},11.3f,quiet,Justification::centredLeft,true);
        const auto fallback=geometry(values).reportedSeconds;
        const auto ms=meters.delayMs>0?meters.delayMs:static_cast<float>(1000.*fallback);
        const auto length=meters.loopSeconds>0?meters.loopSeconds:static_cast<float>(fallback);
        const auto timeReadout=ms<100.f?String(ms,1):String(juce::roundToInt(ms));
        written(g,loop?String(length,2)+" s":timeReadout+" ms",{840,132,182,39},31.f,cream,Justification::centredLeft,true);
        const auto tempo=meters.bpm>0?String(meters.bpm,1)+" BPM":"Free time";
        const auto from=meters.clock==ClockSource::host?"  HOST":meters.clock==ClockSource::midi?"  MIDI":meters.clock==ClockSource::tapped?"  TAP":"";
        written(g,tempo+from,{840,174,182,25},13.f,green,Justification::centredLeft,true);
        written(g,"BASE CLOCK DIVISION",{840,204,182,17},10.5f,quiet,Justification::centredLeft,true);

        frame(g,{26.f,298.f,1008.f,164.f},slab);
        constexpr std::array<const char*,6> names{"TIME","REPEATS","MIX","TAPE AGE","WOW & FLUTTER","SPRING"};
        for(int i=0;i<6;++i)
        {
            const auto x=36+i*165;
            if(i>0){g.setColour(divider);g.drawVerticalLine(x,314,447);}
            written(g,names[i],{x,316,159,26},13.f,cream,Justification::centred,true);
        }
        frame(g,{26.f,471.f,1008.f,66.f},inset);
        written(g,"IN",{39,515,26,15},9.5f,quiet,Justification::centredLeft,true);
        written(g,"OUT",{188,515,31,15},9.5f,quiet,Justification::centredLeft,true);
        written(g,"SPRING",{335,515,48,15},9.5f,quiet,Justification::centredLeft,true);
        meter(g,{64.f,521.f,111.f,3.f},peakIn,green);
        meter(g,{223.f,521.f,101.f,3.f},peakOut,green);
        meter(g,{389.f,521.f,108.f,3.f},peakSpring,amber);
        if(noticeFrames>0) written(g,notice,{527,512,485,22},12.f,green,Justification::centredRight);
        if(expanded)
        {
            frame(g,{26.f,548.f,1008.f,117.f},slab);
            constexpr std::array<const char*,6> mechanicsNames{"CRINKLE","BIAS","LOW END CONTOUR","BOOST / CUT","INPUT LEVEL","OUTPUT LEVEL"};
            for(int i=0;i<6;++i)
            {
                const auto x=36+i*165;
                if(i>0){g.setColour(divider);g.drawVerticalLine(x,564,651);}
                written(g,mechanicsNames[i],{x,551,159,32},12.f,quiet,Justification::centred,true);
            }
        }
    }
private:
    using SliderAttachment=juce::AudioProcessorValueTreeState::SliderAttachment;
    void button(juce::TextButton& b,const char* text,std::function<void()> action)
    {
        b.setButtonText(text);
        b.setName(text);
        b.setWantsKeyboardFocus(true);
        b.onClick=std::move(action);
        addAndMakeVisible(b);
    }
    void toggle(Index index){processor.edit(index,enabled(processor.snapshot(),index)?0.f:1.f);update();}
    // JUCE delivers a drop-down choice to onChange in a later message. Until then the box differs from the
    // value last shown here, and a refresh must leave it alone or the choice is lost.
    static void show(juce::ComboBox& box,int& shown,int id)
    {
        if(box.getSelectedId()!=shown) return;
        box.setSelectedId(id,juce::dontSendNotification);
        shown=id;
    }
    void update()
    {
        values=processor.snapshot();
        meters=processor.readMeters();
        const auto model=selected(values,Machine),setting=selected(values,Mode);
        for(int i=0;i<3;++i)
        {
            machine[i].setToggleState(i==model,juce::dontSendNotification);
            modes[i].setToggleState(i==setting,juce::dontSendNotification);
        }
        const std::array<std::pair<juce::TextButton*,Index>,6> toggles{{
            {&clock,Sync},{&infinite,Infinite},{&trails,Trails},{&bypass,Bypass},{&record,Record},{&fast,Fast}
        }};
        for(const auto& v:toggles) v.first->setToggleState(enabled(values,v.second),juce::dontSendNotification);
        const bool active=soundOnSound(values);
        for(auto* b:{&splice,&clear,&record,&fast}) b->setEnabled(active);
        clockGrid.setEnabled(!active);
        show(programs,shownProgram,processor.getCurrentProgram()+1);
        show(clockGrid,shownDivision,selected(values,Division)+1);
        peakIn=std::max(meters.inputPeak,peakIn*.91f);
        peakOut=std::max(meters.outputPeak,peakOut*.91f);
        peakSpring=std::max(meters.springPeak,peakSpring*.91f);
        repaint();
    }
    void timerCallback() override {if(noticeFrames>0)--noticeFrames;update();}
    void chooseFile(bool writing)
    {
        if(chooser) return;
       #if JUCE_LINUX
        constexpr bool native=false;
       #else
        constexpr bool native=true;
       #endif
        chooser=std::make_unique<juce::FileChooser>(writing?"Save Magnetic Echo settings":"Load Magnetic Echo settings",
                                                   juce::File{},"*.me3state",native,false,this);
        const SafePointer<Deck> safe(this);
        const auto flags=juce::FileBrowserComponent::canSelectFiles|
                         (writing?(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting)
                                 :juce::FileBrowserComponent::openMode);
        chooser->launchAsync(flags,[safe,writing](const juce::FileChooser& dlg)
        {
            if(!safe) return;
            auto file=dlg.getResult();
            if(file!=juce::File{})
            {
                juce::MemoryBlock bytes;
                bool ok=false;
                if(writing)
                {
                    if(!file.hasFileExtension("me3state")) file=file.withFileExtension("me3state");
                    safe->processor.getStateInformation(bytes);
                    ok=file.replaceWithData(bytes.getData(),bytes.getSize());
                }
                else if(file.getSize()>0&&file.getSize()<=65536&&file.loadFileAsData(bytes))
                    ok=safe->processor.restore(bytes.getData(),static_cast<int>(bytes.getSize()));
                safe->notice=ok?(writing?"Settings saved":"Settings loaded"):"Settings file could not be used";
                safe->noticeFrames=110;
                safe->update();
            }
            juce::MessageManager::callAsync([safe]{if(safe)safe->chooser.reset();});
        });
    }
    MagneticEditor& editor;
    MagneticProcessor& processor;
    Style style;
    juce::TooltipWindow tooltips;
    std::array<juce::Slider,12> knobs;
    std::array<std::unique_ptr<SliderAttachment>,12> links;
    std::array<juce::TextButton,3> machine,modes;
    juce::TextButton save,load,tap,splice,clear,clock,infinite,bypass,trails,record,fast,mechanics;
    juce::ComboBox programs,clockGrid;
    int shownProgram=0,shownDivision=0;
    std::unique_ptr<juce::FileChooser> chooser;
    Settings values=defaults();
    Telemetry meters;
    juce::String notice;
    int noticeFrames=0;
    float peakIn=0,peakOut=0,peakSpring=0;
    bool expanded=true;
};

MagneticEditor::MagneticEditor(MagneticProcessor& processor)
    : AudioProcessorEditor(processor),deck(std::make_unique<Deck>(*this,processor))
{
    setName("Magnetic Echo 3");
    setDescription("Magnetic Echo 3 1.0.1-beta.1 by KM Audio Lab. Includes NULL JSFX DSP by Christos Koulaxizis, MIT licensed. AGPL-3.0-only integration.");
    addAndMakeVisible(*deck);
    setResizable(true,true);
    showMechanics(true);
}
MagneticEditor::~MagneticEditor()=default;
void MagneticEditor::showMechanics(bool expanded)
{
    const auto base=expanded?tall:shortHeight;
    const auto w=getWidth()>0?getWidth():width;
    deck->setHeight(base);
    setResizeLimits(width*3/4,base*3/4,width*2,base*2);
    if(auto* regulator=getConstrainer()) regulator->setFixedAspectRatio(static_cast<double>(width)/base);
    setSize(w,juce::roundToInt(static_cast<double>(w)*base/width));
}
void MagneticEditor::resized()
{
    const auto scaleX=static_cast<float>(getWidth())/width;
    const auto scaleY=static_cast<float>(getHeight())/deck->getHeight();
    deck->setTransform(juce::AffineTransform::scale(scaleX,scaleY));
}
