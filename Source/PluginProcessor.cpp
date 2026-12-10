#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::StringArray keyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

AfinaProcessor::AfinaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout AfinaProcessor::createLayout()
{
    using namespace juce;

    StringArray scaleNames;
    for (auto& s : afina::getScaleTable())
        scaleNames.add (s.name);

    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "tuned", 1 }, "Tuned", true));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "amount", 1 }, "Amount",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "speed", 1 }, "Speed",
                                                        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", keyNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 0));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "midi", 1 }, "Midi", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "midimode", 1 }, "MidiMode",
                                                        StringArray { "Notes", "Root + Scale" }, 0));
    return layout;
}

void AfinaProcessor::prepareToPlay (double sampleRate, int)
{
    corrector.prepare (sampleRate);
    setLatencySamples (corrector.getLatencySamples());
    heldNotes.fill (false);
}

bool AfinaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void AfinaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // --- MIDI: guarda as notas seguradas
    for (const auto metadata : midi)
    {
        const auto m = metadata.getMessage();
        if (m.isNoteOn())
            heldNotes[(size_t) m.getNoteNumber()] = true;
        else if (m.isNoteOff())
            heldNotes[(size_t) m.getNoteNumber()] = false;
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            heldNotes.fill (false);
    }
    midi.clear();

    // --- parâmetros
    const int  key      = (int) *apvts.getRawParameterValue ("key");
    const int  scaleIdx = (int) *apvts.getRawParameterValue ("scale");
    const bool useMidi  = *apvts.getRawParameterValue ("midi") > 0.5f;
    const int  midiMode = (int) *apvts.getRawParameterValue ("midimode");
    const bool tuned    = *apvts.getRawParameterValue ("tuned") > 0.5f;
    const float amount  = *apvts.getRawParameterValue ("amount") / 100.0f;
    const float speed   = *apvts.getRawParameterValue ("speed") / 100.0f;

    const auto& table = afina::getScaleTable();
    const auto& degrees = table[(size_t) juce::jlimit (0, (int) table.size() - 1, scaleIdx)].degrees;

    uint16_t mask = afina::makeMask (key, degrees);

    if (useMidi)
    {
        int lowest = -1;
        uint16_t pcMask = 0;
        for (int n = 0; n < 128; ++n)
        {
            if (heldNotes[(size_t) n])
            {
                if (lowest < 0) lowest = n;
                pcMask = (uint16_t) (pcMask | (1u << (n % 12)));
            }
        }

        if (lowest >= 0)
            mask = (midiMode == 0) ? pcMask : afina::makeMask (lowest % 12, degrees);
    }

    corrector.setParams (amount, speed, tuned, mask);
    corrector.process (buffer.getArrayOfWritePointers(),
                       juce::jmin (2, buffer.getNumChannels()),
                       buffer.getNumSamples());

    detectedMidi.store ((float) corrector.getDetectedMidi());
    appliedMidi.store  ((float) corrector.getAppliedMidi());
    voiced.store (corrector.isVoiced());
    activeMask.store ((int) mask);
}

juce::AudioProcessorEditor* AfinaProcessor::createEditor()
{
    return new AfinaEditor (*this);
}

void AfinaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void AfinaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AfinaProcessor();
}
