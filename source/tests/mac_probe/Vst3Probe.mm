// SPDX-License-Identifier: GPL-3.0-or-later
#include "Vst3Host.h"
#include "AllocationProbe.h"
#include "TapeEngine.hpp"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/vstspeaker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <dlfcn.h>
#include <CoreFoundation/CoreFoundation.h>
#import <AppKit/AppKit.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <string_view>
#include <vector>

void checkEditor(Steinberg::Vst::IEditController&, const std::filesystem::path&,
                 const std::function<void(int)>&, const std::function<void()>&);

namespace smoke
{
using namespace Steinberg::Vst;

class Module
{
public:
    explicit Module(const char* path)
    {
        handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!handle)
            throw std::runtime_error(dlerror());
        const auto bundlePath=std::filesystem::path(path).parent_path().parent_path().parent_path().string();
        const auto url=CFURLCreateFromFileSystemRepresentation(nullptr,reinterpret_cast<const UInt8*>(bundlePath.data()),bundlePath.size(),true);
        bundle=CFBundleCreate(nullptr,url); CFRelease(url);
        const auto entry = reinterpret_cast<bool(*)(CFBundleRef)>(dlsym(handle, "bundleEntry"));
        leave = reinterpret_cast<bool(*)()>(dlsym(handle, "bundleExit"));
        getFactory = reinterpret_cast<IPluginFactory*(*)()>(dlsym(handle, "GetPluginFactory"));
        require(bundle && entry && leave && getFactory && entry(bundle), "Mac VST3 bundle entry initialization");
    }
    ~Module()
    {
        if (leave)
            leave();
        if (handle)
            dlclose(handle);
        if (bundle) CFRelease(bundle);
    }
    IPluginFactory*( *getFactory)() = nullptr;
private:
    void* handle = nullptr;
    CFBundleRef bundle = nullptr;
    bool (*leave)() = nullptr;
};

class Host final : public HostObject<IHostApplication>
{
public:
    Host() : HostObject(INLINE_UID_OF(IHostApplication)) {}
    tresult PLUGIN_API getName(String128 out) override
    {
        constexpr std::u16string_view name = u"Magnetic Echo 3 Mac qualification host";
        std::copy(name.begin(), name.end(), out);
        out[name.size()] = 0;
        return kResultOk;
    }
    tresult PLUGIN_API createInstance(TUID, TUID, void** object) override
    {
        *object = nullptr;
        return kNoInterface;
    }
};

class Memory final : public HostObject<IBStream>
{
public:
    Memory() : HostObject(INLINE_UID_OF(IBStream)) {}
    tresult PLUGIN_API read(void* buffer, int32 bytes, int32* count) override
    {
        if (bytes < 0 || (bytes != 0 && buffer == nullptr))
            return kInvalidArgument;
        const auto available = pos < data.size() ? data.size() - pos : 0;
        const auto size = std::min(available, static_cast<std::size_t>(bytes));
        if (size != 0)
            std::memcpy(buffer, data.data() + pos, size);
        pos += size;
        if (count)
            *count = static_cast<int32>(size);
        return kResultOk;
    }
    tresult PLUGIN_API write(void* buffer, int32 bytes, int32* count) override
    {
        if (bytes < 0 || (bytes != 0 && buffer == nullptr) || bytes > (1 << 20))
            return kInvalidArgument;
        const auto size = static_cast<std::size_t>(bytes);
        data.resize(std::max(data.size(), pos + size));
        if (size != 0)
            std::memcpy(data.data() + pos, buffer, size);
        pos += size;
        if (count)
            *count = bytes;
        return kResultOk;
    }
    tresult PLUGIN_API seek(int64 offset, int32 mode, int64* result) override
    {
        constexpr int64 bound = 1 << 20;
        if (offset < -bound || offset > bound)
            return kInvalidArgument;
        if (mode == kIBSeekCur)
            offset += static_cast<int64>(pos);
        else if (mode == kIBSeekEnd)
            offset += static_cast<int64>(data.size());
        else if (mode != kIBSeekSet)
            return kInvalidArgument;
        if (offset < 0 || offset > bound)
            return kInvalidArgument;
        pos = static_cast<std::size_t>(offset);
        if (result)
            *result = offset;
        return kResultOk;
    }
    tresult PLUGIN_API tell(int64* result) override
    {
        if (result == nullptr)
            return kInvalidArgument;
        *result = static_cast<int64>(pos);
        return kResultOk;
    }
    std::vector<unsigned char> data;
    std::size_t pos = 0;
};

