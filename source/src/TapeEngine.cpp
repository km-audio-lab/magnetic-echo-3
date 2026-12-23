// SPDX-License-Identifier: AGPL-3.0-only
#include "TapeEngine.hpp"
#include "spring_reverb/SpringReverbDSP.hpp"
#include "tape/TapeDSP.hpp"
#include "tape_echo/TapeEchoDSP.hpp"

#include <cstdint>
#include <limits>
#include <vector>

namespace magnetic
{
namespace
{
constexpr double pi=nulltapeecho::kPi;
constexpr std::array<double,3> fixedGap{.125,.375,.750};
constexpr std::array<double,3> multiGap{.174,.366,.600};
constexpr std::array<double,3> fixedBeat{.25,.75,1.0};

struct Frame { float l=0, r=0; };
Frame operator+(Frame a,Frame b) noexcept { return {a.l+b.l,a.r+b.r}; }
Frame operator-(Frame a,Frame b) noexcept { return {a.l-b.l,a.r-b.r}; }
Frame operator*(Frame a,float b) noexcept { return {a.l*b,a.r*b}; }
Frame mix(Frame a,Frame b,float amount) noexcept { return a+(b-a)*amount; }
float peak(Frame s) noexcept { return std::max(std::abs(s.l),std::abs(s.r)); }
float clean(float x) noexcept { return std::isfinite(x)&&std::abs(x)>=1e-27f ? x : 0.0f; }
float internal(float x) noexcept { return std::clamp(clean(x),-16.f,16.f); }
float toFloat(double x) noexcept
{
    constexpr double limit=std::numeric_limits<float>::max();
    return clean(static_cast<float>(std::clamp(x,-limit,limit)));
}
float stepped(float current,float desired,float step) noexcept
{
    return current+std::clamp(desired-current,-step,step);
}
double period(float time,double lo,double hi) noexcept { return lo*std::pow(hi/lo,time); }
double onePole(double hz,double rate) noexcept { return -std::expm1(-2.0*pi*hz/rate); }
bool validBpm(double value) noexcept { return std::isfinite(value)&&value>=20.0&&value<=400.0; }
int highest(int mask) noexcept { return (mask&4)?2:(mask&2)?1:0; }
float dbGain(float db) noexcept { return std::pow(10.f,db/20.f); }
float echoMix(float knob) noexcept { return knob<.75f ? (2.f/3.f)*knob : .5f+2.f*(knob-.75f); }

using Position=std::int64_t;
Position wrap(Position value,Position size) noexcept
{
    const auto i=value%size;
    return i<0 ? i+size : i;
}
struct Window { Position start=0, length=0; };

class Surface
{
public:
    void prepare(std::size_t size) { cells.assign(size,{}); generation=1; }
    void erase() noexcept { ++generation; }
    Position size() const noexcept { return static_cast<Position>(cells.size()); }
    std::size_t memory() const noexcept { return cells.capacity()*sizeof(Cell); }

