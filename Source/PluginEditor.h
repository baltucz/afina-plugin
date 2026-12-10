#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

//==============================================================================
// Cores da interface - mude aqui para trocar o visual
namespace AfinaColours
{
    const juce::Colour background  { 0xff1b1d22 };
    const juce::Colour graphBg     { 0xff111317 };
    const juce::Colour gridLine    { 0xff2c3038 };
    const juce::Colour gridAllowed { 0xff4a5260 };
    const juce::Colour detected    { 0xff7d8794 };
    const juce::Colour corrected   { 0xfff2b33d };
    const juce::Colour text        { 0xffe6e8ec };
    const juce::Colour accent      { 0xfff2b33d };
}

//==============================================================================
// Gráfico de afinação: cinza = altura cantada, amarelo = altura corrigida
class PitchGraph : public juce::Component, private juce::Timer
{
public:
    explicit PitchGraph (AfinaProcessor& p);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    AfinaProcessor& processor;
    static constexpr int numPoints = 240;
    std::array<float, numPoints> detHistory, corHistory; // NaN = sem voz
    int writePos = 0;
    float center = 60.0f;
};

//==============================================================================
class AfinaEditor : public juce::AudioProcessorEditor
{
public:
    explicit AfinaEditor (AfinaProcessor&);
    ~AfinaEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    AfinaProcessor& processor;
    PitchGraph graph;

    juce::Slider amountSlider, speedSlider;
    juce::ComboBox keyBox, scaleBox, midiModeBox;
    juce::ToggleButton tunedButton { "Tuned" }, midiButton { "Midi" };
    juce::Label amountLabel, speedLabel, keyLabel, scaleLabel, midiModeLabel;

    std::unique_ptr<SliderAtt> amountAtt, speedAtt;
    std::unique_ptr<ComboAtt>  keyAtt, scaleAtt, midiModeAtt;
    std::unique_ptr<ButtonAtt> tunedAtt, midiAtt;

    void setupSlider (juce::Slider&, juce::Label&, const juce::String& text);
    void setupCombo (juce::ComboBox&, juce::Label&, const juce::String& text, const juce::StringArray& items);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AfinaEditor)
};