class ParamPoint final : public HostObject<IParamValueQueue>
{
public:
    ParamPoint(ParamID i, ParamValue v,int n) : HostObject(INLINE_UID_OF(IParamValueQueue)), id(i), value(v), frame(n) {}
    ParamID PLUGIN_API getParameterId() override { return id; }
    int32 PLUGIN_API getPointCount() override { return 1; }
    tresult PLUGIN_API getPoint(int32 i, int32& offset, ParamValue& result) override
    {
        if (i != 0)
            return kInvalidArgument;
        offset = frame;
        result = value;
        return kResultOk;
    }
    tresult PLUGIN_API addPoint(int32, ParamValue, int32&) override { return kNotImplemented; }
private:
    ParamID id;
    ParamValue value;
    int frame=0;
};

class Changes final : public HostObject<IParameterChanges>
{
public:
    Changes() : HostObject(INLINE_UID_OF(IParameterChanges)) {}
    void add(ParamID id, ParamValue value,int frame=0) { points.emplace_back(id,value,frame); }
    int32 PLUGIN_API getParameterCount() override { return static_cast<int32>(points.size()); }
    IParamValueQueue* PLUGIN_API getParameterData(int32 i) override
    {
        return i >= 0 && static_cast<std::size_t>(i) < points.size() ? &points[static_cast<std::size_t>(i)] : nullptr;
    }
    IParamValueQueue* PLUGIN_API addParameterData(const ParamID&, int32&) override { return nullptr; }
private:
    std::vector<ParamPoint> points;
};

std::string ascii(const String128 text)
{
    std::string result;
    for (std::size_t i = 0; i < 128 && text[i]; ++i)
        result += static_cast<char>(text[i]);
    return result;
}

template<typename T>
Ref<T> create(IPluginFactory& factory, const TUID cid, const TUID iid)
{
    void* holder = nullptr;
    require(factory.createInstance(cid, iid, &holder) == kResultOk && holder, "factory createInstance failed");
    return Ref<T>(static_cast<T*>(holder));
}

void exportPreset(const std::filesystem::path& path, const TUID classId, const Memory& saved)
{
    constexpr std::string_view hex = "0123456789ABCDEF";
    std::ofstream file(path, std::ios::binary);
    const auto integer = [&file](std::uint64_t value, unsigned width)
    {
        for (unsigned i = 0; i < width; ++i)
            file.put(static_cast<char>((value >> (8 * i)) & 0xff));
    };
    constexpr std::uint64_t header = 48;
    file.write("VST3", 4);
    integer(1, 4);
    for (std::size_t i = 0; i < sizeof(TUID); ++i)
    {
        const auto byte = static_cast<unsigned char>(classId[i]);
        file.put(hex[byte >> 4]);
        file.put(hex[byte & 15]);
    }
    integer(header + saved.data.size(), 8);
    file.write(reinterpret_cast<const char*>(saved.data.data()), static_cast<std::streamsize>(saved.data.size()));
    file.write("List", 4);
    integer(1, 4);
    file.write("Comp", 4);
    integer(header, 8);
    integer(saved.data.size(), 8);
    file.close();
    require(file.good(), "write .vstpreset");
}

using namespace magnetic;

ParamID pid(std::string_view id)
{
    ParamID hash = 0;
    for (const unsigned char c : id)
        hash = 31u * hash + c;
    return hash & 0x7fffffffu;
}

std::string unpack(const Memory& state)
{
    require(state.data.size() > 9 && std::memcmp(state.data.data(), "VC2!", 4) == 0, "JUCE XML envelope");
    std::size_t size = 0;
    for (unsigned i = 0; i < 4; ++i)
        size |= static_cast<std::size_t>(state.data[4 + i]) << (8 * i);
    require(size + 9 <= state.data.size() && state.data[size + 8] == 0, "XML size");
    return { reinterpret_cast<const char*>(state.data.data() + 8), size };
}