    Frame read(double pos,Window loop={}) const noexcept
    {
        const auto n=static_cast<Position>(std::floor(pos));
        const auto t=static_cast<float>(pos-static_cast<double>(n));
        const auto a=at(n-1,loop), b=at(n,loop), c=at(n+1,loop), d=at(n+2,loop);
        // Four-point Hermite. Transport coordinates are shared by both audio channels.
        return b+(c-a+(a*2.f-b*5.f+c*4.f-d+(d-a+(b-c)*3.f)*t)*t)*(.5f*t);
    }
    void write(Position pos,Frame value,Window loop) noexcept
    {
        cells[physical(pos,loop)]={value,generation};
    }
private:
    struct Cell { Frame audio; std::uint64_t epoch=0; };
    std::size_t physical(Position value,Window loop) const noexcept
    {
        if(loop.length>0) value=loop.start+wrap(value-loop.start,loop.length);
        return static_cast<std::size_t>(wrap(value,size()));
    }
    Frame at(Position index,Window loop) const noexcept
    {
        const auto& c=cells[physical(index,loop)];
        return c.epoch==generation ? c.audio : Frame{};
    }
    std::vector<Cell> cells;
    std::uint64_t generation=1;
};

struct Writer
{
    double position=0;
    Frame last{};
    bool valid=false;
    void write(Surface& surface,double end,double motion,Frame value,Window loop={}) noexcept
    {
        const auto begin=valid?position:end-motion;
        const auto from=static_cast<Position>(std::floor(begin))+1;
        const auto to=static_cast<Position>(std::floor(end));
        // Normal travel deposits at most six cells in an audio sample.
        if(end>=begin&&end-begin<=8.0)
        {
            const auto reciprocal=1.0/std::max(1e-6,end-begin);
            for(auto i=from;i<=to;++i)
                surface.write(i,mix(last,value,static_cast<float>((i-begin)*reciprocal)),loop);
        }
        position=end;
        last=value;
        valid=true;
    }
};

class Motion
{
public:
    explicit Motion(std::uint32_t seed=1) : random(seed==0?1:seed) {}
    double step(double fs,double speed,float wow,float crinkle,float age) noexcept
    {
        constexpr std::array<double,4> frequency{.55,1.37,6.9,11.3};
        std::array<double,4> sine{};
        const auto pace=std::clamp(std::sqrt(speed),.65,1.7);
        for(std::size_t i=0;i<frequency.size();++i)
        {
            phase[i]+=frequency[i]*pace/fs;
            if(phase[i]>=1.) phase[i]-=1.;
            sine[i]=std::sin(2*pi*phase[i]);
        }
        if(crinkle>.0001f)
        {
            if(--wait<=0)
            {
                const auto density=(.35+5.0*crinkle*crinkle)*speed;
                wait=std::max(1,static_cast<int>(fs*(.38+1.1*noise())/density));
                span=std::max(2,static_cast<int>((.018+.073*noise())*fs/pace));
                remaining=span;
                depth=(.32f+.64f*noise())*crinkle;
            }
        }
        else
        {
            wait=0;
            remaining=0;
        }
        loss=0.0f;
        if(remaining>0)
        {
            const auto t=1.0f-static_cast<float>(remaining--)/static_cast<float>(span);
            loss=depth*4.f*t*(1.f-t);
        }
        const auto rotating=(.023+.014*age)*wow*(sine[0]+.31*sine[1])
                            +.014*wow*(sine[2]+.40*sine[3]);
        return speed*(1.0+rotating-.038*loss);
    }
    float noise() noexcept
    {
        random^=random<<13;
        random^=random>>17;
        random^=random<<5;
        return static_cast<float>(random>>8)*(1.0f/16777216.f);
    }
    float loss=0.0f;
private:
    std::array<double,4> phase{0.,.3,0.,.6};
    std::uint32_t random;
    int wait=0,span=1,remaining=0;
    float depth=0;
};

class MagneticPath
{
public:
    void controls(double fs,double speed,float age,float bias,float contour,bool singleTrack) noexcept
    {
        const auto motion=std::clamp(std::pow(speed,.54),.52,1.9);
        const double bandwidth=singleTrack?11000.0:16300.0;
        const double top=bandwidth*std::pow(.108,age)*motion*(1.09-.23*bias);
        const double recordHz=std::min(fs*.42,fs*.40*std::min(speed,1.0));
        const double lowHz=20.0*std::pow(30.0,contour);
        drive=.60f+3.05f*bias;
        magneticBias=.022f+.255f*bias*bias;
        const auto normal=1.f+magneticBias*magneticBias;
        compensation=(.985f-.30f*bias*bias)*normal*std::sqrt(normal)/drive;
        recording=onePole(recordHz,fs);
        emphasis=onePole(2050.0*motion,fs);
        low=onePole(lowHz,fs);
        humidity=onePole(2280.0,fs);
        dc=onePole(13.0,fs);
        for(int i=0;i<2;++i)
        {
            lowPass[i].lowpass(top,.70,fs);
            bump[i].peak(fs,62.0*motion,.92,1.25+1.1*age);
        }
    }
    Frame playback(Frame input,float crease) noexcept
    {
        auto frame=Frame{static_cast<float>(bump[0].tick(lowPass[0].run(input.l))),
                         static_cast<float>(bump[1].tick(lowPass[1].run(input.r)))};
        bass=bass+(frame-bass)*static_cast<float>(low);
        softened=softened+(frame-softened)*static_cast<float>(humidity);
        return (frame-bass+(softened-frame)*(.69f*crease))*(1.f-.82f*crease);
    }
    Frame print(Frame input,float activity,float age,Motion& fluctuation) noexcept
    {
        input={internal(input.l),internal(input.r)};
        record=record+(input-record)*static_cast<float>(recording);
        smooth=smooth+(record-smooth)*static_cast<float>(emphasis);
        const auto signal=(record+(record-smooth)*.17f)*drive;
        // NULL Tape's asymmetric curve with a short memory of its transfer error.
        const auto left=static_cast<float>(nulltape::satCurve(signal.l+.085f*error.l,magneticBias));
        const auto right=static_cast<float>(nulltape::satCurve(signal.r+.085f*error.r,magneticBias));
        error={std::clamp(signal.l-left,-2.f,2.f),std::clamp(signal.r-right,-2.f,2.f)};
        const auto hiss=.00042f*age*age*std::min(1.f,activity*3.f);
        Frame curved{compensation*left,compensation*right};
        if(hiss>1e-12f) curved=curved+Frame{fluctuation.noise()-.5f, fluctuation.noise()-.5f}*hiss;
        offset=offset+(curved-offset)*static_cast<float>(dc);
        return curved-offset;
    }
private:
    std::array<nulltapeecho::Biquad,2> lowPass{};
    std::array<nulltape::Biquad,2> bump{};
    Frame bass,softened,record,smooth,offset,error;
    double recording=0,emphasis=0,low=0,humidity=0,dc=0;
    float drive=1,magneticBias=0,compensation=1;
};

struct MachineState
{
    Surface tape;
    Writer writer;
    Motion motion;
    MagneticPath tone;
    double phase=0, speed=1;
    Frame wet{};
    float activity=0.0f;
};

struct Clock
{
    ClockSource source=ClockSource::free;
    double tap=0, midi=0, host=0, pulseInterval=0;
    std::int64_t now=0, lastTap=-1, lastPulse=-1;
    int pulses=0;
    bool running=true;
    double quarter(const Settings& p,double fs) noexcept
    {
        if(enabled(p,Sync))
        {
            if(host>0) { source=ClockSource::host; return 60./host*beatValues[selected(p,Division)]; }
            if(midi>0&&running&&now-lastPulse<static_cast<std::int64_t>(2.*fs))
            {
                source=ClockSource::midi;
                return midi*beatValues[selected(p,Division)];
            }
        }
        if(tap>0)
        {
            source=ClockSource::tapped;
            return tap*(enabled(p,Sync)?beatValues[selected(p,Division)]:1.0);
        }
        source=ClockSource::free;
        return 0;
    }
    double bpm() const noexcept
    {
        switch(source)
        {
            case ClockSource::host: return host;
            case ClockSource::midi: return midi==0?0:60./midi;
            case ClockSource::tapped: return tap==0?0:60./tap;
            default: return 0;
        }
    }
};
}

Geometry geometry(const Settings& p,double quarterSeconds) noexcept
{
    Geometry result;
    const auto machine=selected(p,Machine), mode=selected(p,Mode);
    result.heads=masks[3*machine+mode];
    if(machine==2)
    {
        if(mode==2)
        {
            result.speed=enabled(p,Fast)||p[Time]<.5f ? 2. : 1.;
            result.reportedSeconds=20./result.speed;
            return result;
        }
        const bool fast=mode==0;
        const double small=fast?.025:.05, big=fast?.770:1.5;
        result.speed=fast?2.:1.;
        result.reportedSeconds=quarterSeconds>0?std::clamp(quarterSeconds,small,big):period(p[Time],small,big);
        result.gaps[0]=result.reportedSeconds*result.speed;
        return result;
    }
    result.gaps=machine==0?fixedGap:multiGap;
    const auto anchor=machine==0 ? fixedGap[mode] : multiGap[2];
    const auto wanted=quarterSeconds>0 ? quarterSeconds*(machine==0?fixedBeat[mode]:1.0)
                                      : period(p[Time],anchor/2.5,anchor/.5);
    result.speed=std::clamp(anchor/wanted,.20,4.5);
    result.reportedSeconds=result.gaps[highest(result.heads)]/result.speed;
    return result;
}

struct Engine::State
{
    Settings p=defaults();
    Settings smooth=defaults();
    MachineState fixed,single;
    Geometry reel, moving;
    Clock clock;
    nullspring::SpringReverbProcessor spring;
    Window window{};
    double first=0, rate=48000, motorCoefficient=0, slow=0, sampledQuarter=0;
    double writeGap=0;
    std::array<double,3> gap{};
    std::array<float,3> weight{};
    Frame outgoing{};
    float route=0, gate=1, hardWet=1, eraseFade=0, regenSmooth=0, panSpread=0;
    float inputGain=1, outputGain=1, inputTarget=1, outputTarget=1;
    float metersIn=0,metersOut=0,metersSpring=0;
    int controlFrame=0, stage=0;
    bool sos=false, forcedBypass=false, latchInfinite=false;

