// SPDX-License-Identifier: AGPL-3.0-only
#include "PluginProcessor.hpp"
#include "PluginEditor.hpp"

#include <cstdlib>
#include <cstring>

namespace
{
using namespace magnetic;
constexpr auto stateName="MagneticEcho3State";
constexpr std::array<Index,3> actionParameters{Splice,Erase,Tap};
constexpr std::array<Event,3> actionEvents{Event::splice,Event::erase,Event::tap};

std::optional<float> parseNumber(const juce::String& in)
{
    const auto str=in.toStdString();
    if(str.empty()) return {};
    char* end=nullptr;
    const auto number=std::strtof(str.c_str(),&end);
    if(end==str.c_str()||*end||!std::isfinite(number)) return {};
    return number;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout MagneticProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout result;
    for(std::size_t i=0;i<Count;++i)
    {
        const auto& d=descriptors[i];
        const ParameterID id{d.id,1};
        if(d.kind==Kind::toggle||d.kind==Kind::trigger)
        {
            result.add(std::make_unique<AudioParameterBool>(id,d.name,d.initial>.5f));
            continue;
        }
        if(d.kind==Kind::choice)
        {
            StringArray names;
            if(i==Machine) names.addArray({"Fixed","Multi","Single"});
            if(i==Mode) names.addArray({"A","B","C"});
            if(i==Division) for(const auto* name:divisions) names.add(name);
            result.add(std::make_unique<AudioParameterChoice>(id,d.name,names,static_cast<int>(d.initial)));
            continue;
        }
        const bool db=i==InputDb||i==OutputDb||i==Boost;
        auto attributes=AudioParameterFloatAttributes{}.withLabel(db?"dB":"%");
        attributes=attributes.withStringFromValueFunction([i,db](float v,int length)
        {
            if(i==Boost) v=6.f*(v-.5f);
            auto text=String(db?v:v*100.f,db?1:0)+(db?" dB":"%");
            return length>0?text.substring(0,length):text;
        }).withValueFromStringFunction([i,db](const String& v)
        {
            if(i==Boost) return .5f+v.getFloatValue()/6.f;
            return v.getFloatValue()*(db?1.f:.01f);
        });
        result.add(std::make_unique<AudioParameterFloat>(id,d.name,NormalisableRange<float>(d.low,d.high),d.initial,attributes));
    }
    return result;
}

MagneticProcessor::MagneticProcessor()
    : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                      .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
      parameters(*this,nullptr,"MagneticEchoControls",layout())
{
    for(std::size_t i=0;i<Count;++i)
    {
        raw[i]=parameters.getRawParameterValue(descriptors[i].id);
        controls[i]=parameters.getParameter(descriptors[i].id);
    }
    startTimerHz(30);
}
MagneticProcessor::~MagneticProcessor(){stopTimer();}
juce::AudioProcessorEditor* MagneticProcessor::createEditor(){return new MagneticEditor(*this);}
juce::AudioProcessorParameter* MagneticProcessor::getBypassParameter() const {return controls[Bypass];}

bool MagneticProcessor::isBusesLayoutSupported(const BusesLayout& bus) const
{
    const auto in=bus.getMainInputChannelSet(),out=bus.getMainOutputChannelSet();
    return (in==juce::AudioChannelSet::mono()&&(out==in||out==juce::AudioChannelSet::stereo()))
        || (in==juce::AudioChannelSet::stereo()&&out==in);
}

void MagneticProcessor::prepareToPlay(double sampleRate,int)
{
    sessionRate=sampleRate;
    engine.prepare(sessionRate,snapshot());
    const auto nextTap=pendingTap.exchange(-1.0f,std::memory_order_acq_rel);
    engine.recallTap(nextTap>=0.0f?nextTap:savedTap.load(std::memory_order_relaxed));
    audioSettings=snapshot();
    buttons.store(0,std::memory_order_relaxed);
    wasOn.fill(false);
    publishMeters(engine.telemetry());
    setLatencySamples(0);
}
void MagneticProcessor::reset()
{
    // Host transport resets clear a held MIDI command. The tape and tank retain their tails.
    engine.event(Event::infiniteOff);
    engine.event(Event::stopClock);
}

Settings MagneticProcessor::readParameters() const noexcept
{
    Settings result{};
    for(std::size_t i=0;i<Count;++i) result[i]=raw[i]->load(std::memory_order_relaxed);
    return result;
}
Settings MagneticProcessor::snapshot() const noexcept
{
    const auto i=pendingProgram.load(std::memory_order_acquire);
    return i>=0?presets[static_cast<std::size_t>(i)].values:readParameters();
}
void MagneticProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& m){process(b,m,false);}
void MagneticProcessor::processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer& m){process(b,m,true);}

