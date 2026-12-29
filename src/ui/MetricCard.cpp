#include "MetricCard.h"
#include "LookAndFeel.h"

namespace trackanalyzer::ui
{
void MetricCard::setMetric(const juce::String& titleText, const juce::String& valueText,
                           const juce::String& detailText, juce::Colour highlight)
{
    title = titleText; value = valueText; detail = detailText; accent = highlight; repaint();
}

void MetricCard::setConfidence(float normalized)
{
    confidence = normalized;
    repaint();
}

void MetricCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(Colours::surface); g.fillRoundedRectangle(bounds, 10.0f);
    g.setColour(Colours::border); g.drawRoundedRectangle(bounds, 10.0f, 1.0f);
    g.setColour(accent); g.fillRoundedRectangle(bounds.removeFromLeft(3.0f), 2.0f);
    auto content = getLocalBounds().reduced(14, 10);

    if (confidence >= 0.0f)
    {
        // Quiet confidence meter: informative, never alarming.
        auto meter = content.removeFromBottom(3).toFloat();
        content.removeFromBottom(5);
        g.setColour(Colours::raised);
        g.fillRoundedRectangle(meter, 1.5f);
        g.setColour((confidence < 0.48f ? Colours::warning : accent).withAlpha(0.75f));
        g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * juce::jlimit(0.0f, 1.0f, confidence)), 1.5f);
    }

    g.setColour(Colours::muted); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText(title.toUpperCase(), content.removeFromTop(18), juce::Justification::centredLeft);
    g.setColour(Colours::text); g.setFont(juce::FontOptions(juce::jlimit(21.0f, 31.0f, getHeight() * 0.27f), juce::Font::bold));
    g.drawFittedText(value, content.removeFromTop(38), juce::Justification::centredLeft, 1);
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(11.5f));
    g.drawFittedText(detail, content, juce::Justification::centredLeft, 1);
}
}

