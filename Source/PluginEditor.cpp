#include "PluginEditor.h"

#include <cmath>

namespace
{
const auto background = juce::Colour::fromRGB (22, 25, 30);
const auto panel = juce::Colour::fromRGB (31, 35, 42);
const auto accent = juce::Colour::fromRGB (235, 153, 55);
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
    juce::String nextHeadline = "Ustawienie wyważone";
    juce::String nextDetail = "Nie wykryto oczywistego problemu z poziomem. Oceniaj ustawienia w kontekście całego miksu.";
    auto nextColour = juce::Colour::fromRGB (105, 190, 166);

    if (inputPeak < -55.0f)
    {
        rule = 1; nextHeadline = "Sygnał wejściowy jest bardzo cichy";
        nextDetail = "Szczyt wejściowy: " + juce::String (inputPeak, 1) + " dBFS. Sprawdź poziom wejściowy przed mocniejszą kompresją.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (outputPeak > -0.3f)
    {
        rule = 2; nextHeadline = "Wyjście zbliża się do pełnej skali";
        nextDetail = "Szczyt wyjściowy: " + juce::String (outputPeak, 1) + " dBFS. Zmniejsz Gain o 2–4 punkty i sprawdź najgłośniejszy fragment.";
        nextColour = juce::Colour::fromRGB (226, 120, 105);
    }
    else if (gr > 9.0f)
    {
        rule = 3; nextHeadline = "Duża redukcja wzmocnienia";
        nextDetail = "Redukcja wynosi około " + juce::String (gr, 1) + " dB. Jeśli nie jest zamierzona, zmniejsz Peak Reduction o 5–10 punktów.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (gr < 0.4f && peakReduction > 55.0f && inputPeak > -35.0f)
    {
        rule = 4; nextHeadline = "Kompresor działa bardzo delikatnie";
        nextDetail = "Peak Reduction jest wysoko, ale redukcja pozostaje mała. Sprawdź dynamikę źródła i poziom wejściowy.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (drive > 75.0f && gr > 5.0f && mix > 60.0f)
    {
        rule = 5; nextHeadline = "Mocne połączenie kompresji i nasycenia";
        nextDetail = "Duży Drive i mocna kompresja mogą zagęścić brzmienie. Spróbuj Drive około " + juce::String (juce::jmax (0.0f, drive - 8.0f), 0) + ", aby zachować transjenty.";
        nextColour = juce::Colour::fromRGB (224, 180, 95);
    }
    else if (gain > 70.0f && outputRms > inputRms + 6.0f)
    {
        rule = 6; nextHeadline = "Gain podnosi średni poziom sygnału";
        nextDetail = "RMS wyjścia jest wyższy o " + juce::String (outputRms - inputRms, 1) + " dB. Wyrównaj głośność podczas porównywania brzmienia.";
        nextColour = juce::Colour::fromRGB (105, 160, 205);
    }
    else if (stereoLink < 35.0f)
    {
        rule = 7; nextHeadline = "Niskie powiązanie kanałów stereo";
        nextDetail = "Niezależna praca kanałów może przesuwać obraz stereo. Zwiększ Stereo Link, jeśli zależy Ci na stabilności.";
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
    g.drawText ("PODPOWIEDZI OPTO ONE", 20, 8, getWidth() - 32, 14, juce::Justification::left);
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
    g.drawText ("REDUKCJA WZMOCNIENIA", 12, 12, getWidth() - 24, 16, juce::Justification::centred);
}

OptoOneAudioProcessorEditor::OptoOneAudioProcessorEditor (OptoOneAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), meter (p), smartAssist (p), analysisPanel (p)
{
    setSize (920, 700);
    setResizable (true, true);
    setResizeLimits (760, 650, 1200, 900);

    title.setText ("OPTO ONE", juce::dontSendNotification);
    title.setFont (juce::Font (24.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, primaryText);
    addAndMakeVisible (title);

    subtitle.setText ("OPTICAL LEVELING AMPLIFIER  /  STEREO ENGINE", juce::dontSendNotification);
    subtitle.setFont (juce::Font (10.0f));
    subtitle.setColour (juce::Label::textColourId, secondaryText);
    addAndMakeVisible (subtitle);
    addAndMakeVisible (meter);
    addAndMakeVisible (smartAssist);\n    addAndMakeVisible (analysisPanel);\n\n    presetBox.addItem ("Własne ustawienia", 1);\n    presetBox.addItem ("Wokal – naturalny", 2);\n    presetBox.addItem ("Bas – stabilny", 3);\n    presetBox.addItem ("Mix Bus – klej", 4);\n    presetBox.setSelectedId (1, juce::dontSendNotification);\n    presetBox.setColour (juce::ComboBox::backgroundColourId, panel);\n    presetBox.setColour (juce::ComboBox::textColourId, primaryText);\n    presetBox.onChange = [this] { applyPreset (presetBox.getSelectedId()); };\n    addAndMakeVisible (presetBox);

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
    auto area = getLocalBounds().reduced (18);
    auto header = area.removeFromTop (36);
    title.setBounds (header.removeFromLeft (210));
    presetBox.setBounds (header.removeFromRight (270).reduced (0, 2));
    subtitle.setBounds (area.removeFromTop (20));
    area.removeFromTop (6);

    meter.setBounds (area.removeFromTop (155));
    area.removeFromTop (8);

    auto controls = area.removeFromTop (145);
    const auto columnWidth = controls.getWidth() / 5;
    juce::Component* sliders[] { &peakReduction, &gain, &mix, &drive, &stereoLink };
    juce::Component* labels[] { &peakLabel, &gainLabel, &mixLabel, &driveLabel, &linkLabel };
    for (int i = 0; i < 5; ++i)
    {
        auto column = controls.removeFromLeft (i == 4 ? controls.getWidth() : columnWidth).reduced (5, 0);
        labels[i]->setBounds (column.removeFromTop (20));
        sliders[i]->setBounds (column);
    }
    area.removeFromTop (6);

    auto utility = area.removeFromTop (30);
    modeLabel.setBounds (utility.removeFromLeft (48));
    mode.setBounds (utility.removeFromLeft (125));
    utility.removeFromLeft (16);
    oversamplingLabel.setBounds (utility.removeFromLeft (100));
    oversampling.setBounds (utility.removeFromLeft (90));
    area.removeFromTop (7);

    const auto assistHeight = 62;
    const auto analysisHeight = juce::jmax (175, area.getHeight() - assistHeight - 7);
    analysisPanel.setBounds (area.removeFromTop (analysisHeight));
    area.removeFromTop (7);
    smartAssist.setBounds (area.removeFromTop (assistHeight));
}

void OptoOneAudioProcessorEditor::applyPreset (int presetId)
{
    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* parameter = processor.parameters.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    if (presetId == 2) { set ("peakReduction", 38.0f); set ("gain", 51.0f); set ("drive", 12.0f); set ("mix", 100.0f); set ("stereoLink", 100.0f); }
    else if (presetId == 3) { set ("peakReduction", 45.0f); set ("gain", 52.0f); set ("drive", 16.0f); set ("mix", 100.0f); set ("stereoLink", 100.0f); }
    else if (presetId == 4) { set ("peakReduction", 30.0f); set ("gain", 50.0f); set ("drive", 18.0f); set ("mix", 80.0f); set ("stereoLink", 100.0f); }
}

RecordingAnalysisPanel::RecordingAnalysisPanel (OptoOneAudioProcessor& p) : processor (p)
{
    titleLabel.setText ("ANALIZA NAGRANIA", juce::dontSendNotification);
    titleLabel.setColour (juce::Label::textColourId, primaryText);
    titleLabel.setFont (juce::Font (14.0f, juce::Font::bold));
    addAndMakeVisible (titleLabel);

    metricsLabel.setColour (juce::Label::textColourId, secondaryText);
    metricsLabel.setFont (juce::Font (11.0f));
    metricsLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (metricsLabel);

    recommendationLabel.setColour (juce::Label::textColourId, primaryText);
    recommendationLabel.setFont (juce::Font (12.0f));
    recommendationLabel.setJustificationType (juce::Justification::topLeft);
    recommendationLabel.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (recommendationLabel);

    hintLabel.setText ("Analiza obejmuje sygnał przepuszczony przez wtyczkę podczas odtwarzania.", juce::dontSendNotification);
    hintLabel.setColour (juce::Label::textColourId, secondaryText);
    hintLabel.setFont (juce::Font (10.0f));
    addAndMakeVisible (hintLabel);

    analyseButton.setColour (juce::TextButton::buttonColourId, accent);
    analyseButton.setColour (juce::TextButton::textColourOffId, background);
    analyseButton.onClick = [this]
    {
        if (processor.getRecordingAnalysis().active)
            processor.stopRecordingAnalysis();
        else
            processor.startRecordingAnalysis();
    };
    addAndMakeVisible (analyseButton);

    applyButton.setColour (juce::TextButton::buttonColourId, juce::Colour::fromRGB (67, 76, 82));
    applyButton.setColour (juce::TextButton::textColourOffId, primaryText);
    applyButton.onClick = [this] { applyRecommendations(); };
    applyButton.setEnabled (false);
    addAndMakeVisible (applyButton);

    previewButton.setColour (juce::TextButton::buttonColourId, juce::Colour::fromRGB (45, 51, 57));
    previewButton.setColour (juce::TextButton::textColourOffId, primaryText);
    previewButton.onClick = [this] { togglePreview(); };
    previewButton.setEnabled (false);
    addAndMakeVisible (previewButton);
    startTimerHz (4);
}

void RecordingAnalysisPanel::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto top = area.removeFromTop (26);
    titleLabel.setBounds (top.removeFromLeft (220));
    analyseButton.setBounds (top.removeFromRight (150).reduced (0, 1));
    area.removeFromTop (6);
    metricsLabel.setBounds (area.removeFromTop (42));
    area.removeFromTop (4);
    recommendationLabel.setBounds (area.removeFromTop (juce::jmax (48, area.getHeight() - 34)));
    hintLabel.setBounds (area.removeFromBottom (18));
    auto actions = area.removeFromBottom (28);
    applyButton.setBounds (actions.removeFromLeft (190));
    actions.removeFromLeft (8);
    previewButton.setBounds (actions.removeFromLeft (145));
}

void RecordingAnalysisPanel::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);
    g.setColour (accent.withAlpha (0.75f));
    g.fillRoundedRectangle (8.0f, 10.0f, 3.0f, getHeight() - 20.0f, 1.5f);
}

void RecordingAnalysisPanel::timerCallback()
{
    const auto s = processor.getRecordingAnalysis();
    analyseButton.setButtonText (s.active ? "Zakończ analizę" : (s.hasData ? "Analizuj ponownie" : "Rozpocznij analizę"));
    if (! s.hasData)
    {
        metricsText = s.active ? "Oczekiwanie na sygnał audio…" : "Brak zebranych danych. Uruchom odtwarzanie i rozpocznij analizę.";
        recommendationText = "Po zebraniu materiału pojawią się propozycje Peak Reduction, Gain, Drive i Stereo Link.";
        recommendationsReady = false;
    }
    else
    {
        metricsText = "Czas: " + juce::String (s.durationSeconds, 1) + " s    Peak: " + juce::String (s.peakDb, 1)
            + " dBFS    RMS: " + juce::String (s.rmsDb, 1) + " dBFS    Crest: " + juce::String (s.crestDb, 1)
            + " dB    Korelacja L/R: " + juce::String (s.stereoCorrelation, 2);

        suggestedPeak = juce::jlimit (25.0f, 55.0f, 34.0f + (s.crestDb - 10.0f) * 1.35f);
        suggestedGain = juce::jlimit (42.0f, 58.0f, 50.0f + (-20.0f - s.rmsDb) * 0.45f);
        suggestedDrive = s.crestDb < 8.0f ? 10.0f : (s.crestDb > 14.0f ? 14.0f : 18.0f);
        suggestedLink = s.stereoCorrelation < 0.25f ? 100.0f : 90.0f;

        recommendationText = "Propozycja startowa: Peak Reduction " + juce::String (suggestedPeak, 0)
            + " / Gain " + juce::String (suggestedGain, 0) + " / Drive " + juce::String (suggestedDrive, 0)
            + " / Stereo Link " + juce::String (suggestedLink, 0) + ". "
            + (s.crestDb > 14.0f ? "Materiał ma duże transjenty — zacznij od umiarkowanej kompresji, aby zachować atak."
                                 : "Dynamika materiału pozwala rozpocząć od łagodnego, kontrolowanego wyrównania.");
        recommendationsReady = ! s.active && s.durationSeconds >= 1.0f;
    }
    metricsLabel.setText (metricsText, juce::dontSendNotification);
    recommendationLabel.setText (recommendationText, juce::dontSendNotification);
    applyButton.setEnabled (recommendationsReady);
    previewButton.setEnabled (recommendationsReady);
    previewButton.setButtonText (previewing ? "Przywróć A" : "Podgląd A/B");
}

void RecordingAnalysisPanel::setParameters (float peak, float gain, float drive, float link)
{
    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* parameter = processor.parameters.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };
    set ("peakReduction", peak);
    set ("gain", gain);
    set ("drive", drive);
    set ("stereoLink", link);
}

void RecordingAnalysisPanel::togglePreview()
{
    if (! recommendationsReady)
        return;

    if (! previewing)
    {
        savedPeak = processor.parameters.getRawParameterValue ("peakReduction")->load();
        savedGain = processor.parameters.getRawParameterValue ("gain")->load();
        savedDrive = processor.parameters.getRawParameterValue ("drive")->load();
        savedLink = processor.parameters.getRawParameterValue ("stereoLink")->load();
        setParameters (suggestedPeak, suggestedGain, suggestedDrive, suggestedLink);
        previewing = true;
    }
    else
    {
        setParameters (savedPeak, savedGain, savedDrive, savedLink);
        previewing = false;
    }
    previewButton.setButtonText (previewing ? "Przywróć A" : "Podgląd A/B");
}

void RecordingAnalysisPanel::applyRecommendations()
{
    if (! recommendationsReady)
        return;
    if (! previewing)
        setParameters (suggestedPeak, suggestedGain, suggestedDrive, suggestedLink);
    previewing = false;
    previewButton.setButtonText ("Podgląd A/B");
}
