#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PitchCorrector.h"

class AfinaProcessor : public juce::AudioProcessor
{
public:
    AfinaProcessor();
    ~AfinaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Afina"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Valores lidos pela interface (gráfico de afinação)
    std::atomic<float> detectedMidi { 0.0f };
    std::atomic<float> appliedMidi  { 0.0f };
    std::atomic<bool>  voiced       { false };
    std::atomic<int>   activeMask   { 0xFFF };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    afina::PitchCorrector corrector;
    std::array<bool, 128> heldNotes {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfinaProcessor)
};