    void tune() noexcept
    {
        const bool useSingle=selected(p,Machine)==2;
        sampledQuarter=clock.quarter(p,rate);
        const auto target=geometry(p,sampledQuarter);
        if(useSingle) moving=target; else reel=target;
        const bool nextSos=soundOnSound(p);
        if(nextSos!=sos)
        {
            if(sos&&window.length>0)
            {
                const auto n=std::floor(single.phase);
                single.phase=window.start+wrap(static_cast<Position>(n)-window.start,window.length)+(single.phase-n);
            }
            single.writer.valid=false;
            if(stage==1) stage=0;
            sos=nextSos;
        }
    }
    void filters() noexcept
    {
        fixed.tone.controls(rate,fixed.speed,smooth[Age],smooth[Bias],smooth[Contour],false);
        single.tone.controls(rate,single.speed,smooth[Age],smooth[Bias],smooth[Contour],true);
    }
    void settleFirstSample() noexcept
    {
        if(clock.now!=0) return;
        fixed.speed=reel.speed;
        single.speed=moving.speed;
        for(int i=0;i<3;++i) gap[i]=reel.gaps[i]*rate;
        if(!sos) writeGap=moving.gaps[0]*rate;
        filters();
    }
    void erase() noexcept
    {
        outgoing=single.wet;
        eraseFade=1.f;
        single.tape.erase();
        single.writer={};
        stage=0;
        window={};
    }
    void splice() noexcept
    {
        if(!sos) return;
        if(stage==0)
        {
            first=std::floor(single.phase);
            stage=1;
        }
        else if(stage==1)
        {
            const auto length=static_cast<Position>(std::floor(single.phase-first));
            if(length<static_cast<Position>(.050*rate)) return;
            window={static_cast<Position>(first),std::min(length,single.tape.size())};
            single.phase=first+window.length;
            single.writer.valid=false;
            stage=2;
        }
        else erase();
    }
    float feedback() const noexcept
    {
        const auto repeats=smooth[Repeats];
        if(latchInfinite||enabled(p,Infinite)) return 1.38f;
        return repeats*(.81f+.44f*repeats*repeats);
    }
    Frame reelSample(Frame input,float feedbackGain) noexcept
    {
        auto& sp=fixed;
        sp.speed+=motorCoefficient*(reel.speed-sp.speed);
        const auto step=sp.motion.step(rate,sp.speed,smooth[Wow],smooth[Crinkle],smooth[Age]);
        Frame wet{},returnSignal{};
        float sum=0;
        const auto active=reel.heads;
        panSpread=stepped(panSpread,(active&(active-1))!=0?1.f:0.f,static_cast<float>(1./(.026*rate)));
        for(int i=0;i<3;++i)
        {
            const float gain=(active&(1<<i))!=0?1.f:0.f;
            weight[i]=stepped(weight[i],gain,static_cast<float>(1./(.026*rate)));
            gap[i]+=motorCoefficient*(reel.gaps[i]*rate-gap[i]);
            if(weight[i]<=0.f) continue;
            const auto heard=sp.tape.read(sp.phase-gap[i])*weight[i];
            returnSignal=returnSignal+heard;
            const float panning=(i-1)*.19f*panSpread;
            wet=wet+Frame{heard.l*(1.f-panning),heard.r*(1.f+panning)};
            sum+=weight[i];
        }
        const auto norm=1.f/std::max(1.f,sum);
        const auto coloured=sp.tone.playback(wet*norm,sp.motion.loss);
        const auto shared=returnSignal*norm;
        // Panning is confined to the playback signal. Re-record both selected heads on the same tape.
        const float center=.26f;
        const auto magneticReturn=coloured*(1.f-center)+shared*center;
        sp.activity=std::max(peak(input)+peak(coloured),sp.activity*.999f);
        const auto next=sp.tone.print(input+magneticReturn*feedbackGain,sp.activity,smooth[Age],sp.motion);
        sp.writer.write(sp.tape,sp.phase,step,next);
        sp.phase+=step;
        sp.wet=coloured;
        return coloured;
    }
    Frame singleSample(Frame input,float feedbackGain) noexcept
    {
        auto& sp=single;
        sp.speed+=motorCoefficient*(moving.speed-sp.speed);
        const auto step=sp.motion.step(rate,sp.speed,smooth[Wow],smooth[Crinkle],smooth[Age]);
        const auto loop=sos?window:Window{};
        const auto audible=sp.tape.read(sp.phase,loop);
        const auto tone=sp.tone.playback(audible,sp.motion.loss);
        auto wet=tone;
        if(!sos)
        {
            // Change the write head's position while the playback head advances at motor speed.
            const auto delta=std::clamp((moving.gaps[0]*rate-writeGap)*motorCoefficient,
                                        -.62*step,.62*step);
            writeGap+=delta;
            sp.activity=std::max(peak(input)+peak(tone),sp.activity*.999f);
            const auto next=sp.tone.print(input+tone*feedbackGain,sp.activity,smooth[Age],sp.motion);
            sp.writer.write(sp.tape,sp.phase+writeGap,step,next);
        }
        else
        {
            if(enabled(p,Record)&&gate>1e-5f)
            {
                const auto life=enabled(p,Infinite)||latchInfinite ? 1.08f : .68f+.36f*smooth[Repeats];
                sp.activity=std::max(peak(input)+peak(tone),sp.activity*.999f);
                const auto next=sp.tone.print(input+tone*life,sp.activity,smooth[Age],sp.motion);
                sp.writer.write(sp.tape,sp.phase,step,next,loop);
            }
            else sp.writer.valid=false;
            if(loop.length>0)
            {
                const auto n=std::floor(sp.phase);
                const auto along=static_cast<double>(wrap(static_cast<Position>(n)-loop.start,loop.length))+(sp.phase-n);
                const auto seam=std::max(1.0,std::min(.003*rate*sp.speed,.18*loop.length));
                wet=wet*static_cast<float>(std::clamp(std::min(along,loop.length-along)/seam,0.0,1.0));
            }
        }
        sp.phase+=step;
        if(eraseFade>0.f)
        {
            wet=mix(wet,outgoing,eraseFade);
            eraseFade=std::max(0.f,eraseFade-static_cast<float>(1.0/(.008*rate)));
        }
        sp.wet=wet;
        return wet;
    }
    Frame render(Frame dry) noexcept
    {
        const bool bypass=enabled(p,Bypass)||forcedBypass;
        const auto ramp=static_cast<float>(1.0/(.012*rate));
        gate=stepped(gate,bypass?0.f:1.f,ramp);
        hardWet=stepped(hardWet,bypass&&!enabled(p,Trails)?0.f:1.f,ramp);
        inputGain+=static_cast<float>(slow)*(inputTarget-inputGain);
        outputGain+=static_cast<float>(slow)*(outputTarget-outputGain);
        for(auto i:{Mix,Repeats,Age,Wow,Spring,Crinkle,Bias,Contour})
            smooth[i]+=static_cast<float>(slow)*(p[i]-smooth[i]);
        if(--controlFrame<=0)
        {
            filters();
            controlFrame=48;
        }
        const auto input=Frame{internal(dry.l),internal(dry.r)}*(inputGain*gate);
        route=stepped(route,selected(p,Machine)==2?1.f:0.f,static_cast<float>(1.0/(.034*rate)));
        regenSmooth+=static_cast<float>(slow)*(feedback()-regenSmooth);
        const auto wetReel=route<1.f?reelSample(input,regenSmooth):Frame{};
        const auto wetSingle=route>0.f?singleSample(input,regenSmooth):Frame{};
        const auto echo=mix(wetReel,wetSingle,route);
        const auto springIn=input*.66f+echo*.42f;
        Frame springOut{};
        spring.process(&springIn.l,&springIn.r,&springOut.l,&springOut.r,1);
        springOut=springOut*(.82f*smooth[Spring]);
        const auto m=echoMix(smooth[Mix]);
        const auto dryGain=(1.f-gate*m)*(1.f+gate*(outputGain-1.f));
        const auto wet=(echo*m+springOut)*(hardWet*outputGain);
        const auto out=Frame{toFloat(static_cast<double>(dry.l)*dryGain+wet.l),
                             toFloat(static_cast<double>(dry.r)*dryGain+wet.r)};
        metersIn=std::max(metersIn,peak(dry));
        metersOut=std::max(metersOut,peak(out));
        metersSpring=std::max(metersSpring,peak(springOut));
        ++clock.now;
        return out;
    }
};

Engine::Engine()=default;
Engine::~Engine()=default;

void Engine::prepare(double sampleRate,const Settings& settings,std::uint32_t seed)
{
    state=std::make_unique<State>();
    auto& s=*state;
    s.rate=std::isfinite(sampleRate)?std::clamp(sampleRate,8000.,192000.):48000.;
    s.fixed.tape.prepare(static_cast<std::size_t>(std::lround(s.rate*2.0)));
    s.single.tape.prepare(static_cast<std::size_t>(std::lround(s.rate*20.0)));
    s.fixed.motion=Motion(seed);
    s.single.motion=Motion(seed^0x6d5ab37du);
    s.spring.setSampleRate(s.rate);
    const double tank[]{2.20,61.,3850.,43.,3.7,100.};
    s.spring.setParams(tank);
    s.p=s.smooth=sanitise(settings);
    s.motorCoefficient=-std::expm1(-1./(.093*s.rate));
    s.slow=-std::expm1(-1./(.017*s.rate));
    s.gate=enabled(s.p,Bypass)?0.f:1.f;
    s.hardWet=enabled(s.p,Bypass)&&!enabled(s.p,Trails)?0.f:1.f;
    s.inputTarget=s.inputGain=dbGain(s.p[InputDb]);
    s.outputTarget=s.outputGain=dbGain(s.p[OutputDb]+6.f*(s.p[Boost]-.5f));
    const bool single=selected(s.p,Machine)==2;
    s.route=single?1.f:0.f;
    auto reel=s.p; if(single) reel[Machine]=0;
    auto moving=s.p; if(!single){moving[Machine]=2;moving[Mode]=1;}
    s.reel=geometry(reel);
    s.moving=geometry(moving);
    s.sos=soundOnSound(s.p);
    for(int i=0;i<3;++i)
    {
        s.gap[i]=s.reel.gaps[i]*s.rate;
        s.weight[i]=(s.reel.heads&(1<<i))?1.f:0.f;
    }
    s.fixed.speed=s.reel.speed;
    s.single.speed=s.moving.speed;
    s.panSpread=(s.reel.heads&(s.reel.heads-1))!=0?1.0f:0.0f;
    s.writeGap=(s.sos?.25:s.moving.gaps[0])*s.rate;
    s.regenSmooth=s.feedback();
    s.filters();
}

void Engine::settings(const Settings& values,double hostBpm,bool hardHostBypass) noexcept
{
    if(!state) return;
    auto& s=*state;
    const auto next=sanitise(values);
    if(next[Time]!=s.p[Time]) s.clock.tap=0;
    if(next[InputDb]!=s.p[InputDb]) s.inputTarget=dbGain(next[InputDb]);
    if(next[OutputDb]!=s.p[OutputDb]||next[Boost]!=s.p[Boost])
        s.outputTarget=dbGain(next[OutputDb]+6.f*(next[Boost]-.5f));
    s.p=next;
    s.forcedBypass=hardHostBypass;
    s.clock.host=validBpm(hostBpm)?hostBpm:0;
    s.tune();
    s.settleFirstSample();
    s.metersIn=s.metersOut=s.metersSpring=0;
}
void Engine::event(Event event) noexcept
{
    if(!state) return;
    auto& s=*state;
    auto& c=s.clock;
    switch(event)
    {
        case Event::tap:
            if(s.sos){s.splice();break;}
            if(c.lastTap>=0)
            {
                const auto seconds=(c.now-c.lastTap)/s.rate;
                if(seconds>=.15&&seconds<=3.0)
                {
                    c.tap=c.tap>0&&std::abs(seconds-c.tap)<.18*c.tap ? .30*c.tap+.70*seconds : seconds;
                    s.tune();
                }
            }
            c.lastTap=c.now;
            break;
        case Event::splice: s.splice(); break;
        case Event::erase: if(s.sos) s.erase(); break;
        case Event::startClock:
            c.lastPulse=-1; c.midi=0; c.pulseInterval=0; c.pulses=0; c.running=true;
            s.tune();
            break;
        case Event::stopClock: c.running=false; s.tune(); break;
        case Event::clock:
            if(c.running&&c.lastPulse>=0)
            {
                const auto delta=(c.now-c.lastPulse)/s.rate;
                if(delta>.004&&delta<.13)
                {
                    c.pulseInterval=c.pulses==0?delta:.84*c.pulseInterval+.16*delta;
                    c.pulses=std::min(c.pulses+1,24);
                    if(c.pulses>=4&&validBpm(60.0/(24.*c.pulseInterval)))
                    {
                        c.midi=24.*c.pulseInterval;
                        s.tune();
                    }
                }
            }
            c.lastPulse=c.now;
            break;
        case Event::infiniteOn: s.latchInfinite=true; break;
        case Event::infiniteOff: s.latchInfinite=false; break;
    }
}

void Engine::recallTap(double seconds) noexcept
{
    if(!state) return;
    state->clock.tap=seconds>=.15&&seconds<=3.0?seconds:0.0;
    state->clock.lastTap=-1;
    state->tune();
    state->settleFirstSample();
}
float Engine::tappedQuarter() const noexcept
{
    return state?static_cast<float>(state->clock.tap):0.0f;
}

void Engine::process(float* left,float* right,int frames,bool monoInput) noexcept
{
    if(!state||!left||frames<=0) return;
    auto& s=*state;
    for(int i=0;i<frames;++i)
    {
        const auto a=clean(left[i]), b=right&&!monoInput?clean(right[i]):a;
        const auto out=s.render({a,b});
        if(right){left[i]=out.l;right[i]=out.r;}
        else left[i]=.5f*out.l+.5f*out.r;
    }
}
Telemetry Engine::telemetry() const noexcept
{
    if(!state) return {};
    const auto& s=*state;
    const bool moving=selected(s.p,Machine)==2;
    const auto& sp=moving?s.single:s.fixed;
    const auto nominal=s.sos ? (s.window.length>0 ? static_cast<double>(s.window.length)/s.rate : 20.) : 0.;
    const auto gap=moving?s.writeGap:s.gap[highest(s.reel.heads)];
    const auto secs=nominal/std::max(.1,sp.speed);
    const auto delay=s.sos?secs:gap/(s.rate*sp.speed);
    const auto rotation=sp.phase/(s.rate*.64);
    return {static_cast<float>(sp.speed),static_cast<float>(delay*1000.0),static_cast<float>(s.clock.bpm()),
            static_cast<float>(secs),static_cast<float>(rotation-std::floor(rotation)),s.metersIn,s.metersOut,s.metersSpring,
            sp.motion.loss,moving?1:s.reel.heads,s.stage,s.clock.source};
}
std::size_t Engine::allocatedBytes() const noexcept
{
    return state?sizeof(State)+state->fixed.tape.memory()+state->single.tape.memory()
        +static_cast<std::size_t>(state->rate*.26+84.)*sizeof(double):0;
}
}