void MagneticProcessor::midiEvent(juce::MidiMessageMetadata metadata) noexcept
{
    if(!metadata.data||metadata.numBytes<=0) return;
    // Decode only the short MIDI messages we use. A long SysEx must not allocate in this callback.
    const auto* msg=metadata.data;
    switch(msg[0])
    {
        case 0xf8:engine.event(Event::clock); return;
        case 0xfa:case 0xfb:engine.event(Event::startClock); return;
        case 0xfc:engine.event(Event::stopClock); return;
        default:break;
    }
    if((msg[0]&0xf0)!=0xb0||metadata.numBytes<3) return;
    const auto press=msg[2]>=64;
    switch(msg[1])
    {
        case 80:if(press) engine.event(Event::tap); break;
        case 81:engine.event(press?Event::infiniteOn:Event::infiniteOff); break;
        case 82:if(press) engine.event(Event::splice); break;
        case 83:if(press) engine.event(Event::erase); break;
        default:break;
    }
}

void MagneticProcessor::commands(const Settings& value) noexcept
{
    const auto requested=buttons.exchange(0,std::memory_order_acquire);
    for(std::size_t i=0;i<actionParameters.size();++i)
    {
        const auto on=enabled(value,actionParameters[i]);
        if((on&&!wasOn[i])||(requested&(1u<<i))) engine.event(actionEvents[i]);
        wasOn[i]=on;
    }
}

void MagneticProcessor::process(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi,bool forcedBypass) noexcept
{
    const juce::ScopedNoDenormals noDenormals;
    const int size=buffer.getNumSamples();
    if(size<=0||buffer.getNumChannels()<1){midi.clear();return;}
    const auto e=writerEpoch.load(std::memory_order_acquire);
    if((e&1u)==0u)
    {
        const auto value=readParameters();
        std::atomic_thread_fence(std::memory_order_acquire);
        if(writerEpoch.load(std::memory_order_relaxed)==e) audioSettings=value;
    }
    const auto program=pendingProgram.load(std::memory_order_acquire);
    const auto value=program>=0?presets[static_cast<std::size_t>(program)].values:audioSettings;
    double tempo=0.0;
    if(auto* head=getPlayHead())
        if(const auto at=head->getPosition())
            if(const auto bpm=at->getBpm()) tempo=*bpm;
    engine.settings(value,tempo,forcedBypass);
    const auto nextTap=pendingTap.exchange(-1.0f,std::memory_order_acq_rel);
    if(nextTap>=0.0f)engine.recallTap(nextTap);
    commands(value);
    const auto monoIn=getTotalNumInputChannels()==1;
    auto* left=buffer.getWritePointer(0);
    auto* right=buffer.getNumChannels()>1&&getTotalNumOutputChannels()>1?buffer.getWritePointer(1):nullptr;
    for(int i=right?2:1;i<buffer.getNumChannels();++i) buffer.clear(i,0,size);
    int cursor=0;
    for(auto msg:midi)
    {
        const auto next=std::clamp(msg.samplePosition,cursor,size);
        engine.process(left+cursor,right?right+cursor:nullptr,next-cursor,monoIn);
        midiEvent(msg);
        cursor=next;
    }
    engine.process(left+cursor,right?right+cursor:nullptr,size-cursor,monoIn);
    midi.clear();
    savedTap.store(engine.tappedQuarter(),std::memory_order_relaxed);
    publishMeters(engine.telemetry());
}

void MagneticProcessor::publishMeters(const Telemetry& t) noexcept
{
    const std::array<float,9> values{t.tapeSpeed,t.delayMs,t.bpm,t.loopSeconds,t.tapePhase,
                                   t.inputPeak,t.outputPeak,t.springPeak,t.crease};
    for(std::size_t i=0;i<values.size();++i) floats[i].store(values[i],std::memory_order_relaxed);
    integers[0].store(t.heads,std::memory_order_relaxed);
    integers[1].store(t.loopStage,std::memory_order_relaxed);
    integers[2].store(static_cast<int>(t.clock),std::memory_order_relaxed);
}
Telemetry MagneticProcessor::readMeters() const noexcept
{
    std::array<float,9> value{};
    for(std::size_t i=0;i<value.size();++i) value[i]=floats[i].load(std::memory_order_relaxed);
    return {value[0],value[1],value[2],value[3],value[4],value[5],value[6],value[7],value[8],
            integers[0].load(std::memory_order_relaxed),integers[1].load(std::memory_order_relaxed),
            static_cast<ClockSource>(integers[2].load(std::memory_order_relaxed))};
}

