#include "PluginEditor.h"

#include <cmath>

namespace
{
const auto background = juce::Colour::fromRGB (22, 25, 30);
const auto panel = juce::Colour::fromRGB (31, 35, 42);
const auto accent = juce::Colour::fromRGB (105, 190, 166);
const auto primaryText = juce::Colour::fromRGB (235, 239, 242);
const auto secondaryText = juce::Colour::fromRGB (145, 155, 164);
}

SmartAssistPanel::SmartAssistPanel (OptoOneAudioProcessor& p) : processor (p)
{
    startTimerHz (4);
    setOpaque (false);
}

void SmartAssistPanel::timerCallback()
{
    const auto gr = processor.getGainReductionMeterDb();
    const auto inputPeak = processor.getInputPeakDb();
    const auto outputPeak = processor.getOutputPeakDb();
    const auto inputRms = processor.getInputRmsDb();
    const auto outputRms = processor.getOutputRmsDb();
    const auto peakReduction = processor.parameters.getRawParameterValue ("peakReduction")->load();
    const auto gain = processor.parameters.getRawParameterValue ("gain")->load();
    const auto drive = processor.parameters.getRawParameterValue ("drive")->load();
    const auto mix = processor.parameters.getRawParameterValue ("mix")->load();
    const auto stereoLink = processor.parameters.getRawParameterValue ("stereoLink")->load();

    int rule = 0;
    juce::String nextHeadline = "Balanced starting point";
    juce::String nextDetail = "No obvious level issue. Adjust by ear and in context of the mix.";
    auto nextColour = juce::Colour::fromRGB (105, 190, 166);

    if (inputPeak < -55.0f)
    {
        rule = 1; nextHeadline = "Signal is very quiet";
        nextDetail = "Input peak is " + juce::String (inputPeak, 1) + " dBFS. Check gain staging before adding heavy compression.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (outputPeak > -0.3f)
    {
        rule = 2; nextHeadline = "Output is near digital full scale";
        nextDetail = "Output peaks at " + juce::String (outputPeak, 1) + " dBFS. Try lowering Gain by 2–4 points and re-check the loudest section.";
        nextColour = juce::Colour::fromRGB (226, 120, 105);
    }
    else if (gr > 9.0f)
    {
        rule = 3; nextHeadline = "Heavy gain reduction";
        nextDetail = "About " + juce::String (gr, 1) + " dB of reduction. If this is not intentional, ease Peak Reduction by 5–10 points.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (gr < 0.4f && peakReduction > 55.0f && inputPeak > -35.0f)
    {
        rule = 4; nextHeadline = "Compression is barely engaging";
        nextDetail = "Peak Reduction is high but gain reduction is low. Check the source dynamics or try a little more input level.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (drive > 75.0f && gr > 5.0f && mix > 60.0f)
    {
        rule = 5; nextHeadline = "Strong combined processing";
        nextDetail = "High Drive plus substantial compression can sound dense. Try Drive around " + juce::String (juce::jmax (0.0f, drive - 8.0f), 0) + " if you want more transient clarity.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (gain > 70.0f && outputRms > inputRms + 6.0f)
    {
        rule = 6; nextHeadline = "Make-up gain is lifting the average level";
        nextDetail = "Output RMS is " + juce::String (outputRms - inputRms, 1) + " dB above input. Level-match when judging tone and punch.";
        nextColour = juce::Colour::fromRGB (105, 160, 205);
    }
    else if (stereoLink < 35.0f)
    {
        rule = 7; nextHeadline = "Low stereo linking";
        nextDetail = "Independent channel action can move the stereo image on uneven material. Raise Stereo Link if stability matters.";
        nextColour = juce::Colour::fromRGB (105, 160, 205);
    }

    if (rule == candidateRule)
        ++stableTicks;
    else
    {
        candidateRule = rule;
        stableTicks = 0;
    }

    // Require persistence to avoid flickering advice during short transients.
    if (stableTicks >= 2 && (headline != nextHeadline || detail != nextDetail))
    {
        headline = nextHeadline;
        detail = nextDetail;
        statusColour = nextColour;
        repaint();
    }
}

void SmartAssistPanel::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour::fromRGB (31, 35, 42));
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (statusColour.isTransparent() ? juce::Colour::fromRGB (105, 190, 166) : statusColour);
    g.fillRoundedRectangle (8.0f, 10.0f, 3.0f, juce::jmax (1.0f, bounds.getHeight() - 20.0f), 1.5f);
    g.setColour (juce::Colour::fromRGB (145, 155, 164));
    g.setFont (juce::Font (9.0f, juce::Font::bold));
    g.drawText ("SMART MIX ASSIST", 20, 8, getWidth() - 32, 14, juce::Justification::left);
    g.setColour (juce::Colour::fromRGB (235, 239, 242));
    g.setFont (juce::Font (13.0f, juce::Font::bold));
    g.drawText (headline, 20, 25, getWidth() - 32, 20, juce::Justification::left, true);
    g.setColour (juce::Colour::fromRGB (185, 193, 200));
    g.setFont (juce::Font (11.0f));
    g.drawFittedText (detail, 20, 47, getWidth() - 32, getHeight() - 53, juce::Justification::topLeft, 3);
}

GainReductionMeter::GainReductionMeter (OptoOneAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (bounds, 14.0f);

    const auto centreX = bounds.getCentreX();
    const auto centreY = bounds.getBottom() - 24.0f;
    const auto radius = juce::jmin (bounds.getWidth() * 0.39f, bounds.getHeight() * 0.77f);
    const auto startAngle = juce::MathConstants<float>::pi * 1.15f;
    const auto endAngle = juce::MathConstants<float>::pi * 1.85f;
    juce::Path arc;
    arc.addCentredArc (centreX, centreY, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour::fromRGB (75, 83, 91));
    g.strokePath (arc, juce::PathStrokeType (3.0f));

    constexpr float marks[] { 0.0f, 3.0f, 6.0f, 10.0f, 15.0f, 20.0f };
    for (const auto db : marks)
    {
        const auto fraction = db / 20.0f;
        const auto angle = startAngle + (endAngle - startAngle) * fraction;
        const auto inner = radius - 13.0f;
        const auto outer = radius - 2.0f;
        const auto x1 = centreX + std::cos (angle) * inner;
        const auto y1 = centreY + std::sin (angle) * inner;
        const auto x2 = centreX + std::cos (angle) * outer;
        const auto y2 = centreY + std::sin (angle) * outer;
        g.setColour (secondaryText);
        g.drawLine (x1, y1, x2, y2, 1.5f);
        const auto labelRadius = radius - 31.0f;
        const auto lx = centreX + std::cos (angle) * labelRadius - 15.0f;
        const auto ly = centreY + std::sin (angle) * labelRadius - 9.0f;
        g.setFont (11.0f);
        g.drawText (juce::String (static_cast<int> (db)),
                    juce::Rectangle<int> (juce::roundToInt (lx), juce::roundToInt (ly), 30, 18), juce::Justification::centred);
    }

    const auto grDb = juce::jlimit (0.0f, 20.0f, processor.getGainReductionMeterDb());
    const auto needleAngle = startAngle + (endAngle - startAngle) * (grDb / 20.0f);
    const auto needleLength = radius - 19.0f;
    const auto needleX = centreX + std::cos (needleAngle) * needleLength;
    const auto needleY = centreY + std::sin (needleAngle) * needleLength;
    g.setColour (accent);
    g.drawLine (centreX, centreY, needleX, needleY, 2.5f);
    g.fillEllipse (centreX - 6.0f, centreY - 6.0f, 12.0f, 12.0f);

    g.setColour (primaryText);
    g.setFont (juce::Font (17.0f, juce::Font::bold));
    g.drawText (juce::String (grDb, 1) + " dB",
                juce::Rectangle<int> (juce::roundToInt (centreX - 55.0f), juce::roundToInt (centreY - 48.0f), 110, 24),
                juce::Justification::centred);
    g.setColour (secondaryText);
    g.setFont (10.0f);
    g.drawText ("GAIN REDUCTION", 12, 12, getWidth() - 24, 16, juce::Justification::centred);
}

OptoOneAudioProcessorEditor::OptoOneAudioProcessorEditor (OptoOneAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), meter (p), smartAssist (p)
{
    setSize (760, 580);
    setResizable (true, true);
    setResizeLimits (650, 580, 1100, 760);

    title.setText ("OPTO ONE", juce::dontSendNotification);
    title.setFont (juce::Font (24.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, primaryText);
    addAndMakeVisible (title);

    subtitle.setText ("OPTICAL LEVELING AMPLIFIER  /  STEREO ENGINE", juce::dontSendNotification);
    subtitle.setFont (juce::Font (10.0f));
    subtitle.setColour (juce::Label::textColourId, secondaryText);
    addAndMakeVisible (subtitle);
    addAndMakeVisible (meter);
    addAndMakeVisible (smartAssist);

    configureKnob (peakReduction, peakLabel, "PEAK REDUCTION");
    configureKnob (gain, gainLabel, "GAIN");
    configureKnob (mix, mixLabel, "MIX");
    configureKnob (drive, driveLabel, "ANALOG DRIVE");
    configureKnob (stereoLink, linkLabel, "STEREO LINK");

    oversampling.addItem ("2x", 1);
    oversampling.addItem ("4x", 2);
    oversampling.setColour (juce::ComboBox::backgroundColourId, panel);
    oversampling.setColour (juce::ComboBox::textColourId, primaryText);
    addAndMakeVisible (oversampling);
    oversamplingLabel.setText ("OVERSAMPLING", juce::dontSendNotification);
    oversamplingLabel.setColour (juce::Label::textColourId, secondaryText);
    oversamplingLabel.setFont (juce::Font (10.0f, juce::Font::bold));
    addAndMakeVisible (oversamplingLabel);

    mode.addItem ("Compress", 1);
    mode.addItem ("Limit", 2);
    mode.setColour (juce::ComboBox::backgroundColourId, panel);
    mode.setColour (juce::ComboBox::textColourId, primaryText);
    addAndMakeVisible (mode);
    modeLabel.setText ("MODE", juce::dontSendNotification);
    modeLabel.setColour (juce::Label::textColourId, secondaryText);
    modeLabel.setFont (juce::Font (10.0f, juce::Font::bold));
    addAndMakeVisible (modeLabel);

    peakAttachment = std::make_unique<SliderAttachment> (processor.parameters, "peakReduction", peakReduction);
    gainAttachment = std::make_unique<SliderAttachment> (processor.parameters, "gain", gain);
    mixAttachment = std::make_unique<SliderAttachment> (processor.parameters, "mix", mix);
    driveAttachment = std::make_unique<SliderAttachment> (processor.parameters, "drive", drive);
    linkAttachment = std::make_unique<SliderAttachment> (processor.parameters, "stereoLink", stereoLink);
    modeAttachment = std::make_unique<ComboAttachment> (processor.parameters, "mode", mode);
    oversamplingAttachment = std::make_unique<ComboAttachment> (processor.parameters, "oversampling", oversampling);
}

void OptoOneAudioProcessorEditor::configureKnob (juce::Slider& slider, juce::Label& label, const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 20);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour::fromRGB (75, 83, 91));
    slider.setColour (juce::Slider::textBoxTextColourId, primaryText);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, panel);
    addAndMakeVisible (slider);
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::Font (10.0f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, secondaryText);
    addAndMakeVisible (label);
}

void OptoOneAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.fillRoundedRectangle (18.0f, 66.0f, 54.0f, 3.0f, 1.5f);
}

void OptoOneAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    title.setBounds (area.removeFromTop (34));
    subtitle.setBounds (area.removeFromTop (20));
    area.removeFromTop (8);
    meter.setBounds (area.removeFromTop (190));
    area.removeFromTop (10);
    smartAssist.setBounds (area.removeFromTop (76));
    area.removeFromTop (8);

    auto controls = area.removeFromTop (170);
    const auto columnWidth = controls.getWidth() / 5;
    juce::Component* sliders[] { &peakReduction, &gain, &mix, &drive, &stereoLink };
    juce::Component* labels[] { &peakLabel, &gainLabel, &mixLabel, &driveLabel, &linkLabel };
    for (int i = 0; i < 5; ++i)
    {
        auto column = controls.removeFromLeft (i == 4 ? controls.getWidth() : columnWidth).reduced (5, 0);
        labels[i]->setBounds (column.removeFromTop (22));
        sliders[i]->setBounds (column);
    }

    modeLabel.setBounds (area.removeFromLeft (48).withHeight (28));
    mode.setBounds (area.removeFromLeft (130).withHeight (30));
    area.removeFromLeft (16);
    oversamplingLabel.setBounds (area.removeFromLeft (100).withHeight (28));
    oversampling.setBounds (area.removeFromLeft (90).withHeight (30));
}
