// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "PluginProcessor.hpp"

class MagneticEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MagneticEditor(MagneticProcessor&);
    ~MagneticEditor() override;
    void resized() override;
private:
    class Deck;
    std::unique_ptr<Deck> deck;
    void showMechanics(bool);
};