void pack(Memory& state, const std::string& xml)
{
    state.data.assign({ 'V', 'C', '2', '!' });
    for (unsigned i = 0; i < 4; ++i)
        state.data.push_back(static_cast<unsigned char>((xml.size() >> 8 * i) & 255u));
    state.data.insert(state.data.end(), xml.begin(), xml.end());
    state.data.push_back(0);
}

void readState(IComponent& component, Memory& memory)
{
    memory.data.clear();
    memory.pos = 0;
    require(component.getState(&memory) == kResultOk, "get VST3 state");
    memory.pos = 0;
}

void load(IComponent& component, IEditController* controller, Memory& memory)
{
    memory.pos = 0;
    require(component.setState(&memory) == kResultOk, "restore VST3 state");
    if (controller != nullptr)
    {
        memory.pos = 0;
        require(controller->setComponentState(&memory) == kResultOk, "synchronize controller state");
    }
}

std::string attribute(const std::string& xml, std::string_view name)
{
    const auto label = " " + std::string(name) + "=\"";
    const auto pos = xml.find(label);
    require(pos != std::string::npos, ("state missing " + std::string(name)).c_str());
    const auto start = pos + label.size();
    const auto end = xml.find('"', start);
    require(end != std::string::npos, "attribute termination");
    return xml.substr(start, end - start);
}

void allocationControl()
{
    if (!allocation::available)
        return;
    const auto use = reinterpret_cast<void*(*)(std::size_t)>(dlsym(RTLD_DEFAULT, "malloc"));
    require(use != nullptr, "allocation control symbol");
    allocation::guarded = true;
    auto* value = use(19);
    allocation::guarded = false;
    std::free(value);
    require(allocation::calls == 1, "allocation control observed malloc");
    allocation::calls = 0;
}

PClassInfo effectClass(IPluginFactory& factory)
{
    PClassInfo componentInfo{};
    for (int i = 0; i < factory.countClasses(); ++i)
    {
        require(factory.getClassInfo(i, &componentInfo) == kResultOk, "enumerate VST3 classes");
        if (std::string_view(componentInfo.category) == kVstAudioEffectClass)
        {
            require(std::string_view(componentInfo.name) == (std::getenv("KMA_EXPECTED_PRODUCT") ? std::getenv("KMA_EXPECTED_PRODUCT") : "Magnetic Echo 3"), "distinct factory name");
            return componentInfo;
        }
    }
    throw std::runtime_error("Magnetic Echo audio effect is missing");
}

struct HostEffect
{
    IComponent& component;
    IAudioProcessor& audio;
    ProcessContext context{};
    int inputChannels=2,outputChannels=2;
    bool active=false;
    std::size_t calls=0;
    HostEffect(IComponent& c, IAudioProcessor& a) : component(c), audio(a) {}

