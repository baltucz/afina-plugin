#include "PluginEditor.h"

//==============================================================================
//  PitchGraph
//==============================================================================
PitchGraph::PitchGraph (AfinaProcessor& p) : processor (p)
{
    detHistory.fill (std::numeric_limits<float>::quiet_NaN());
    corHistory.fill (std::numeric_limits<float>::quiet_NaN());
    startTimerHz (30);
}

void PitchGraph::timerCallback()
{
    if (processor.voiced.load())
    {
        const float d = processor.detectedMidi.load();
        const float a = processor.appliedMidi.load();
        detHistory[(size_t) writePos] = d;
        corHistory[(size_t) writePos] = a;
        center += 0.05f * (d - center);
        if (std::abs (d - center) > 12.0f) center = d;
    }
    else
    {
        detHistory[(size_t) writePos] = std::numeric_limits<float>::quiet_NaN();
        corHistory[(size_t) writePos] = std::numeric_limits<float>::quiet_NaN();
    }

    writePos = (writePos + 1) % numPoints;
    repaint();
}

void PitchGraph::paint (juce::Graphics& g)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    auto bounds = getLocalBounds().toFloat();
    g.setColour (AfinaColours::graphBg);
    g.fillRoundedRectangle (bounds, 6.0f);

    const float range = 14.0f; // semitons visíveis acima e abaixo do centro
    const float lo = center - range, hi = center + range;
    auto yOf = [&] (float midi) { return juce::jmap (midi, lo, hi, bounds.getBottom(), bounds.getY()); };

    const int mask = processor.activeMask.load();
    g.setFont (11.0f);

    for (int n = (int) std::floor (lo); n <= (int) std::ceil (hi); ++n)
    {
        const int pc = ((n % 12) + 12) % 12;
        const bool allowed = (mask >> pc) & 1;
        const float y = yOf ((float) n);
        g.setColour (allowed ? AfinaColours::gridAllowed : AfinaColours::gridLine);
        g.drawHorizontalLine ((int) y, bounds.getX() + 28.0f, bounds.getRight());
        if (allowed)
        {
            g.setColour (AfinaColours::text.withAlpha (0.7f));
            g.drawText (juce::String (names[pc]) + juce::String ((n / 12) - 1),
                        juce::Rectangle<float> (bounds.getX() + 2.0f, y - 7.0f, 40.0f, 14.0f),
                        juce::Justification::left);
        }
    }

    auto drawLine = [&] (const std::array<float, numPoints>& h, juce::Colour c, float thickness)
    {
        juce::Path path;
        bool open = false;
        const float left = bounds.getX() + 44.0f, width = bounds.getWidth() - 50.0f;
        for (int i = 0; i < numPoints; ++i)
        {
            const float v = h[(size_t) ((writePos + i) % numPoints)];
            const float x = left + width * (float) i / (float) (numPoints - 1);
            if (std::isnan (v)) { open = false; continue; }
            const float y = juce::jlimit (bounds.getY(), bounds.getBottom(), yOf (v));
            if (! open) { path.startNewSubPath (x, y); open = true; }
            else          path.lineTo (x, y);
        }
        g.setColour (c);
        g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved));
    };

    drawLine (detHistory, AfinaColours::detected, 1.5f);
    drawLine (corHistory, AfinaColours::corrected, 2.5f);
}

//==============================================================================
//  Editor
//==============================================================================
AfinaEditor::AfinaEditor (AfinaProcessor& p)
    : AudioProcessorEditor (&p), processor (p), graph (p)
{
    addAndMakeVisible (graph);

    setupSlider (amountSlider, amountLabel, "Amount");
    setupSlider (speedSlider,  speedLabel,  "Speed");

    juce::StringArray keys { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    juce::StringArray scales;
    for (auto& s : afina::getScaleTable()) scales.add (s.name);

    setupCombo (keyBox,      keyLabel,      "Key",      keys);
    setupCombo (scaleBox,    scaleLabel,    "Scale",    scales);
    setupCombo (midiModeBox, midiModeLabel, "MidiMode", { "Notes", "Root + Scale" });

    for (auto* b : { &tunedButton, &midiButton })
    {
        b->setColour (juce::ToggleButton::textColourId, AfinaColours::text);
        b->setColour (juce::ToggleButton::tickColourId, AfinaColours::accent);
        addAndMakeVisible (*b);
    }

    auto& v = processor.apvts;
    amountAtt   = std::make_unique<SliderAtt> (v, "amount", amountSlider);
    speedAtt    = std::make_unique<SliderAtt> (v, "speed", speedSlider);
    keyAtt      = std::make_unique<ComboAtt>  (v, "key", keyBox);
    scaleAtt    = std::make_unique<ComboAtt>  (v, "scale", scaleBox);
    midiModeAtt = std::make_unique<ComboAtt>  (v, "midimode", midiModeBox);
    tunedAtt    = std::make_unique<ButtonAtt> (v, "tuned", tunedButton);
    midiAtt     = std::make_unique<ButtonAtt> (v, "midi", midiButton);

    setSize (640, 400);
}

void AfinaEditor::setupSlider (juce::Slider& s, juce::Label& l, const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    s.setTextValueSuffix (" %");
    s.setColour (juce::Slider::rotarySliderFillColourId, AfinaColours::accent);
    s.setColour (juce::Slider::textBoxTextColourId, AfinaColours::text);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, AfinaColours::text);
    addAndMakeVisible (l);
}

void AfinaEditor::setupCombo (juce::ComboBox& c, juce::Label& l, const juce::String& text, const juce::StringArray& items)
{
    c.addItemList (items, 1);
    addAndMakeVisible (c);

    l.setText (text, juce::dontSendNotification);
    l.setColour (juce::Label::textColourId, AfinaColours::text);
    addAndMakeVisible (l);
}

void AfinaEditor::paint (juce::Graphics& g)
{
    g.fillAll (AfinaColours::background);
}

void AfinaEditor::resized()
{
    auto area = getLocalBounds().reduced (14);
    graph.setBounds (area.removeFromTop (210));
    area.removeFromTop (12);

    // Colunas: dois knobs à esquerda, controles à direita
    auto knobs = area.removeFromLeft (230);
    auto k1 = knobs.removeFromLeft (115);
    amountLabel.setBounds (k1.removeFromTop (18));
    amountSlider.setBounds (k1);
    speedLabel.setBounds (knobs.removeFromTop (18));
    speedSlider.setBounds (knobs);

    area.removeFromLeft (14);
    const int rowH = 26;
    auto row = [&] (juce::Label& l, juce::Component& c)
    {
        auto r = area.removeFromTop (rowH);
        l.setBounds (r.removeFromLeft (80));
        c.setBounds (r);
        area.removeFromTop (6);
    };
    row (keyLabel, keyBox);
    row (scaleLabel, scaleBox);
    row (midiModeLabel, midiModeBox);

    auto toggles = area.removeFromTop (rowH);
    tunedButton.setBounds (toggles.removeFromLeft (110));
    midiButton.setBounds (toggles.removeFromLeft (110));
}
