// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "TapeEngine.hpp"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <mutex>
#include <optional>

class MagneticProcessor final : public juce::AudioProcessor,private juce::Timer
{
public:
    MagneticProcessor();
    ~MagneticProcessor() override;

    const juce::String getName() const override { return "Magnetic Echo 3"; }
    void prepareToPlay(double sampleRate,int maxBlock) override;
    void releaseResources() override {}
    void reset() override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int,const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    bool restore(const void*,int);
    void recall(int program);
    void edit(magnetic::Index,float);
    void fire(magnetic::Index);
    magnetic::Settings snapshot() const noexcept;
    magnetic::Telemetry readMeters() const noexcept;
    juce::AudioProcessorValueTreeState parameters;

private:
    struct Stored { magnetic::Settings values; int program=0; float tapQuarter=0.0f; };
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void process(juce::AudioBuffer<float>&,juce::MidiBuffer&,bool forcedBypass) noexcept;
    void midiEvent(juce::MidiMessageMetadata) noexcept;
    void timerCallback() override;
    void publish(const Stored&);
    void commands(const magnetic::Settings&) noexcept;
    magnetic::Settings readParameters() const noexcept;
    void publishMeters(const magnetic::Telemetry&) noexcept;

    magnetic::Engine engine;
    std::array<std::atomic<float>*,magnetic::Count> raw{};
    std::array<juce::RangedAudioParameter*,magnetic::Count> controls{};
    std::array<std::atomic<float>,9> floats{};
    std::array<std::atomic<int>,3> integers{};
    magnetic::Settings audioSettings=magnetic::defaults();
    std::array<int,3> releaseTimer{};
    std::array<bool,3> wasOn{};
    std::atomic<std::uint32_t> buttons{0};
    std::atomic<int> pendingProgram{-1}, currentProgram{0};
    std::atomic<float> pendingTap{-1.0f}, savedTap{0.0f};
    std::atomic<std::uint64_t> writerEpoch{0};
    std::recursive_mutex writeMutex;
    std::optional<Stored> publishing;
    double sessionRate=48000.0;
};
