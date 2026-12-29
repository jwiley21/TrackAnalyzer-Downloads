#include "LookAndFeel.h"

namespace trackanalyzer::ui
{
TrackAnalyzerLookAndFeel::TrackAnalyzerLookAndFeel()
{
    setColour(juce::TextButton::textColourOffId, Colours::text);
    setColour(juce::TextButton::textColourOnId, Colours::background);
    setColour(juce::TextEditor::backgroundColourId, Colours::raised);
    setColour(juce::TextEditor::textColourId, Colours::text);
    setColour(juce::TextEditor::outlineColourId, Colours::border);
    setColour(juce::TextEditor::focusedOutlineColourId, Colours::accent);
    setColour(juce::TextEditor::highlightColourId, Colours::accent.withAlpha(0.35f));
    setColour(juce::ComboBox::backgroundColourId, Colours::raised);
    setColour(juce::ComboBox::textColourId, Colours::text);
    setColour(juce::ComboBox::outlineColourId, Colours::border);
    setColour(juce::PopupMenu::backgroundColourId, Colours::raised);
    setColour(juce::PopupMenu::textColourId, Colours::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Colours::accent.withAlpha(0.22f));
}

void TrackAnalyzerLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                                     const juce::Colour&, bool hover, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const auto primary = button.getClickingTogglesState() && button.getToggleState();
    auto colour = primary ? Colours::accent : Colours::raised;
    if (button.getProperties().contains("primary")) colour = Colours::accent;
    if (hover) colour = colour.brighter(0.08f);
    if (down) colour = colour.darker(0.10f);
    if (!button.isEnabled()) colour = Colours::raised.withAlpha(0.55f);
    g.setColour(colour);
    g.fillRoundedRectangle(bounds, 7.0f);
    if (!primary && !button.getProperties().contains("primary"))
    {
        g.setColour(hover ? Colours::accent.withAlpha(0.55f) : Colours::border);
        g.drawRoundedRectangle(bounds, 7.0f, 1.0f);
    }
}

void TrackAnalyzerLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const auto primary = button.getProperties().contains("primary") || (button.getClickingTogglesState() && button.getToggleState());
    g.setColour(primary ? Colours::background : Colours::text.withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.45f));
    g.setFont(getTextButtonFont(button, button.getHeight()));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(8, 2), juce::Justification::centred, 1);
}

void TrackAnalyzerLookAndFeel::drawProgressBar(juce::Graphics& g, juce::ProgressBar&, int width, int height,
                                               double value, const juce::String& text)
{
    auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(Colours::raised); g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(Colours::accent); g.fillRoundedRectangle(bounds.withWidth(bounds.getWidth() * static_cast<float>(juce::jlimit(0.0, 1.0, value))), 4.0f);
    if (text.isNotEmpty())
    {
        g.setColour(Colours::text); g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(text, bounds.toNearestInt(), juce::Justification::centred);
    }
}

void TrackAnalyzerLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool,
                                            int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float>(0, 0, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(Colours::raised); g.fillRoundedRectangle(bounds, 6.0f);
    g.setColour(box.hasKeyboardFocus(true) ? Colours::accent : Colours::border); g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    juce::Path arrow;
    const auto x = static_cast<float>(width - 16), y = static_cast<float>(height) * 0.5f;
    arrow.startNewSubPath(x - 4.0f, y - 2.0f); arrow.lineTo(x, y + 2.0f); arrow.lineTo(x + 4.0f, y - 2.0f);
    g.setColour(Colours::muted); g.strokePath(arrow, juce::PathStrokeType(1.5f));
}

juce::Font TrackAnalyzerLookAndFeel::getTextButtonFont(juce::TextButton&, int height)
{
    return juce::Font(juce::FontOptions(juce::jlimit(11.0f, 14.0f, height * 0.38f), juce::Font::bold));
}
}

