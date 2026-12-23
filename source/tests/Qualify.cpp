// SPDX-License-Identifier: AGPL-3.0-only
#include "TapeEngine.hpp"

#include <chrono>
#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

using namespace magnetic;
namespace
{
constexpr double tau=6.28318530717958647;
constexpr int fs=48000;
using Audio=std::vector<float>;

void require(bool condition,const char* explanation)
{
    if(!condition) throw std::runtime_error(explanation);
}
Settings clean()
{
    return with({{Mix,1},{Repeats,0},{Age,0},{Crinkle,0},{Wow,0},{Spring,0},{Contour,0},{Bias,.14f}});
}
void render(Engine& engine, Audio& a, const Settings& p, int block=257,double bpm=0,Audio* second=nullptr,bool mono=false)
{
    for(std::size_t i=0;i<a.size();i+=static_cast<unsigned>(block))
    {
        const auto n=std::min(a.size()-i,static_cast<std::size_t>(block));
        engine.settings(p,bpm);
        engine.process(a.data()+i,second?second->data()+i:nullptr,static_cast<int>(n),mono);
    }
}
double maxAbs(const Audio& a,std::size_t from,std::size_t to)
{
    double maximum=0;
    for(std::size_t i=from;i<std::min(to,a.size());++i) maximum=std::max(maximum,std::abs(static_cast<double>(a[i])));
    return maximum;
}
double rms(const Audio& a,std::size_t from,std::size_t to)
{
    double power=0;
    for(std::size_t i=from;i<to;++i) power+=static_cast<double>(a[i])*a[i];
    return std::sqrt(power/(to-from));
}
double component(const Audio& a,double frequency,int rate,std::size_t begin,std::size_t end)
{
    std::complex<double> sum{};
    const auto unit=std::polar(1.0,-tau*frequency/rate);
    std::complex<double> phase{1,0};
    for(auto i=begin;i<end;++i)
    {
        sum+=static_cast<double>(a[i])*phase;
        phase*=unit;
    }
    return std::abs(sum);
}
Audio sine(double f,int n,int rate=fs,float level=.2f)
{
    Audio a(static_cast<std::size_t>(n));
    for(int i=0;i<n;++i) a[i]=level*static_cast<float>(std::sin(tau*f*i/rate));
    return a;
}
Audio impulse(const Settings& p,int rate=fs,double bpm=0,double seconds=2.0,float amplitude=.4f)
{
    Engine e;e.prepare(rate,p);
    Audio a(static_cast<std::size_t>(seconds*rate));
    a[0]=amplitude;
    render(e,a,p,137,bpm);
    return a;
}
void heads(std::ofstream& data,bool multi)
{
    constexpr std::array<std::array<double,2>,3> paired{{{.145,.305},{.305,.5},{.145,.5}}};
    constexpr std::array<double,3> single{.125,.375,.5};
    for(int sr:{44100,48000,96000})
        for(int mode=0;mode<3;++mode)
        {
            auto p=clean();p[Machine]=multi?1.f:0.f;p[Mode]=static_cast<float>(mode);p[Sync]=1;
            const auto sound=impulse(p,sr,120,1.12);
            auto times=multi?paired[mode]:std::array<double,2>{single[mode],-1.};
            auto remaining=sound;
            for(double seconds:times)
            {
                if(seconds<0) continue;
                const auto reference=static_cast<int>(std::round(sr*seconds));
                const auto searchBegin=reference-static_cast<int>(sr*.001);
                const auto searchEnd=reference+static_cast<int>(sr*.004);
                auto find=std::max_element(sound.begin()+searchBegin,sound.begin()+searchEnd,
                                           [](float a,float b){return std::abs(a)<std::abs(b);});
                const auto peak=*find;
                const auto measured=static_cast<double>(std::distance(sound.begin(),find))/sr;
                data<<(multi?"Multi":"Fixed")<<','<<static_cast<char>('A'+mode)<<','<<sr<<','<<seconds<<','<<measured<<','<<peak<<'\n';
                require(std::abs(peak)>.034f&&std::abs(measured-seconds)<.0015,"Expected head impulse did not arrive on time");
                std::fill(remaining.begin()+searchBegin,remaining.begin()+reference+static_cast<int>(sr*.032),0.f);
            }
            require(maxAbs(remaining,0,remaining.size())<.001,"An extra head produced an unscheduled first-repeat impulse");
            if(multi)
            {
                p[Repeats]=.65f;
                const auto echoes=impulse(p,sr,120,1.17);
                const auto sum=static_cast<int>((times[0]+times[1])*sr);
                require(maxAbs(echoes,sum-4,sum+sr/300)>.001,"Both Multi heads must participate in the feedback surface");
            }
        }
}
void movement(std::ofstream& metrics)
{
    for(int machine:{0,2})
    {
        auto p=clean();
        p[Machine]=static_cast<float>(machine);p[Mode]=machine==0?2.f:1.f;p[Time]=.74f;
        Engine e;e.prepare(fs,p);
        auto input=sine(600,static_cast<int>(.43*fs));
        render(e,input,p);
        p[Time]=.39f;
        Audio out(fs);
        render(e,out,p);
        const auto expect=static_cast<int>(fs*(machine==0?.25:.21));
        double winning=0,best=0;
        for(int frequency=300;frequency<=1800;frequency+=3)
        {
            const auto actual=component(out,frequency,fs,expect,expect+fs/8);
            if(actual>best){best=actual;winning=frequency;}
        }
        metrics<<"moving_printed_pitch,"<<machine<<','<<winning<<','<<best<<'\n';
        require(best>1.8,"Printed probe should still be audible after editing Time");
        if(machine==0) require(winning>665,"A faster fixed-head motor must raise the pitch of tape already printed");
        else require(std::abs(winning-600.)<12.,"Moving the record head preserves the pitch of already-printed samples");
    }
    auto a=clean();a[Machine]=2;a[Mode]=0;a[Time]=.92f;
    auto b=a;b[Mode]=1;
    const auto x=impulse(a),y=impulse(b);
    const auto aa=component(x,7900,fs,0,x.size())/component(x,800,fs,0,x.size());
    const auto bb=component(y,7900,fs,0,y.size())/component(y,800,fs,0,y.size());
    metrics<<"double_vs_normal_bandwidth,7900,"<<aa<<','<<bb<<'\n';
    require(geometry(a).speed==2&&geometry(b).speed==1&&aa>bb*1.04,"Double speed should retain higher recorded bandwidth");
}
void loop(std::ofstream& metrics)
{
    for(int sr:{44100,48000})
    {
        for(int fast:{0,1})
        {
            auto p=clean();p[Machine]=2;p[Mode]=2;p[Time]=fast?.31f:.61f;p[Fast]=static_cast<float>(fast);
            const auto seconds=fast?10:20;
            Engine e;e.prepare(sr,p);
            auto phrase=sine(320,sr/6,sr);
            render(e,phrase,p,317);
            Audio tail(static_cast<std::size_t>((seconds+.2)*sr)-phrase.size());
            render(e,tail,p,317);
            const auto boundary=static_cast<int>(seconds*sr-phrase.size());
            metrics<<"loop_full,"<<sr<<','<<seconds<<','<<maxAbs(tail,boundary,boundary+sr/12)<<'\n';
            require(std::abs(e.telemetry().loopSeconds-seconds)<.001,"10/20 second full reel length");
            require(maxAbs(tail,0,boundary-sr/200)<.0002&&maxAbs(tail,boundary,boundary+sr/12)>.07,
                    "Full tape replay at exact physical capacity");
        }
        auto p=clean();p[Machine]=2;p[Mode]=2;p[Time]=.65f;p[Repeats]=.85f;
        Engine e;e.prepare(sr,p);
        const auto length=sr/3;
        e.event(Event::splice);
        auto original=sine(300,length,sr,.26f);
        render(e,original,p);
        e.event(Event::splice);
        require(e.telemetry().loopStage==2&&std::abs(e.telemetry().loopSeconds-1./3.)<.0001,"Tap twice closes the splice");
        auto second=sine(780,length,sr,.18f);
        render(e,second,p);
        p[Record]=0;
        Audio check(static_cast<std::size_t>(length));
        render(e,check,p);
        const auto low=component(check,300,sr,sr/60,length-sr/60);
        const auto high=component(check,780,sr,sr/60,length-sr/60);
        metrics<<"overdub,"<<sr<<','<<low<<','<<high<<'\n';
        require(low>100&&high>75,"Both layers must survive sound-on-sound rerecording");
        e.event(Event::tap);
        std::fill(check.begin(),check.end(),0.f);
        render(e,check,p);
        require(e.telemetry().loopStage==0&&maxAbs(check,sr/40,check.size())<.006,"Third tap erases and restores the full tape");
    }
    auto p=clean();p[Machine]=2;p[Mode]=1;p[Time]=.8f;
    Engine e;e.prepare(fs,p);
    auto phrase=sine(311,fs/5);
    render(e,phrase,p);
    p[Mode]=2;p[Record]=0;
    Audio tail(fs*2);
    render(e,tail,p);
    require(maxAbs(tail,fs/5,tail.size())>.06,"Single B tape must carry into C");
}
void modulation(std::ofstream& metrics)
{
    auto p=clean();p[Wow]=.9f;p[Time]=.57f;
    Engine e;e.prepare(fs,p);
    Audio velocity(fs*4),a(fs*4),b(fs*4);
    auto last=0.f;
    for(std::size_t i=0;i<velocity.size();++i)
    {
        auto source=static_cast<float>(.15*std::sin(tau*211*i/fs));
        a[i]=b[i]=source;
        if(i==0) e.settings(p,0);
        e.process(a.data()+i,b.data()+i,1);
        const auto phase=e.telemetry().tapePhase;
        auto delta=phase-last;
        if(delta<0) delta+=1.f;
        velocity[i]=delta*.64f*fs;
        last=phase;
    }
    require(a==b,"The fixed heads must share one correlated transport in stereo");
    const auto dc=std::accumulate(velocity.begin(),velocity.end(),0.0)/velocity.size();
    for(auto& x:velocity) x-=static_cast<float>(dc);
    const auto speed=geometry(p).speed;
    const auto wow=component(velocity,.55*std::sqrt(speed),fs,0,velocity.size());
    const auto flutter=component(velocity,6.9*std::sqrt(speed),fs,0,velocity.size());
    const auto outOfBand=component(velocity,43,fs,0,velocity.size());
    metrics<<"wow_flutter_velocity,"<<wow<<','<<flutter<<','<<outOfBand<<'\n';
    require(wow>250&&flutter>150&&outOfBand*8<std::min(wow,flutter),"Distinct low wow and higher flutter bands");
}
void coloration(std::ofstream& metrics)
{
    auto p=clean();
    double previous=10;
    for(float age:{0.f,.25f,.5f,.75f,1.f})
    {
        p[Age]=age;
        const auto a=impulse(p);
        const auto ratio=component(a,7300,fs,0,a.size())/component(a,620,fs,0,a.size());
        metrics<<"tape_age,"<<age<<','<<ratio<<'\n';
        require(ratio<previous,"Age should monotonically reduce high-band repeat response");
        previous=ratio;
    }
    for(float contour:{0.f,1.f})
    {
        auto c=clean();c[Contour]=contour;
        const auto x=impulse(c);
        const auto ratio=component(x,110,fs,0,x.size())/component(x,1800,fs,0,x.size());
        metrics<<"low_end_contour,"<<contour<<','<<ratio<<'\n';
        if(contour==0) previous=ratio;
        else require(ratio<previous*.4,"Low End Contour should high-pass the repeat independently from Tape Age");
        c[Mix]=0;
        const auto d=impulse(c);
        require(d[0]==.4f&&maxAbs(d,1,d.size())==0,"Low End Contour leaves the dry path intact");
    }
    for(float bias:{0.f,1.f})
    {
        auto c=clean();c[Bias]=bias;c[Time]=.91f;
        const auto delay=geometry(c).reportedSeconds;
        auto signal=sine(440,static_cast<int>(.33*fs),fs,.61f);
        signal.resize(fs*2);
        Engine e;e.prepare(fs,c);render(e,signal,c);
        const auto begin=static_cast<std::size_t>((delay+.04)*fs);
        const auto end=begin+fs/4;
        const auto harmonic=(component(signal,880,fs,begin,end)+component(signal,1320,fs,begin,end))
                            /component(signal,440,fs,begin,end);
        const auto loud=rms(signal,begin,end);
        metrics<<"bias_thd,"<<bias<<','<<harmonic<<','<<loud<<'\n';
        if(bias==0) previous=harmonic;
        else require(harmonic>previous*2.0&&loud<.21,"Overbias increases harmonics and reduces clean echo headroom");
    }
}
void crinkle(std::ofstream& metrics)
{
    const auto experiment=[&](float time,std::uint32_t seed)
    {
        auto p=clean();p[Time]=time;p[Crinkle]=.88f;
        Engine e;e.prepare(fs,p,seed);
        auto a=sine(400,fs*7);std::size_t edges=0;float last=0;
        for(std::size_t i=0;i<a.size();i+=16)
        {
            e.settings(p,0);e.process(a.data()+i,nullptr,static_cast<int>(std::min<std::size_t>(16,a.size()-i)));
            const auto crease=e.telemetry().crease;
            if(last<=0&&crease>0) ++edges;
            last=crease;
        }
        return std::pair{edges,std::move(a)};
    };
    const auto a=experiment(.1f,982u), b=experiment(.1f,982u), c=experiment(.1f,983u),d=experiment(.92f,982u);
    metrics<<"crinkle_fast_slow,"<<a.first<<','<<d.first<<'\n';
    require(a.second==b.second&&a.second!=c.second&&a.first>d.first*2,"Seeded irregular dropouts must respond to tape speed");
}
void springAndFeedback(std::ofstream& metrics,bool springTest)
{
    if(springTest)
    {
        auto p=clean();p[Mix]=0;p[Spring]=.85f;
        const auto a=impulse(p,fs,0,3.4);
        const auto early=maxAbs(a,500,static_cast<std::size_t>(.3*fs));
        const auto late=maxAbs(a,fs*3,a.size());
        metrics<<"spring_only,"<<early<<','<<late<<'\n';
        require(a[0]==.4f&&early>.002&&late<early*.02,"Independent spring, with a decaying dispersive wet path");
        return;
    }
    for(float repeats:{0.f,.50f,.80f,.98f,1.f})
    {
        auto p=clean();p[Time]=.18f;p[Repeats]=repeats;p[Bias]=.2f;
        auto signal=sine(260,fs/2,fs,.22f);signal.resize(fs*7);
        Engine e;e.prepare(fs,p);render(e,signal,p);
        const auto late=rms(signal,fs*6,signal.size());
        double mean=std::accumulate(signal.begin()+fs*6,signal.end(),0.0)/fs;
        metrics<<"feedback,"<<repeats<<','<<late<<','<<mean<<'\n';
        require(maxAbs(signal,0,signal.size())<2.5&&std::abs(mean)<.02,"Feedback and DC remain bounded at all repeat amounts");
        if(repeats==0) require(late<1e-6,"Zero feedback produces one repeat");
    }
    auto p=clean();p[Time]=.15f;p[Infinite]=1;
    auto signal=sine(210,fs/2);signal.resize(fs*6);
    Engine e;e.prepare(fs,p);render(e,signal,p);
    const auto sustained=rms(signal,fs*5,signal.size());
    metrics<<"infinite,"<<sustained<<",0,0\n";
    require(sustained>.025&&maxAbs(signal,0,signal.size())<3,"Infinite mode must regenerate real tape audio at a bounded level");
}
void ioAndClock(std::ofstream& metrics)
{
    auto p=clean();p[Machine]=1;p[Mode]=2;p[Time]=.10f;
    Engine e;e.prepare(fs,p);
    auto left=sine(411,fs/3),right=left;
    render(e,left,p,128,0,&right,true);
    double image=0;
    for(std::size_t i=0;i<left.size();++i) image=std::max(image,std::abs(static_cast<double>(left[i]-right[i])));
    require(image>.002,"Paired stereo heads open a real stereo image for mono input");
    auto trails=clean();trails[Time]=0;trails[Repeats]=.72f;trails[Mix]=.6f;
    e.prepare(fs,trails);
    Audio a(fs/8);
    a[0]=.7f;render(e,a,trails);
    trails[Bypass]=1;
    Audio tail(fs);
    render(e,tail,trails);
    require(maxAbs(tail,fs/12,tail.size())>.003,"Bypass trails still sound");
    trails[Trails]=0;trails[OutputDb]=8;
    auto before=sine(487,fs/4);auto out=before;
    render(e,out,trails);
    require(std::equal(out.begin()+800,out.end(),before.begin()+800),"Hard bypass reaches exact dry despite wet and boost settings");
    auto s=clean();s[Mode]=0;s[Sync]=1;
    e.prepare(fs,s);
    e.settings(s,0);
    e.event(Event::startClock);
    Audio clockPulse(1000);
    for(int i=0;i<48;++i){e.event(Event::clock);e.process(clockPulse.data(),nullptr,1000);std::fill(clockPulse.begin(),clockPulse.end(),0.f);}
    require(e.telemetry().clock==ClockSource::midi&&std::abs(e.telemetry().bpm-120)<.05f,"The audio-clock MIDI fallback follows 24 PPQN");
    e.settings(s,75);
    require(e.telemetry().clock==ClockSource::host&&e.telemetry().bpm==75,"Valid host tempo takes precedence");
    e.settings(s,0);e.event(Event::stopClock);
    e.event(Event::tap);
    Audio beat(fs/2);
    e.process(beat.data(),nullptr,static_cast<int>(beat.size()));
    e.event(Event::tap);
    require(e.telemetry().clock==ClockSource::tapped&&e.telemetry().bpm==120,"Manual tap fallback measures actual sample time");
    const auto saved=e.tappedQuarter();
    e.prepare(44100,s);
    e.recallTap(saved);
    require(e.telemetry().clock==ClockSource::tapped&&e.telemetry().bpm==120,"Tap time recall is independent of the new sample rate");
    metrics<<"stereo_image,"<<image<<",0,0\n";
}
void blockGrid(std::ofstream& metrics)
{
    auto p=clean();p[Machine]=1;p[Mode]=2;p[Time]=.12f;p[Spring]=.44f;p[Repeats]=.5f;
    for(int sr:{44100,48000,96000})
    {
        Engine e;
        auto dry=sine(362,sr/2,sr);
        auto reference=dry;
        e.prepare(sr,p);
        render(e,reference,p,257);
        for(int size:{1,16,64,512,2048})
        {
            auto candidate=dry;
            e.prepare(sr,p);
            e.process(nullptr,nullptr,0);
            const auto start=std::chrono::steady_clock::now();
            render(e,candidate,p,size);
            const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
            metrics<<"block_grid,"<<sr<<','<<size<<','<<(seconds*200.)<<','<<e.allocatedBytes()<<'\n';
            require(reference==candidate,"Unchanged parameters must render independently of host buffer partition");
        }
    }
}
void transitionsAndStress(std::ofstream& metrics,bool stress)
{
    Engine e;auto p=clean();p[Repeats]=.94f;p[Mix]=.73f;
    e.prepare(fs,p);
    Audio a(512),b(512);
    std::uint32_t random=0x603a836eu;
    auto uniform=[&]{random^=random<<13;random^=random>>17;random^=random<<5;return static_cast<float>(random>>8)/16777216.f;};
    float largest=0,maximum=0,last=0;
    for(int run=0;run<(stress?430:150);++run)
    {
        if(run%(stress?7:16)==0)
        {
            p[Machine]=static_cast<float>(run%3);p[Mode]=static_cast<float>((run/3)%3);
            p[Time]=uniform();
            if(stress) for(auto i:{Bias,Age,Contour,Spring,Crinkle,Wow,Repeats,Boost}) p[i]=uniform();
        }
        if(stress&&run%28==0){e.event(Event::splice);e.event(Event::erase);}
        for(int i=0;i<512;++i)
        {
            a[i]=static_cast<float>(.13*std::sin(tau*190*(512*run+i)/fs));
            b[i]=stress?(uniform()-.5f)*.6f:a[i];
        }
        if(stress&&run%11==0){a[31]=std::numeric_limits<float>::infinity();b[57]=std::numeric_limits<float>::quiet_NaN();}
        e.settings(p,0);e.process(a.data(),b.data(),512);
        for(std::size_t j=0;j<a.size();++j)
        {
            require(std::isfinite(a[j])&&std::isfinite(b[j]),"Randomized automation must stay finite");
            largest=std::max(largest,std::abs(a[j]-last));last=a[j];
            maximum=std::max({maximum,std::abs(a[j]),std::abs(b[j])});
        }
    }
    metrics<<(stress?"random":"changes")<<','<<largest<<','<<maximum<<'\n';
    require(maximum<4.0f&&(stress||largest<.36f),"Abrupt changes remain bounded without a transition click");
}
}

