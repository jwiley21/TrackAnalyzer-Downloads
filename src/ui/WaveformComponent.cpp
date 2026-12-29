#include "WaveformComponent.h"
#include "LookAndFeel.h"
#include "../utility/Formatting.h"

#include <array>
#include <utility>

namespace trackanalyzer::ui
{
WaveformComponent::WaveformComponent()
{
    formats.registerBasicFormats();
    thumbnail.addChangeListener(this);
    setMouseCursor(juce::MouseCursor::CrosshairCursor);
}

WaveformComponent::~WaveformComponent() { thumbnail.removeChangeListener(this); }

void WaveformComponent::setFile(const juce::File& newFile)
{
    file = newFile;
    thumbnail.clear();
    if (file.existsAsFile()) thumbnail.setSource(new juce::FileInputSource(file));
    repaint();
}

void WaveformComponent::setResult(std::shared_ptr<const AnalysisResult> newResult)
{
    result = std::move(newResult); repaint();
}

void WaveformComponent::setDragActive(bool active) { dragging = active; repaint(); }

void WaveformComponent::setSupportedFormatSummary(juce::String summary)
{
    if (summary.isNotEmpty()) { formatSummary = std::move(summary); repaint(); }
}

double WaveformComponent::timeAtX(float x) const
{
    const auto duration = result != nullptr ? result->metadata.durationSeconds : thumbnail.getTotalLength();
    return juce::jlimit(0.0, duration, duration * x / juce::jmax(1.0f, static_cast<float>(getWidth())));
}

void WaveformComponent::paint(juce::Graphics& g)
{
    auto outer = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(dragging ? Colours::accent.withAlpha(0.10f) : Colours::surface); g.fillRoundedRectangle(outer, 10.0f);
    g.setColour(dragging ? Colours::accent : Colours::border); g.drawRoundedRectangle(outer, 10.0f, dragging ? 2.0f : 1.0f);
    auto bounds = getLocalBounds().reduced(12, 10);
    auto timeline = bounds.removeFromBottom(20);

    const auto duration = result != nullptr ? result->metadata.durationSeconds : thumbnail.getTotalLength();
    if (duration <= 0.0)
    {
        g.setColour(Colours::accent.withAlpha(0.75f));
        g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
        g.drawText(dragging ? "Release to load audio" : "Drop Audio File Here", bounds.removeFromTop(bounds.getHeight() / 2 + 15), juce::Justification::centredBottom);
        g.setColour(Colours::muted); g.setFont(juce::FontOptions(12.0f));
        g.drawFittedText(formatSummary, bounds, juce::Justification::centredTop, 1);
        return;
    }

    if (result != nullptr)
    {
        static const std::array<juce::Colour, 6> sectionColours {
            juce::Colour::fromRGB(48, 124, 151), juce::Colour::fromRGB(102, 83, 151),
            juce::Colour::fromRGB(50, 137, 111), juce::Colour::fromRGB(147, 91, 92),
            juce::Colour::fromRGB(126, 116, 64), juce::Colour::fromRGB(66, 101, 144)
        };
        for (size_t i = 0; i < result->sections.size(); ++i)
        {
            const auto& section = result->sections[i];
            const auto x1 = bounds.getX() + static_cast<float>(section.startSeconds / duration) * bounds.getWidth();
            const auto x2 = bounds.getX() + static_cast<float>(section.endSeconds / duration) * bounds.getWidth();
            g.setColour(sectionColours[i % sectionColours.size()].withAlpha(0.13f));
            g.fillRect(juce::Rectangle<float>(x1, static_cast<float>(bounds.getY()), x2 - x1, static_cast<float>(bounds.getHeight())));
            g.setColour(Colours::text.withAlpha(0.55f)); g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawFittedText(section.label, juce::Rectangle<int>(static_cast<int>(x1 + 5), bounds.getY() + 4, static_cast<int>(x2 - x1 - 8), 14), juce::Justification::centredLeft, 1);
        }
    }

    juce::Path wave;
    if (result != nullptr && result->waveformMin.size() == result->waveformMax.size() && !result->waveformMin.empty())
    {
        const auto centre = static_cast<float>(bounds.getCentreY());
        const auto scale = bounds.getHeight() * 0.43f;
        for (size_t i = 0; i < result->waveformMax.size(); ++i)
        {
            const auto x = bounds.getX() + static_cast<float>(i) / static_cast<float>(result->waveformMax.size() - 1) * bounds.getWidth();
            const auto y = centre - result->waveformMax[i] * scale;
            if (i == 0) wave.startNewSubPath(x, y); else wave.lineTo(x, y);
        }
        for (size_t i = result->waveformMin.size(); i-- > 0;)
        {
            const auto x = bounds.getX() + static_cast<float>(i) / static_cast<float>(result->waveformMin.size() - 1) * bounds.getWidth();
            wave.lineTo(x, centre - result->waveformMin[i] * scale);
        }
        wave.closeSubPath();
        g.setColour(Colours::accent.withAlpha(0.70f)); g.fillPath(wave);
    }
    else if (thumbnail.getNumChannels() > 0)
    {
        g.setColour(Colours::accent.withAlpha(0.66f));
        thumbnail.drawChannels(g, bounds, 0.0, duration, 0.9f);
    }

    if (result != nullptr && result->energy.timeline.size() > 1)
    {
        juce::Path energy;
        for (size_t i = 0; i < result->energy.timeline.size(); ++i)
        {
            const auto& point = result->energy.timeline[i];
            const auto x = bounds.getX() + static_cast<float>(point.timeSeconds / duration) * bounds.getWidth();
            const auto y = bounds.getBottom() - point.value * bounds.getHeight() * 0.30f;
            if (i == 0) energy.startNewSubPath(x, y); else energy.lineTo(x, y);
        }
        g.setColour(Colours::warning.withAlpha(0.72f)); g.strokePath(energy, juce::PathStrokeType(1.4f));

        for (size_t i = 0; i < result->phrases.size(); ++i)
        {
            const auto x = bounds.getX() + static_cast<float>(result->phrases[i].startSeconds / duration) * bounds.getWidth();
            g.setColour(Colours::text.withAlpha(i % 2 == 0 ? 0.24f : 0.12f));
            g.drawVerticalLine(static_cast<int>(x), static_cast<float>(bounds.getY() + 20), static_cast<float>(bounds.getBottom()));
        }
    }

    const auto labelCount = juce::jlimit(3, 8, getWidth() / 160);
    g.setFont(juce::FontOptions(10.0f)); g.setColour(Colours::faint);
    for (int i = 0; i <= labelCount; ++i)
    {
        const auto proportion = static_cast<double>(i) / labelCount;
        const auto x = timeline.getX() + static_cast<int>(proportion * timeline.getWidth());
        g.drawText(Formatting::time(duration * proportion), x - 24, timeline.getY(), 48, timeline.getHeight(), juce::Justification::centred);
    }

    if (hoverX >= 0.0f)
    {
        const auto x = juce::jlimit(static_cast<float>(bounds.getX()), static_cast<float>(bounds.getRight()), hoverX);
        g.setColour(Colours::text.withAlpha(0.65f)); g.drawVerticalLine(static_cast<int>(x), static_cast<float>(bounds.getY()), static_cast<float>(bounds.getBottom()));
        const auto hoverText = Formatting::time(timeAtX(x), true);
        auto bubble = juce::Rectangle<float>(x - 34.0f, static_cast<float>(bounds.getY() + 24), 68.0f, 22.0f);
        bubble.setX(juce::jlimit(static_cast<float>(bounds.getX()), static_cast<float>(bounds.getRight()) - bubble.getWidth(), bubble.getX()));
        g.setColour(Colours::background.withAlpha(0.92f)); g.fillRoundedRectangle(bubble, 4.0f);
        g.setColour(Colours::text); g.setFont(juce::FontOptions(10.0f, juce::Font::bold)); g.drawText(hoverText, bubble.toNearestInt(), juce::Justification::centred);
    }
}

void WaveformComponent::mouseMove(const juce::MouseEvent& event) { hoverX = event.position.x; repaint(); }
void WaveformComponent::mouseExit(const juce::MouseEvent&) { hoverX = -1.0f; repaint(); }
void WaveformComponent::mouseDown(const juce::MouseEvent& event) { if (onTimeClicked) onTimeClicked(timeAtX(event.position.x)); }
}