    void configure(int channels, int rate, ProcessModes mode=kRealtime,int outputs=0)
    {
        stop();
        inputChannels=channels;
        outputChannels=outputs>0?outputs:channels;
        SpeakerArrangement input=channels==1?SpeakerArr::kMono:SpeakerArr::kStereo;
        SpeakerArrangement output=outputChannels==1?SpeakerArr::kMono:SpeakerArr::kStereo;
        require(audio.setBusArrangements(&input,1,&output,1)==kResultOk,"host bus arrangement");
        require(component.activateBus(kAudio,kInput,0,true)==kResultOk,"activate input");
        require(component.activateBus(kAudio,kOutput,0,true)==kResultOk,"activate output");
        ProcessSetup setup{mode,kSample32,2048,static_cast<double>(rate)};
        require(audio.setupProcessing(setup)==kResultOk,"configure VST3 processing");
        require(component.setActive(true)==kResultOk,"activate VST3");
        require(audio.setProcessing(true)==kResultOk,"start VST3");
        require(audio.getLatencySamples()==0 && audio.getTailSamples()==30u*static_cast<unsigned>(rate),"tail and zero added latency");
        context={};
        context.sampleRate=rate;
        context.state=ProcessContext::kPlaying|ProcessContext::kTempoValid|ProcessContext::kTimeSigValid;
        context.tempo=120; context.timeSigNumerator=context.timeSigDenominator=4;
        processMode=mode;
        active=true;
    }
    void stop()
    {
        if (!active) return;
        audio.setProcessing(false);
        component.setActive(false);
        active=false;
    }
    ~HostEffect(){stop();}
    void block(float* left,float* right,int frames,Changes* change=nullptr)
    {
        float* channels[]{left,right};
        AudioBusBuffers inputs{},outputs{};
        inputs.numChannels=inputChannels;
        outputs.numChannels=outputChannels;
        inputs.channelBuffers32=outputs.channelBuffers32=channels;
        ProcessData data{};
        data.processMode=processMode;
        data.symbolicSampleSize=kSample32;
        data.numSamples=frames;
        data.numInputs=data.numOutputs=1;
        data.inputs=&inputs;
        data.outputs=&outputs;
        data.inputParameterChanges=change;
        data.processContext=&context;
        allocation::guarded=true;
        const auto result=audio.process(data);
        allocation::guarded=false;
        ++calls;
        require(result==kResultOk,"native VST3 process status");
        context.projectTimeSamples+=frames;
    }
private:
    ProcessModes processMode=kRealtime;
};

void stateFor(Memory& memory,const Settings& value,int program)
{
    std::string xml="<MagneticEcho3State schema=\"1\" program=\""+std::to_string(program)+"\"";
    for(std::size_t i=0;i<Count;++i)
        xml+=" "+std::string(descriptors[i].id)+"=\""+std::to_string(value[i])+"\"";
    pack(memory,xml+"/>");
}
Settings stateValues(const Memory& memory,int program)
{
    const auto xml=unpack(memory);
    require(xml.find("<MagneticEcho3State ")!=std::string::npos&&attribute(xml,"schema")=="1","distinct versioned state");
    require(std::stoi(attribute(xml,"program"))==program,"program index stored");
    Settings values{};
    for(std::size_t i=0;i<Count;++i) values[i]=std::stof(attribute(xml,descriptors[i].id));
    return values;
}
void sameState(const Settings& a,const Settings& b)
{
    for(std::size_t i=0;i<Count;++i)
        require(std::abs(a[i]-b[i])<=1.3e-5f,(std::string("state value ")+descriptors[i].id).c_str());
}
double norm(std::size_t i,float x)
{
    return (x-descriptors[i].low)/(descriptors[i].high-descriptors[i].low);
}

void fill(float* l,float* r,int frames,int position,int rate)
{
    for(int i=0;i<frames;++i)
    {
        const auto t=6.283185307179586*(position+i)/rate;
        l[i]=static_cast<float>(.16*std::sin(211*t)+.1*std::cos(1521*t));
        r[i]=static_cast<float>(.17*std::sin(219*t+.1)+.08*std::cos(956*t));
    }
}

void compare(HostEffect& fx,const Settings& settings,int rate,int in,int out)
{
    fx.configure(in,rate,kRealtime,out);
    Engine reference;reference.prepare(rate,settings);
    std::array<float,1024> a{},b{},x{},y{};
    double maxError=0,energy=0;
    int cursor=0;
    const int passes=in==1&&out==1?30:25;
    for(int i=0;i<passes;++i)
        for(int n:{1,16,31,64,127,256,512,1024})
        {
            fill(a.data(),b.data(),n,cursor,rate);
            x=a;y=b;
            reference.settings(settings,120);
            reference.process(x.data(),out==2?y.data():nullptr,n,in==1);
            fx.block(a.data(),b.data(),n);
            for(int j=0;j<n;++j)
            {
                maxError=std::max(maxError,std::abs(static_cast<double>(a[j]-x[j])));
                if(out==2) maxError=std::max(maxError,std::abs(static_cast<double>(b[j]-y[j])));
                energy+=a[j]*a[j];
            }
            cursor+=n;
        }
    std::cout<<rate<<","<<in<<","<<out<<","<<cursor<<","<<maxError<<'\n';
    require(energy>0.01&&maxError<2.0e-6,"native VST3 agrees with portable engine");
}