int main(int argc,char** argv)
{
    if(argc!=2){std::cerr<<"usage: magnetic_qualify OUTPUT_DIRECTORY\n";return 2;}
    const auto folder=std::filesystem::path(argv[1]);
    std::filesystem::create_directories(folder);
    std::ofstream peaks(folder/"head_impulses.csv"),results(folder/"metrics.csv");
    peaks<<"machine,mode,rate,target_seconds,peak_seconds,peak_amplitude\n";
    results<<std::setprecision(9);
    int failed=0;
    auto test=[&](const char* gate,const auto& f){
        try{f();std::cout<<"PASS "<<gate<<'\n';}
        catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<gate<<" | "<<e.what()<<'\n';}
    };
    test("A01 fixed head counts, timings and sync",[&]{heads(peaks,false);});
    test("A02 paired heads, no third tap, common regenerative loop",[&]{heads(peaks,true);});
    test("A03 and A05 moving record head vs motor bends and speed-dependent bandwidth",[&]{movement(results);});
    test("A04 full reel at 44.1/48, splice, carryover, overdub and erase",[&]{loop(results);});
    test("A06 correlated wow and flutter spectrum",[&]{modulation(results);});
    test("A07 A09 A10 tape age, bias harmonics and independent contour",[&]{coloration(results);});
    test("A08 seeded speed-dependent crinkle",[&]{crinkle(results);});
    test("A11 dispersive spring with echo Mix at zero",[&]{springAndFeedback(results,true);});
    test("A12 first repeat, saturated regeneration and infinite hold",[&]{springAndFeedback(results,false);});
    test("A13 buses, trails, hard bypass and all three clock sources",[&]{ioAndClock(results);});
    test("A14 block nulls, rate changes and A15 timing/memory grid",[&]{blockGrid(results);});
    test("A18 mode switching and simultaneous edit continuity",[&]{transitionsAndStress(results,false);});
    test("A19 randomized controls and hostile samples",[&]{transitionsAndStress(results,true);});
    return failed==0?0:1;
}