int MagneticProcessor::getNumPrograms(){return static_cast<int>(presets.size());}
int MagneticProcessor::getCurrentProgram()
{
    const auto pending=pendingProgram.load(std::memory_order_acquire);
    return pending>=0?pending:currentProgram.load(std::memory_order_relaxed);
}
void MagneticProcessor::setCurrentProgram(int i)
{
    if(i>=0&&i<getNumPrograms())
    {
        pendingTap.store(0.0f,std::memory_order_release);
        pendingProgram.store(i,std::memory_order_release);
    }
}
const juce::String MagneticProcessor::getProgramName(int i)
{
    return i>=0&&i<getNumPrograms()?presets[static_cast<std::size_t>(i)].name:"";
}
void MagneticProcessor::publish(const Stored& value)
{
    publishing=value;
    writerEpoch.fetch_add(1,std::memory_order_acq_rel);
    for(std::size_t i=0;i<Count;++i)
    {
        const auto normal=controls[i]->convertTo0to1(value.values[i]);
        if(controls[i]->getValue()!=normal) controls[i]->setValueNotifyingHost(normal);
    }
    currentProgram.store(value.program,std::memory_order_relaxed);
    writerEpoch.fetch_add(1,std::memory_order_release);
    pendingTap.store(value.tapQuarter,std::memory_order_release);
    publishing.reset();
}
void MagneticProcessor::recall(int i)
{
    if(i<0||i>=getNumPrograms()) return;
    const std::scoped_lock guard(writeMutex);
    if(publishing) return;
    pendingProgram.store(-1,std::memory_order_release);
    publish({presets[static_cast<std::size_t>(i)].values,i});
    updateHostDisplay(ChangeDetails{}.withProgramChanged(true).withNonParameterStateChanged(true));
}
void MagneticProcessor::timerCallback()
{
    const std::scoped_lock guard(writeMutex);
    const auto pending=pendingProgram.load(std::memory_order_acquire);
    if(pending>=0&&!publishing)
    {
        publish({presets[static_cast<std::size_t>(pending)].values,pending});
        auto expected=pending;
        pendingProgram.compare_exchange_strong(expected,-1,std::memory_order_acq_rel);
        updateHostDisplay(ChangeDetails{}.withProgramChanged(true).withNonParameterStateChanged(true));
    }
    for(std::size_t i=0;i<releaseTimer.size();++i)
        if(releaseTimer[i]>0&&--releaseTimer[i]==0)
        {
            controls[actionParameters[i]]->setValueNotifyingHost(0.f);
            controls[actionParameters[i]]->endChangeGesture();
        }
}
void MagneticProcessor::edit(Index i,float value)
{
    auto& p=*controls[i];
    p.beginChangeGesture();
    p.setValueNotifyingHost(p.convertTo0to1(value));
    p.endChangeGesture();
}
void MagneticProcessor::fire(Index action)
{
    for(std::size_t i=0;i<actionParameters.size();++i)
        if(action==actionParameters[i])
        {
            if(releaseTimer[i]==0) controls[action]->beginChangeGesture();
            buttons.fetch_or(1u<<i,std::memory_order_release);
            controls[action]->setValueNotifyingHost(1.f);
            releaseTimer[i]=5;
            return;
        }
}

void MagneticProcessor::getStateInformation(juce::MemoryBlock& data)
{
    const std::scoped_lock guard(writeMutex);
    const auto tap=pendingTap.load(std::memory_order_acquire);
    const auto saved=publishing?*publishing:Stored{snapshot(),getCurrentProgram(),tap>=0.0f?tap:savedTap.load(std::memory_order_relaxed)};
    juce::XmlElement xml(stateName);
    xml.setAttribute("schema",1);
    xml.setAttribute("program",saved.program);
    xml.setAttribute("tapQuarter",juce::String(saved.tapQuarter,9));
    for(std::size_t i=0;i<Count;++i)
        xml.setAttribute(descriptors[i].id, juce::String(descriptors[i].kind==Kind::trigger?0.0f:saved.values[i],9));
    copyXmlToBinary(xml,data);
}
bool MagneticProcessor::restore(const void* data,int bytes)
{
    if(!data||bytes<=0||bytes>65536) return false;
    const auto xml=getXmlFromBinary(data,bytes);
    if(!xml||!xml->hasTagName(stateName)||xml->getStringAttribute("schema")!="1") return false;
    const auto program=parseNumber(xml->getStringAttribute("program"));
    if(!program||*program<0||*program>=getNumPrograms()||*program!=std::round(*program)) return false;
    Stored store{defaults(),static_cast<int>(*program)};
    if(xml->hasAttribute("tapQuarter"))
    {
        const auto tap=parseNumber(xml->getStringAttribute("tapQuarter"));
        if(!tap||(*tap!=0.0f&&(*tap<.15f||*tap>3.0f))) return false;
        store.tapQuarter=*tap;
    }
    for(std::size_t i=0;i<Count;++i)
    {
        const auto& d=descriptors[i];
        const auto number=parseNumber(xml->getStringAttribute(d.id));
        if(!number||*number<d.low||*number>d.high||(d.kind!=Kind::continuous&&*number!=std::round(*number))) return false;
        store.values[i]=d.kind==Kind::trigger?0.f:*number;
    }
    const std::scoped_lock guard(writeMutex);
    if(publishing) return false;
    pendingProgram.store(-1,std::memory_order_release);
    publish(store);
    return true;
}
void MagneticProcessor::setStateInformation(const void* data,int bytes){restore(data,bytes);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MagneticProcessor();}