int render(const char* module,int program,int rate,const char* input,const char* output,bool sweep=false)
{
    require(program>=0&&program<static_cast<int>(presets.size()),"valid preset");
    Module m(module);
    Host host;
    Ref<IPluginFactory> f(m.getFactory());require(static_cast<bool>(f),"factory");
    const auto info=effectClass(*f);
    auto component=create<IComponent>(*f,info.cid,INLINE_UID_OF(IComponent));
    require(component->initialize(&host)==kResultOk,"initialize renderer");
    auto audio=query<IAudioProcessor>(*component,INLINE_UID_OF(IAudioProcessor));
    require(static_cast<bool>(audio),"processor interface");
    HostEffect fx{*component,*audio};
    auto values=presets[static_cast<std::size_t>(program)].values;
    if(sweep) values=with({{Mix,.91f},{Time,.21f},{Repeats,.72f},{Age,.22f},{Wow,0.f},{Crinkle,0.f}});
    Memory state;stateFor(state,values,program);
    load(*component,nullptr,state);fx.configure(2,rate,kOffline);
    const bool loop=soundOnSound(presets[static_cast<std::size_t>(program)].values);
    std::ifstream src(input,std::ios::binary);
    std::ofstream dst(output,std::ios::binary);
    std::array<std::array<float,2>,512> inputBlock{};
    std::array<float,512> l{},r{};
    std::int64_t frames=0;
    while(src)
    {
        src.read(reinterpret_cast<char*>(inputBlock.data()),sizeof inputBlock);
        const auto bytes=src.gcount();
        require(bytes%8==0,"whole stereo frames");
        const int n=static_cast<int>(bytes/8);
        if(n<=0)break;
        for(int i=0;i<n;++i){l[i]=inputBlock[i][0];r[i]=inputBlock[i][1];}
        Changes points;
        if(sweep&&frames>=rate&&frames<rate*3)
        {
            const auto t=static_cast<double>(frames-rate)/(2.*rate);
            points.add(pid(descriptors[Time].id),.21+.64*std::sin(t*3.141592653589793));
        }
        if(loop)
        {
            const auto close=512*static_cast<int>(1.30*rate/512);
            const auto erase=512*static_cast<int>(5.05*rate/512);
            if(frames==0||frames==close||frames==erase)points.add(pid(descriptors[Splice].id),1.);
            if(frames==512||frames==close+512||frames==erase+512)points.add(pid(descriptors[Splice].id),0.);
        }
        fx.block(l.data(),r.data(),n,&points);
        for(int i=0;i<n;++i)
        {
            require(std::isfinite(l[i])&&std::isfinite(r[i]),"finite native render");
            inputBlock[i]={l[i],r[i]};
        }
        dst.write(reinterpret_cast<const char*>(inputBlock.data()),bytes);
        frames+=n;
    }
    require(frames>0&&dst.good(),"native render written");
    fx.stop();
    require(component->terminate()==kResultOk,"renderer teardown");
    std::cout<<"PASS native render "<<presets[static_cast<std::size_t>(program)].name<<", "<<rate<<" Hz, "<<frames<<" frames\n";
    return 0;
}

