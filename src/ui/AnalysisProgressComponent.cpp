#include "AnalysisProgressComponent.h"
#include "LookAndFeel.h"
#include "../utility/Glyphs.h"

#include <algorithm>
#include <cmath>

namespace trackanalyzer::ui
{
AnalysisProgressComponent::AnalysisProgressComponent()
{
    setInterceptsMouseClicks(false, false);
}

void AnalysisProgressComponent::setProgress(int stageIndex, float progress, const juce::String& detail)
{
    const auto clampedStage = juce::jlimit(0, stages.size(), stageIndex);
    const auto clampedProgress = juce::jlimit(0.0f, 1.0f, progress);
    if (clampedStage == currentStage && std::abs(clampedProgress - completion) < 0.001f && detail == stageDetail)
        return;

    currentStage = clampedStage;
    completion = clampedProgress;
    stageDetail = detail;
    repaint();
}

void AnalysisProgressComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().reduced(10);
    g.setColour(Colours::surface);
    g.fillRoundedRectangle(bounds.toFloat(), 8.0f);
    g.setColour(Colours::border);
    g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 8.0f, 1.0f);

    auto content = bounds.reduced(22, 18);

    g.setColour(Colours::text);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("Analyzing Track" + Glyphs::ellipsis(), content.removeFromTop(24), juce::Justification::centredLeft);

    g.setColour(Colours::muted);
    g.setFont(juce::FontOptions(11.5f));
    g.drawText(stageDetail, content.removeFromTop(18), juce::Justification::centredLeft);
    content.removeFromTop(10);

    auto bar = content.removeFromBottom(6);
    g.setColour(Colours::raised);
    g.fillRoundedRectangle(bar.toFloat(), 3.0f);
    g.setColour(Colours::accent);
    g.fillRoundedRectangle(bar.toFloat().withWidth(bar.getWidth() * completion), 3.0f);
    content.removeFromBottom(12);

    // Lay the checklist out in as many columns as the panel comfortably fits.
    const auto rowHeight = 22;
    const auto rows = juce::jmax(1, juce::jmin(stages.size(), content.getHeight() / rowHeight));
    const auto columns = (stages.size() + rows - 1) / rows;
    const auto columnWidth = juce::jmax(120, content.getWidth() / juce::jmax(1, columns));

    for (int index = 0; index < stages.size(); ++index)
    {
        const auto column = index / rows;
        const auto row = index % rows;
        juce::Rectangle<int> cell(content.getX() + column * columnWidth,
                                  content.getY() + row * rowHeight,
                                  columnWidth - 16,
                                  rowHeight);
        if (!content.contains(cell.getCentre())) continue;

        const auto done = index < currentStage;
        const auto active = index == currentStage;

        auto marker = cell.removeFromRight(20);
        cell.removeFromRight(4);

        if (done)
        {
            g.setColour(Colours::accent);
            juce::Path tick;
            const auto centre = marker.getCentre().toFloat();
            tick.startNewSubPath(centre.x - 5.0f, centre.y);
            tick.lineTo(centre.x - 1.5f, centre.y + 3.5f);
            tick.lineTo(centre.x + 5.0f, centre.y - 4.0f);
            g.strokePath(tick, juce::PathStrokeType(2.0f));
        }
        else if (active)
        {
            g.setColour(Colours::warning);
            g.fillEllipse(marker.getCentre().x - 3.0f, marker.getCentre().y - 3.0f, 6.0f, 6.0f);
        }
        else
        {
            g.setColour(Colours::faint);
            g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
            g.drawText("...", marker, juce::Justification::centred);
        }

        g.setColour(done ? Colours::text : active ? Colours::text : Colours::faint);
        g.setFont(juce::FontOptions(12.0f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(stages[index], cell, juce::Justification::centredLeft);
    }
}
}
