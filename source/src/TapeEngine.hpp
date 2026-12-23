// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "MagneticParams.hpp"
#include <cstdint>
#include <memory>

namespace magnetic
{
enum class Event { tap, splice, erase, clock, startClock, stopClock, infiniteOn, infiniteOff };
enum class ClockSource { free, tapped, host, midi };

struct Geometry
{
    std::array<double,3> gaps{};
    double speed=1.0;
    double reportedSeconds=0.0;
    int heads=0;
};
Geometry geometry(const Settings&, double quarterSeconds=0.0) noexcept;

struct Telemetry
{
    float tapeSpeed=1.0f, delayMs=0.0f, bpm=0.0f, loopSeconds=0.0f, tapePhase=0.0f;
    float inputPeak=0.0f, outputPeak=0.0f, springPeak=0.0f, crease=0.0f;
    int heads=0, loopStage=0;
    ClockSource clock=ClockSource::free;
};

class Engine
{
public:
    Engine();
    ~Engine();
    Engine(const Engine&)=delete;
    Engine& operator=(const Engine&)=delete;

    void prepare(double sampleRate,const Settings&,std::uint32_t seed=0x7347936bu);
    void settings(const Settings&,double hostBpm,bool hardHostBypass=false) noexcept;
    void event(Event) noexcept;
    void recallTap(double seconds) noexcept;
    float tappedQuarter() const noexcept;
    void process(float* left,float* right,int frames,bool monoInput=false) noexcept;
    Telemetry telemetry() const noexcept;
    std::size_t allocatedBytes() const noexcept;
private:
    struct State;
    std::unique_ptr<State> state;
};
}
