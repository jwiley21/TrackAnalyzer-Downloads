#pragma once

#include <JuceHeader.h>

namespace trackanalyzer::ui
{
namespace Colours
{
inline const auto background = juce::Colour::fromRGB(11, 14, 18);
inline const auto surface = juce::Colour::fromRGB(18, 23, 29);
inline const auto raised = juce::Colour::fromRGB(25, 31, 39);
inline const auto border = juce::Colour::fromRGB(43, 53, 64);
inline const auto text = juce::Colour::fromRGB(232, 238, 244);
inline const auto muted = juce::Colour::fromRGB(135, 148, 160);
inline const auto faint = juce::Colour::fromRGB(80, 94, 106);
inline const auto accent = juce::Colour::fromRGB(53, 208, 177);
inline const auto accentBlue = juce::Colour::fromRGB(78, 157, 244);
inline const auto warning = juce::Colour::fromRGB(242, 177, 72);
inline const auto danger = juce::Colour::fromRGB(237, 94, 102);
}

class TrackAnalyzerLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    TrackAnalyzerLookAndFeel();
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawProgressBar(juce::Graphics&, juce::ProgressBar&, int, int, double, const juce::String&) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
};
}