int run(const char* path,const std::filesystem::path& out,bool gui)
{
    Host host;Module module(path);Ref<IPluginFactory> f(module.getFactory());require(static_cast<bool>(f),"factory");
    auto extended=query<IPluginFactory3>(*f,INLINE_UID_OF(IPluginFactory3));
    if(extended)extended->setHostContext(&host);
    const auto cls=effectClass(*f);
    auto component=create<IComponent>(*f,cls.cid,INLINE_UID_OF(IComponent));
    require(component->initialize(&host)==kResultOk,"effect initialize");
    auto audio=query<IAudioProcessor>(*component,INLINE_UID_OF(IAudioProcessor));
    require(audio&&audio->canProcessSampleSize(kSample32)==kResultOk,"32-bit processing");
    TUID controllerCid{};
    require(component->getControllerClassId(controllerCid)==kResultOk,"effect controller CID");
    auto controller=create<IEditController>(*f,controllerCid,INLINE_UID_OF(IEditController));
    require(controller->initialize(&host)==kResultOk,"controller initialize");
    auto compConnection=query<IConnectionPoint>(*component,INLINE_UID_OF(IConnectionPoint));
    auto ctrlConnection=query<IConnectionPoint>(*controller,INLINE_UID_OF(IConnectionPoint));
    require(compConnection&&ctrlConnection,"wrapper connections");
    require(compConnection->connect(ctrlConnection.get())==kResultOk&&ctrlConnection->connect(compConnection.get())==kResultOk,"controller linkage");
    HostEffect fx{*component,*audio};
    ParamID programId=0;
    std::set<ParamID> ids;
    std::size_t found=0;
    for(int i=0;i<controller->getParameterCount();++i)
    {
        Steinberg::Vst::ParameterInfo info{};
        require(controller->getParameterInfo(i,info)==kResultOk&&ids.insert(info.id).second,"unique VST3 parameter IDs");
        if(info.flags&Steinberg::Vst::ParameterInfo::kIsProgramChange){programId=info.id;require(info.stepCount==static_cast<int>(presets.size())-1,"program count");}
        for(const auto& d:descriptors)
            if(info.id==pid(d.id))
            {
                require((info.flags&Steinberg::Vst::ParameterInfo::kCanAutomate)!=0,"contract parameter is automatable");
                ++found;
            }
    }
    require(found==Count&&programId!=0,"all 24 exact parameter IDs and VST3 bank");
    auto midiMapping=query<IMidiMapping>(*controller,INLINE_UID_OF(IMidiMapping));
    ParamID tapControl=0;
    require(midiMapping&&midiMapping->getMidiControllerAssignment(0,0,80,tapControl)==kResultOk,"VST3 exposes MIDI CC 80 tap");
    std::cout<<"PASS VST3 scan, all 24 host parameters and MIDI mapping\n";
    allocationControl();
    std::filesystem::create_directories(out/"VST3_presets");
    std::vector<Memory> stored(presets.size());
    auto initial=defaults();
    Memory initialState;
    stateFor(initialState,initial,0);
    load(*component,controller.get(),initialState);
    fx.configure(2,48000);
    std::array<float,512> left{},right{};
    for(int i=0;i<static_cast<int>(presets.size());++i)
    {
        const auto value=static_cast<double>(i)/(presets.size()-1);
        String128 name{};
        require(controller->getParamStringByValue(programId,value,name)==kResultOk&&ascii(name)==presets[i].name,"program names");
        fx.stop();
        load(*component,controller.get(),initialState);
        require(controller->setParamNormalized(programId,value)==kResultOk,"host program selection");
        readState(*component,stored[i]);
        sameState(stateValues(stored[i],i),presets[static_cast<std::size_t>(i)].values);
        exportPreset(out/"VST3_presets"/(std::string(presets[i].name)+".vstpreset"),cls.cid,stored[i]);
    }
    fx.stop();
    auto fresh=create<IComponent>(*f,cls.cid,INLINE_UID_OF(IComponent));
    require(fresh->initialize(&host)==kResultOk,"instantiate independent recall effect");
    for(int i=0;i<static_cast<int>(stored.size());++i)
    {
        Memory replay;
        Memory selectedState=stored[i];
        if (const char* directory=std::getenv("KMA_PRESET_DIRECTORY")) {
            const auto file=std::filesystem::path(directory)/(std::string(presets[static_cast<std::size_t>(i)].name)+".vstpreset");
            std::ifstream in(file,std::ios::binary);
            const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});
            require(bytes.size()>76 && std::memcmp(bytes.data(),"VST3",4)==0,"packaged preset header");
            require(std::string_view(reinterpret_cast<const char*>(bytes.data()+8),32)=="ABCDEF019182FAEB4B6D616C4D456133","packaged preset CID");
            auto u64=[&](std::size_t offset){std::uint64_t v=0;require(offset+8<=bytes.size(),"preset field bounds");for(unsigned k=0;k<8;k++)v|=std::uint64_t(bytes[offset+k])<<(8*k);return v;};
            const auto list=u64(40);require(list+28<=bytes.size()&&std::memcmp(bytes.data()+list,"List",4)==0&&std::memcmp(bytes.data()+list+8,"Comp",4)==0,"preset component chunk list");
            const auto start=u64(list+12),length=u64(list+20);require(start+length<=list,"preset component chunk bounds");
            selectedState.data.assign(bytes.begin()+start,bytes.begin()+start+length);selectedState.pos=0;
        }
        load(*fresh,nullptr,selectedState);readState(*fresh,replay);
        sameState(stateValues(replay,i),presets[static_cast<std::size_t>(i)].values);
    }
    require(fresh->terminate()==kResultOk,"recall processor shuts down");
    std::cout<<"PASS all 14 program names, VST3 preset exports and fresh instance recall\n";
    for(int rate:{44100,48000,96000})
        for(const auto layout:{std::pair{1,1},std::pair{1,2},std::pair{2,2}})
        {
            fx.stop();load(*component,controller.get(),stored[4]);
            Memory actual;readState(*component,actual);
            compare(fx,stateValues(actual,4),rate,layout.first,layout.second);
        }
    std::cout<<"PASS nine native bus/rate comparisons, zero latency and tail declaration\n";
    fx.stop();load(*component,controller.get(),initialState);
    fx.configure(2,48000);
    auto changed=initial;
    for(std::size_t i=0;i<Count;++i)
    {
        const auto& d=descriptors[i];
        if(d.kind==Kind::trigger)continue;
        changed[i]=d.kind==Kind::continuous?d.low+.71f*(d.high-d.low):d.initial==1.f?0.f:d.high;
    }
    Changes automation;
    for(std::size_t i=0;i<Count;++i)
        if(descriptors[i].kind!=Kind::trigger) automation.add(pid(descriptors[i].id),norm(i,changed[i]));
    fx.block(left.data(),right.data(),512,&automation);
    Memory saved;
    readState(*component,saved);
    sameState(stateValues(saved,0),changed);
    fx.stop();load(*component,controller.get(),initialState);load(*component,controller.get(),saved);
    Memory restored;
    readState(*component,restored);sameState(stateValues(restored,0),changed);
    auto xml=unpack(saved);
    const auto where=xml.find("schema=\"1\"");
    require(where!=std::string::npos,"state schema");
    xml.replace(where,10,"schema=\"2\"");
    Memory bad;pack(bad,xml);
    load(*component,controller.get(),bad);
    readState(*component,restored);sameState(stateValues(restored,0),changed);
    std::cout<<"PASS named automation changes, transactional invalid-state rejection, and recall\n";

    fx.stop();load(*component,controller.get(),initialState);fx.configure(2,48000);
    Changes firstTap;firstTap.add(tapControl,1.,216);
    left.fill(.045f);right.fill(.045f);
    fx.block(left.data(),right.data(),512,&firstTap);
    for(int i=0;i<36;++i)
    {
        fill(left.data(),right.data(),512,i*512,48000);fx.block(left.data(),right.data(),512);
    }
    Changes secondTap;secondTap.add(tapControl,1.,91);
    fx.block(left.data(),right.data(),512,&secondTap);
    Memory tempoState;
    readState(*component,tempoState);
    const auto expectedTap=(37*512+91-216)/48000.0;
    require(std::abs(std::stod(attribute(unpack(tempoState),"tapQuarter"))-expectedTap)<1e-7,
            "MIDI tap interval uses actual VST3 sample offsets");
    fx.stop();load(*component,controller.get(),initialState);load(*component,controller.get(),tempoState);
    fx.configure(2,48000);
    fx.block(left.data(),right.data(),512);
    Memory tempoRecalled;
    readState(*component,tempoRecalled);
    require(attribute(unpack(tempoState),"tapQuarter")==attribute(unpack(tempoRecalled),"tapQuarter"),
            "manual tap quarter survives VST3 state recall");
    std::cout<<"PASS sample-offset VST3 MIDI CC taps and native tap-time state recall\n";

    auto looping=presets[7].values;
    looping[Mix]=1.0f;
    Memory loopState;stateFor(loopState,looping,7);
    fx.stop();load(*component,controller.get(),loopState);fx.configure(2,48000);
    left.fill(.04f);right.fill(.04f);
    fx.block(left.data(),right.data(),512,&firstTap);
    for(int i=0;i<26;++i)
    {
        fill(left.data(),right.data(),512,512*i,48000);fx.block(left.data(),right.data(),512);
    }
    left.fill(0);right.fill(0);fx.block(left.data(),right.data(),512,&secondTap);
    float loopPeak=0.0f;
    for(int i=0;i<15;++i)
    {
        left.fill(0);right.fill(0);fx.block(left.data(),right.data(),512);
        for(const auto sample:left)loopPeak=std::max(loopPeak,std::abs(sample));
    }
    require(loopPeak>.035f,"CC 80 closes an audible Sound on Sound splice in the actual VST3");
    std::cout<<"PASS VST3 Sound on Sound closed by MIDI taps, repeat peak "<<loopPeak<<'\n';

    fx.stop();load(*component,controller.get(),stored[4]);fx.configure(2,48000);
    for(int i=0;i<192;++i)
    {
        Changes controls;
        controls.add(pid(descriptors[Machine].id),((i/7)%3)/2.);
        controls.add(pid(descriptors[Mode].id),((i/9)%3)/2.);
        controls.add(pid(descriptors[Time].id),(i*13%101)/100.);
        controls.add(pid(descriptors[Repeats].id),(i*31%101)/100.);
        fill(left.data(),right.data(),512,i*512,48000);
        fx.block(left.data(),right.data(),512,&controls);
        require(std::all_of(left.begin(),left.end(),[](float a){return std::isfinite(a)&&std::abs(a)<8.f;}),"finite native automation stress");
    }
    if(gui)
    {
        int source=0;
        auto scene=[&](int i)
        {
            fx.stop();load(*component,controller.get(),stored[static_cast<std::size_t>(i)]);
            fx.configure(2,48000);
            source=0;
        };
        auto playing=[&]
        {
            for(int i=0;i<62;++i)
            {
                fill(left.data(),right.data(),512,source,48000);
                fx.block(left.data(),right.data(),512);
                source+=512;
            }
        };
        checkEditor(*controller,out/"screenshots",scene,playing);
    }
    fx.stop();
    require(allocation::calls==0,"no native heap calls while processing");
    std::cout<<"PASS "<<fx.calls<<" native VST3 callbacks; heap instrumentation NOT AVAILABLE on this Mac adapter\n";
    compConnection->disconnect(ctrlConnection.get());
    ctrlConnection->disconnect(compConnection.get());
    require(controller->terminate()==kResultOk&&component->terminate()==kResultOk,"host teardown");
    return 0;
}
}

int probeMain(int argc,char** argv)
{
    try
    {
        if((argc==7||argc==8)&&std::string_view(argv[1])=="--render")
            return smoke::render(argv[2],std::stoi(argv[3]),std::stoi(argv[4]),argv[5],argv[6],
                                 argc==8&&std::string_view(argv[7])=="--sweep");
        if(argc==3||argc==4)
            return smoke::run(argv[1],argv[2],argc==4&&std::string_view(argv[3])=="--gui");
        throw std::runtime_error("usage: magnetic_vst3_probe MODULE OUTPUT [--gui] or --render MODULE PROGRAM RATE INPUT_F32 OUTPUT_F32");
    }
    catch(const std::exception& e)
    {
        std::cerr<<"FAIL "<<e.what()<<'\n';
        return 1;
    }
}

// No X11 editor adapter on macOS; native DAW UI is checked separately.
void checkEditor(Steinberg::Vst::IEditController&, const std::filesystem::path&,
                 const std::function<void(int)>&, const std::function<void()>&)
{ throw std::runtime_error("Use native DAW UI checks, not the Linux X11 adapter"); }
int main(int argc,char** argv) {
    @autoreleasepool { [NSApplication sharedApplication]; return probeMain(argc,argv); }
}
