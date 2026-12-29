#include "MainEditor.h"
#include "../PluginProcessor.h"
#include "../utility/Camelot.h"
#include "../utility/Formatting.h"
#include "../utility/Glyphs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace trackanalyzer::ui
{
namespace
{
juce::String rangeText(const TimeRange& range)
{
    return range.isValid() ? Formatting::time(range.startSeconds) + Glyphs::rangeSeparator() + Formatting::time(range.endSeconds) : Glyphs::emDash();
}

juce::String widthDescription(float width)
{
    return width < 0.22f ? "Narrow" : width < 0.52f ? "Moderate" : "Wide";
}
}

AnalysisDashboard::AnalysisDashboard(TrackAnalysisModel& m) : model(m)
{
    for (auto* editor : { &bpmEditor, &downbeatEditor, &sectionNameEditor, &addTimeEditor })
    {
        addAndMakeVisible(*editor);
        editor->setSelectAllWhenFocused(true);
        editor->setJustification(juce::Justification::centredLeft);
    }
    bpmEditor.setTextToShowWhenEmpty("BPM", Colours::faint);
    downbeatEditor.setTextToShowWhenEmpty("Downbeat sec", Colours::faint);
    sectionNameEditor.setTextToShowWhenEmpty("Section name", Colours::faint);
    addTimeEditor.setTextToShowWhenEmpty("Start sec", Colours::faint);
    addAndMakeVisible(keyBox); addAndMakeVisible(sectionBox);
    keyBox.addItemList(Camelot::allKeyNames(), 1);
    for (auto* button : { &applyCorrections, &renameButton, &deleteButton, &addButton }) addAndMakeVisible(*button);
    applyCorrections.getProperties().set("primary", true);

    applyCorrections.onClick = [this]
    {
        if (bpmEditor.getText().isNotEmpty()) model.setManualBpm(bpmEditor.getText().getDoubleValue());
        if (downbeatEditor.getText().isNotEmpty()) model.setManualDownbeat(downbeatEditor.getText().getDoubleValue());
        if (keyBox.getSelectedId() > 0) model.setManualKey(keyBox.getText());
    };
    renameButton.onClick = [this] { model.renameSection(selectedSectionId(), sectionNameEditor.getText()); };
    deleteButton.onClick = [this] { model.deleteSection(selectedSectionId()); };
    addButton.onClick = [this] { model.addSection(addTimeEditor.getText().getDoubleValue()); };
    sectionBox.onChange = [this]
    {
        if (result == nullptr) return;
        const auto id = selectedSectionId();
        for (const auto& section : result->sections)
            if (section.id == id) sectionNameEditor.setText(section.label, juce::dontSendNotification);
    };
    setTab(Tab::overview);
}

void AnalysisDashboard::setTab(Tab newTab)
{
    tab = newTab;
    const auto structure = tab == Tab::structure;
    const std::array<juce::Component*, 10> correctionComponents {
        &bpmEditor, &downbeatEditor, &sectionNameEditor, &addTimeEditor, &keyBox,
        &sectionBox, &applyCorrections, &renameButton, &deleteButton, &addButton
    };
    for (auto* component : correctionComponents)
        component->setVisible(structure);
    resized(); repaint();
}

void AnalysisDashboard::setResult(std::shared_ptr<const AnalysisResult> newResult)
{
    result = std::move(newResult); refreshControls(); repaint();
}

void AnalysisDashboard::setSelectedTime(double seconds)
{
    if (tab == Tab::structure)
        addTimeEditor.setText(juce::String(seconds, 3), juce::dontSendNotification);
}

void AnalysisDashboard::refreshControls()
{
    sectionBox.clear(juce::dontSendNotification);
    if (result == nullptr) return;
    bpmEditor.setText(juce::String(result->tempo.bpm, 3), juce::dontSendNotification);
    downbeatEditor.setText(juce::String(result->tempo.downbeatSeconds, 3), juce::dontSendNotification);
    keyBox.setText(result->key.name, juce::dontSendNotification);
    int menuId = 1;
    for (const auto& section : result->sections)
    {
        sectionBox.addItem(Formatting::time(section.startSeconds) + "  " + section.label, menuId++);
        sectionBox.getProperties().set("sectionId" + juce::String(menuId - 1), section.id);
    }
    if (sectionBox.getNumItems() > 0) sectionBox.setSelectedId(1, juce::sendNotificationSync);
}

int AnalysisDashboard::selectedSectionId() const
{
    return static_cast<int>(sectionBox.getProperties().getWithDefault("sectionId" + juce::String(sectionBox.getSelectedId()), 0));
}

void AnalysisDashboard::resized()
{
    if (tab != Tab::structure) return;
    auto row = getLocalBounds().reduced(10).removeFromTop(32);
    bpmEditor.setBounds(row.removeFromLeft(76)); row.removeFromLeft(6);
    keyBox.setBounds(row.removeFromLeft(128)); row.removeFromLeft(6);
    downbeatEditor.setBounds(row.removeFromLeft(105)); row.removeFromLeft(6);
    applyCorrections.setBounds(row.removeFromLeft(148)); row.removeFromLeft(14);
    sectionBox.setBounds(row.removeFromLeft(160)); row.removeFromLeft(6);
    sectionNameEditor.setBounds(row.removeFromLeft(130)); row.removeFromLeft(6);
    renameButton.setBounds(row.removeFromLeft(72)); row.removeFromLeft(5);
    deleteButton.setBounds(row.removeFromLeft(64)); row.removeFromLeft(12);
    addTimeEditor.setBounds(row.removeFromLeft(82)); row.removeFromLeft(5);
    addButton.setBounds(row.removeFromLeft(104));
}

void AnalysisDashboard::drawPanel(juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title)
{
    g.setColour(Colours::surface); g.fillRoundedRectangle(bounds.toFloat(), 8.0f);
    g.setColour(Colours::border); g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 8.0f, 1.0f);
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText(title.toUpperCase(), bounds.reduced(12).removeFromTop(18), juce::Justification::centredLeft);
}

void AnalysisDashboard::drawValue(juce::Graphics& g, juce::Rectangle<int> bounds,
                                  const juce::String& label, const juce::String& value, juce::Colour valueColour)
{
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(11.0f));
    g.drawText(label, bounds.removeFromLeft(static_cast<int>(bounds.getWidth() * 0.54f)), juce::Justification::centredLeft);
    g.setColour(valueColour); g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawFittedText(value, bounds, juce::Justification::centredRight, 1);
}

void AnalysisDashboard::paint(juce::Graphics& g)
{
    if (result == nullptr || !result->valid)
    {
        g.setColour(Colours::muted); g.setFont(juce::FontOptions(15.0f));
        g.drawText("Choose a track, then run analysis to populate this dashboard.", getLocalBounds(), juce::Justification::centred);
        return;
    }
    auto bounds = getLocalBounds().reduced(10);
    switch (tab)
    {
        case Tab::overview: paintOverview(g, bounds); break;
        case Tab::structure: paintStructure(g, bounds.withTrimmedTop(42)); break;
        case Tab::mix: paintMix(g, bounds); break;
        case Tab::remix: paintRemix(g, bounds); break;
        case Tab::details: paintDetails(g, bounds); break;
    }
}

void AnalysisDashboard::paintOverview(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    const auto gap = 10;
    auto left = bounds.removeFromLeft(static_cast<int>(bounds.getWidth() * 0.36f)); bounds.removeFromLeft(gap);
    auto centre = bounds.removeFromLeft(static_cast<int>(bounds.getWidth() * 0.49f)); bounds.removeFromLeft(gap);
    auto right = bounds;
    drawPanel(g, left, "Track essentials"); drawPanel(g, centre, "Energy & structure"); drawPanel(g, right, "Activity estimates");
    auto l = left.reduced(12).withTrimmedTop(24);
    const auto rowH = juce::jmax(18, l.getHeight() / 6);
    drawValue(g, l.removeFromTop(rowH), "Duration", Formatting::duration(result->metadata.durationSeconds));
    drawValue(g, l.removeFromTop(rowH), "Integrated loudness", juce::String(result->loudness.integratedLufs, 1) + " LUFS");
    drawValue(g, l.removeFromTop(rowH), "Peak", Formatting::decibels(result->loudness.peakDbfs));
    drawValue(g, l.removeFromTop(rowH), "Dynamic range", Formatting::decibels(result->loudness.dynamicRangeDb));
    drawValue(g, l.removeFromTop(rowH), "Stereo width", result->stereo.isMono ? "Mono" : Formatting::percent(result->stereo.width));
    drawValue(g, l.removeFromTop(rowH), "Detected sections", juce::String(result->sections.size()));

    auto c = centre.reduced(12).withTrimmedTop(28);
    auto graph = c.removeFromTop(juce::jmax(42, c.getHeight() / 2));
    if (result->energy.timeline.size() > 1)
    {
        juce::Path path;
        for (size_t i = 0; i < result->energy.timeline.size(); ++i)
        {
            const auto x = graph.getX() + static_cast<float>(i) / static_cast<float>(result->energy.timeline.size() - 1) * graph.getWidth();
            const auto y = graph.getBottom() - result->energy.timeline[i].value * graph.getHeight();
            if (i == 0) path.startNewSubPath(x, y); else path.lineTo(x, y);
        }
        juce::Path fill(path);
        fill.lineTo(static_cast<float>(graph.getRight()), static_cast<float>(graph.getBottom()));
        fill.lineTo(static_cast<float>(graph.getX()), static_cast<float>(graph.getBottom()));
        fill.closeSubPath();
        g.setColour(Colours::warning.withAlpha(0.10f)); g.fillPath(fill);
        g.setColour(Colours::warning); g.strokePath(path, juce::PathStrokeType(1.8f));
    }
    c.removeFromTop(6);
    drawValue(g, c.removeFromTop(22), "Highest energy", rangeText(result->energy.highest), Colours::warning);
    drawValue(g, c.removeFromTop(22), "Likely hook", rangeText(result->remix.likelyHook), Colours::accent);
    drawValue(g, c.removeFromTop(22), "First clean phrase", result->phrases.empty() ? Glyphs::emDash() : Formatting::time(result->phrases.front().startSeconds));

    auto r = right.reduced(12).withTrimmedTop(24);
    const auto activityRow = juce::jmax(20, r.getHeight() / 4);
    const std::array<std::pair<juce::String, float>, 4> activities {{
        { "Vocal likelihood*", result->content.vocalLikelihood }, { "Drum activity*", result->content.drumActivity },
        { "Bass activity*", result->content.bassActivity }, { "Harmonic activity*", result->content.harmonicActivity }
    }};
    for (const auto& [label, amount] : activities)
    {
        auto row = r.removeFromTop(activityRow);
        g.setColour(Colours::muted); g.setFont(juce::FontOptions(10.5f)); g.drawText(label, row.removeFromTop(14), juce::Justification::centredLeft);
        auto bar = row.reduced(0, 5).toFloat(); g.setColour(Colours::raised); g.fillRoundedRectangle(bar, 3.0f);
        g.setColour(Colours::accentBlue); g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * amount), 3.0f);
    }
}

void AnalysisDashboard::paintStructure(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    drawPanel(g, bounds, "Phrase-aligned structure " + Glyphs::middleDot() + " semantic labels are estimates");
    auto area = bounds.reduced(12).withTrimmedTop(24);
    const auto duration = result->metadata.durationSeconds;
    if (duration <= 0.0) return;

    const auto timeToX = [&](juce::Rectangle<int> strip, double seconds)
    {
        return strip.getX() + static_cast<float>(juce::jlimit(0.0, 1.0, seconds / duration)) * strip.getWidth();
    };

    auto timeline = area.removeFromTop(juce::jmax(48, area.getHeight() / 3));
    static const std::array<juce::Colour, 5> colours { Colours::accentBlue, Colours::accent, Colours::warning, juce::Colour::fromRGB(166, 106, 205), juce::Colour::fromRGB(219, 111, 121) };
    for (size_t i = 0; i < result->sections.size(); ++i)
    {
        const auto& section = result->sections[i];
        const auto x1 = timeline.getX() + static_cast<int>(section.startSeconds / duration * timeline.getWidth());
        const auto x2 = timeline.getX() + static_cast<int>(section.endSeconds / duration * timeline.getWidth());
        auto block = juce::Rectangle<int>(x1, timeline.getY(), juce::jmax(2, x2 - x1 - 1), timeline.getHeight());
        g.setColour(colours[i % colours.size()].withAlpha(0.38f)); g.fillRoundedRectangle(block.toFloat(), 3.0f);
        g.setColour(Colours::text); g.setFont(juce::FontOptions(9.5f, juce::Font::bold)); g.drawFittedText(section.label, block.reduced(5, 2), juce::Justification::centred, 2);
    }

    // Likely hook band, phrase boundaries and the energy curve, all drawn over
    // the same time axis as the section blocks above.
    if (result->remix.likelyHook.isValid())
    {
        const auto x1 = timeToX(timeline, result->remix.likelyHook.startSeconds);
        const auto x2 = timeToX(timeline, result->remix.likelyHook.endSeconds);
        g.setColour(Colours::accent.withAlpha(0.55f));
        g.drawRoundedRectangle(juce::Rectangle<float>(x1, static_cast<float>(timeline.getY()), juce::jmax(3.0f, x2 - x1), static_cast<float>(timeline.getHeight())), 3.0f, 1.6f);
    }

    area.removeFromTop(6);
    auto curve = area.removeFromTop(juce::jmax(40, area.getHeight() / 4));
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.drawText("ENERGY CURVE " + Glyphs::middleDot() + " PHRASE BOUNDARIES", curve.removeFromTop(13), juce::Justification::centredLeft);
    for (const auto& phrase : result->phrases)
    {
        g.setColour(Colours::faint.withAlpha(0.55f));
        g.drawVerticalLine(static_cast<int>(timeToX(curve, phrase.startSeconds)), static_cast<float>(curve.getY()), static_cast<float>(curve.getBottom()));
    }
    if (result->energy.timeline.size() > 1)
    {
        juce::Path energyPath;
        for (size_t i = 0; i < result->energy.timeline.size(); ++i)
        {
            const auto& point = result->energy.timeline[i];
            const auto x = timeToX(curve, point.timeSeconds);
            const auto y = curve.getBottom() - point.value * curve.getHeight();
            if (i == 0) energyPath.startNewSubPath(x, y); else energyPath.lineTo(x, y);
        }
        g.setColour(Colours::warning); g.strokePath(energyPath, juce::PathStrokeType(1.5f));
    }
    if (result->energy.highest.isValid())
    {
        const auto x = timeToX(curve, (result->energy.highest.startSeconds + result->energy.highest.endSeconds) * 0.5);
        g.setColour(Colours::warning);
        g.fillEllipse(x - 3.0f, static_cast<float>(curve.getY()) - 1.0f, 6.0f, 6.0f);
    }

    area.removeFromTop(4);
    auto beatRow = area.removeFromTop(18);
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(10.5f));
    const auto beatSummary = "Beats " + juce::String(result->tempo.beatsSeconds.size())
                           + "  " + Glyphs::middleDot() + "  First beat " + Formatting::time(result->tempo.firstBeatSeconds, true)
                           + "  " + Glyphs::middleDot() + "  Downbeat " + Formatting::time(result->tempo.downbeatSeconds, true)
                           + " (" + Formatting::confidence(result->tempo.downbeatConfidence) + " confidence, 4/4 assumed)"
                           + "  " + Glyphs::middleDot() + "  Likely hook " + rangeText(result->remix.likelyHook);
    g.drawFittedText(beatSummary, beatRow, juce::Justification::centredLeft, 1);

    area.removeFromTop(4);
    const auto maxRows = juce::jmax(1, area.getHeight() / 22);
    for (int i = 0; i < juce::jmin(maxRows, static_cast<int>(result->sections.size())); ++i)
    {
        const auto& section = result->sections[static_cast<size_t>(i)];
        auto row = area.removeFromTop(22);
        g.setColour(Colours::faint.withAlpha(0.35f)); g.drawHorizontalLine(row.getBottom() - 1, static_cast<float>(row.getX()), static_cast<float>(row.getRight()));
        g.setColour(Colours::text); g.setFont(juce::FontOptions(11.5f, juce::Font::bold)); g.drawText(section.label, row.removeFromLeft(static_cast<int>(row.getWidth() * 0.4f)), juce::Justification::centredLeft);
        g.setColour(Colours::muted); g.setFont(juce::FontOptions(11.0f));
        g.drawText(Formatting::time(section.startSeconds) + Glyphs::rangeSeparator() + Formatting::time(section.endSeconds), row.removeFromLeft(150), juce::Justification::centredLeft);
        const auto bars = result->tempo.bpm > 0.0 ? static_cast<int>(std::round(section.durationSeconds() * result->tempo.bpm / 240.0)) : 0;
        g.drawText(juce::String(bars) + " bars", row.removeFromLeft(70), juce::Justification::centredLeft);
        g.drawText(Formatting::percent(section.confidence), row, juce::Justification::centredRight);
    }
}

void AnalysisDashboard::paintMix(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    const auto gap = 10;
    const auto columnWidth = (bounds.getWidth() - gap * 2) / 3;
    auto dynamics = bounds.removeFromLeft(columnWidth); bounds.removeFromLeft(gap);
    auto frequency = bounds.removeFromLeft(columnWidth); bounds.removeFromLeft(gap);
    auto stereo = bounds;
    drawPanel(g, dynamics, "Loudness & dynamics"); drawPanel(g, frequency, "Frequency balance"); drawPanel(g, stereo, "Stereo & rhythm");
    auto d = dynamics.reduced(12).withTrimmedTop(24);
    const auto dr = juce::jmax(18, d.getHeight() / 7);
    drawValue(g, d.removeFromTop(dr), "Integrated", juce::String(result->loudness.integratedLufs, 1) + " LUFS");
    drawValue(g, d.removeFromTop(dr), "RMS", Formatting::decibels(result->loudness.rmsDbfs));
    drawValue(g, d.removeFromTop(dr), "Peak", Formatting::decibels(result->loudness.peakDbfs));
    drawValue(g, d.removeFromTop(dr), "Crest factor", Formatting::decibels(result->loudness.crestFactorDb));
    drawValue(g, d.removeFromTop(dr), "Dynamic range", Formatting::decibels(result->loudness.dynamicRangeDb));
    drawValue(g, d.removeFromTop(dr), "Clipped samples", juce::String(result->loudness.clippedSamples), result->loudness.clippedSamples > 0 ? Colours::danger : Colours::accent);
    drawValue(g, d.removeFromTop(dr), "Peak safety", result->loudness.excessivePeak ? "Check peaks" : "Good", result->loudness.excessivePeak ? Colours::warning : Colours::accent);

    auto f = frequency.reduced(12).withTrimmedTop(24);
    constexpr std::array<const char*, 6> labels { "Sub", "Bass", "Low mids", "Mids", "High mids", "Highs" };
    for (size_t i = 0; i < labels.size(); ++i)
    {
        auto row = f.removeFromTop(juce::jmax(18, f.getHeight() / static_cast<int>(labels.size() + 2)));
        auto label = row.removeFromLeft(62); g.setColour(Colours::muted); g.setFont(juce::FontOptions(10.0f)); g.drawText(labels[i], label, juce::Justification::centredLeft);
        auto bar = row.reduced(0, 6).toFloat(); g.setColour(Colours::raised); g.fillRoundedRectangle(bar, 3.0f); g.setColour(Colours::accentBlue); g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * result->spectral.bandEnergy[i]), 3.0f);
    }
    drawValue(g, f.removeFromTop(22), "Centroid / brightness*", Formatting::hertz(result->spectral.centroidHz));
    drawValue(g, f.removeFromTop(22), "85% rolloff", Formatting::hertz(result->spectral.rolloffHz));

    auto s = stereo.reduced(12).withTrimmedTop(24);
    // Ten value rows plus the rhythmic-activity strip below them. Dividing by
    // the row count alone pushed the last rows off the bottom of the panel.
    const auto sr = juce::jmax(16, s.getHeight() / 13);
    drawValue(g, s.removeFromTop(sr), "Width", result->stereo.isMono ? "Mono" : Formatting::percent(result->stereo.width));
    drawValue(g, s.removeFromTop(sr), "Correlation", juce::String(result->stereo.correlation, 2));
    drawValue(g, s.removeFromTop(sr), "L/R balance", result->stereo.isMono ? Glyphs::emDash() : Formatting::percent(result->stereo.leftRightBalance * 0.5f + 0.5f));
    drawValue(g, s.removeFromTop(sr), "Mono compatibility", result->stereo.monoCompatibility, result->stereo.correlation < 0.0f ? Colours::warning : Colours::accent);
    drawValue(g, s.removeFromTop(sr), "Low width", result->stereo.isMono ? Glyphs::emDash() : widthDescription(result->stereo.bandWidth[0]));
    drawValue(g, s.removeFromTop(sr), "Mid width", result->stereo.isMono ? Glyphs::emDash() : widthDescription(result->stereo.bandWidth[1]));
    drawValue(g, s.removeFromTop(sr), "High width", result->stereo.isMono ? Glyphs::emDash() : widthDescription(result->stereo.bandWidth[2]));
    drawValue(g, s.removeFromTop(sr), "Onset density", juce::String(result->rhythm.onsetDensityPerSecond, 1) + " / sec");
    drawValue(g, s.removeFromTop(sr), "Transient density", Formatting::percent(result->rhythm.transientDensity));
    drawValue(g, s.removeFromTop(sr), "Kick pulse strength*", Formatting::percent(result->rhythm.kickPulseStrength));

    // Rhythmic activity over the length of the track.
    if (! result->rhythm.activityTimeline.empty() && s.getHeight() > 20)
    {
        g.setColour(Colours::muted); g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText("RHYTHMIC ACTIVITY", s.removeFromTop(13), juce::Justification::centredLeft);
        auto strip = s.removeFromTop(juce::jmin(28, s.getHeight()));
        const auto& activity = result->rhythm.activityTimeline;
        const auto barWidth = juce::jmax(1.0f, static_cast<float>(strip.getWidth()) / static_cast<float>(activity.size()));
        for (size_t i = 0; i < activity.size(); ++i)
        {
            const auto height = juce::jmax(1.0f, activity[i] * strip.getHeight());
            g.setColour(Colours::accentBlue.withAlpha(0.30f + activity[i] * 0.55f));
            g.fillRect(juce::Rectangle<float>(strip.getX() + static_cast<float>(i) * barWidth,
                                              strip.getBottom() - height,
                                              juce::jmax(1.0f, barWidth - 0.5f),
                                              height));
        }
    }
}

void AnalysisDashboard::paintRemix(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    const auto gap = 10;
    auto left = bounds.removeFromLeft(static_cast<int>(bounds.getWidth() * 0.46f)); bounds.removeFromLeft(gap);
    auto right = bounds;
    drawPanel(g, left, "DJ-ready ranges " + Glyphs::middleDot() + " estimates"); drawPanel(g, right, "Phrase starts & activity");
    auto l = left.reduced(12).withTrimmedTop(24);
    const auto row = juce::jmax(20, l.getHeight() / 7);
    drawValue(g, l.removeFromTop(row), "Clean mix in*", rangeText(result->remix.mixIn), Colours::accent);
    drawValue(g, l.removeFromTop(row), "Intro length", juce::String(result->remix.introBars) + " bars");
    drawValue(g, l.removeFromTop(row), "Clean mix out*", rangeText(result->remix.mixOut), Colours::accent);
    drawValue(g, l.removeFromTop(row), "Outro length", juce::String(result->remix.outroBars) + " bars");
    drawValue(g, l.removeFromTop(row), "Highest energy", rangeText(result->energy.highest), Colours::warning);
    drawValue(g, l.removeFromTop(row), "Lowest energy", rangeText(result->energy.lowest));
    drawValue(g, l.removeFromTop(row), "Likely hook*", rangeText(result->remix.likelyHook), Colours::accentBlue);

    auto r = right.reduced(12).withTrimmedTop(24);
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(10.5f, juce::Font::bold)); g.drawText("USEFUL PHRASE STARTS", r.removeFromTop(18), juce::Justification::centredLeft);
    juce::String phrases;
    // std::min rather than juce::jmin<size_t> - see the portability note in
    // EnergyAnalyzer.cpp; the explicit template argument breaks on macOS.
    const auto shownPhrases = std::min(static_cast<size_t>(12), result->remix.usefulPhraseStarts.size());
    for (size_t i = 0; i < shownPhrases; ++i)
        phrases += Formatting::time(result->remix.usefulPhraseStarts[i]) + (i + 1 == shownPhrases ? "" : "   ");
    g.setColour(Colours::text); g.setFont(juce::FontOptions(12.0f, juce::Font::bold)); g.drawFittedText(phrases, r.removeFromTop(40), juce::Justification::topLeft, 2);
    r.removeFromTop(5);
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(10.5f, juce::Font::bold)); g.drawText("CONTENT ACTIVITY (SIGNAL-BASED LIKELIHOODS)", r.removeFromTop(18), juce::Justification::centredLeft);
    drawValue(g, r.removeFromTop(22), "Vocal likelihood", Formatting::percent(result->content.vocalLikelihood));
    drawValue(g, r.removeFromTop(22), "Drum activity", Formatting::percent(result->content.drumActivity));
    drawValue(g, r.removeFromTop(22), "Bass activity", Formatting::percent(result->content.bassActivity));
    drawValue(g, r.removeFromTop(22), "Harmonic activity", Formatting::percent(result->content.harmonicActivity));
    if (!result->content.likelyVocalRegions.empty())
        drawValue(g, r.removeFromTop(22), "Vocal region*", rangeText(result->content.likelyVocalRegions.front()));
    if (!result->content.likelyInstrumentalRegions.empty())
        drawValue(g, r.removeFromTop(22), "Low-vocal region*", rangeText(result->content.likelyInstrumentalRegions.front()));

    // Major energy transitions - useful cue points when building a mix.
    const auto transitionText = [](const std::vector<TimeRange>& ranges)
    {
        if (ranges.empty()) return juce::String("None detected");
        juce::StringArray times;
        for (size_t i = 0; i < std::min(static_cast<size_t>(4), ranges.size()); ++i)
            times.add(Formatting::time(ranges[i].endSeconds));
        return times.joinIntoString("  ");
    };
    if (r.getHeight() >= 44)
    {
        drawValue(g, r.removeFromTop(22), "Energy lifts", transitionText(result->energy.risingRegions), Colours::warning);
        drawValue(g, r.removeFromTop(22), "Energy drops", transitionText(result->energy.fallingRegions));
    }
}

void AnalysisDashboard::paintDetails(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    drawPanel(g, bounds, "Technical details & algorithm honesty");
    auto area = bounds.reduced(12).withTrimmedTop(24);

    // Algorithm warnings raised during the run, verbatim.
    if (! result->warnings.isEmpty())
    {
        auto warningArea = area.removeFromBottom(juce::jmin(72, 16 + 13 * result->warnings.size()));
        g.setColour(Colours::warning); g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("ALGORITHM NOTES", warningArea.removeFromTop(14), juce::Justification::centredLeft);
        g.setColour(Colours::muted); g.setFont(juce::FontOptions(10.5f));
        g.drawFittedText(result->warnings.joinIntoString("\n"), warningArea, juce::Justification::topLeft, result->warnings.size());
        area.removeFromBottom(6);
    }

    auto left = area.removeFromLeft(area.getWidth() / 2 - 6); area.removeFromLeft(12); auto right = area;
    const auto lh = juce::jmax(17, left.getHeight() / 11);
    drawValue(g, left.removeFromTop(lh), "File", result->metadata.fileName);
    drawValue(g, left.removeFromTop(lh), "Folder", juce::File(result->metadata.filePath).getParentDirectory().getFullPathName());
    drawValue(g, left.removeFromTop(lh), "Format", result->metadata.format);
    drawValue(g, left.removeFromTop(lh), "Source sample rate", Formatting::sampleRate(result->metadata.sourceSampleRate));
    drawValue(g, left.removeFromTop(lh), "Analysis sample rate", Formatting::sampleRate(result->metadata.analysisSampleRate));
    drawValue(g, left.removeFromTop(lh), "Bit depth", result->metadata.bitDepth > 0 ? juce::String(result->metadata.bitDepth) + " bit" : "Unknown");
    drawValue(g, left.removeFromTop(lh), "Channels", juce::String(result->metadata.channels));
    drawValue(g, left.removeFromTop(lh), "Total frames", juce::String(result->metadata.totalFrames));
    drawValue(g, left.removeFromTop(lh), "Exact duration", juce::String(result->metadata.durationSeconds, 3) + " sec");
    drawValue(g, left.removeFromTop(lh), "Analysis version", result->analysisVersion);
    drawValue(g, left.removeFromTop(lh), "Loudness method", result->loudness.method);

    const auto rh = juce::jmax(17, right.getHeight() / 11);
    drawValue(g, right.removeFromTop(rh), "Primary BPM", juce::String(result->tempo.bpm, 4));
    drawValue(g, right.removeFromTop(rh), "Tempo confidence", Formatting::percent(result->tempo.confidence));
    juce::String candidates; for (auto value : result->tempo.candidates) candidates += juce::String(value, 2) + "  ";
    drawValue(g, right.removeFromTop(rh), "Tempo candidates", candidates.trim());
    drawValue(g, right.removeFromTop(rh), "First beat", Formatting::time(result->tempo.firstBeatSeconds, true));
    drawValue(g, right.removeFromTop(rh), "Downbeat (4/4 assumption)", Formatting::time(result->tempo.downbeatSeconds, true));
    drawValue(g, right.removeFromTop(rh), "Estimated beats", juce::String(result->tempo.beatsSeconds.size()));
    drawValue(g, right.removeFromTop(rh), "Key confidence", Formatting::percent(result->key.confidence));
    drawValue(g, right.removeFromTop(rh), "Sections / phrases", juce::String(result->sections.size()) + " / " + juce::String(result->phrases.size()));
    drawValue(g, right.removeFromTop(rh), "Peak measurement", "Sample peak (not true peak)");
    drawValue(g, right.removeFromTop(rh), "Standards-based", "Peak, RMS, crest, correlation, spectrum");
    drawValue(g, right.removeFromTop(rh), "Heuristic outputs", "Labels, content, hook, mix points", Colours::warning);
}

MainEditor::MainEditor(TrackAnalyzerAudioProcessor& p)
    : processor(p), model(p.getModel()), dashboard(model)
{
    setLookAndFeel(&lookAndFeel);
    const std::array<juce::Component*, 9> primaryComponents {
        &chooseButton, &analyzeButton, &fileLabel, &statusLabel, &stageLabel,
        &errorLabel, &waveform, &dashboard, &progressBar
    };
    for (auto* component : primaryComponents)
        addAndMakeVisible(*component);
    addChildComponent(progressPanel);
    waveform.setSupportedFormatSummary(loader.getSupportedFormatSummary());
    for (auto& metric : metrics) addAndMakeVisible(metric);
    for (size_t i = 0; i < tabButtons.size(); ++i)
    {
        addAndMakeVisible(tabButtons[i]);
        tabButtons[i].setClickingTogglesState(true);
        tabButtons[i].setRadioGroupId(9217);
        tabButtons[i].onClick = [this, i] { setTab(static_cast<Tab>(i)); };
    }
    chooseButton.onClick = [this] { chooseFile(); };
    analyzeButton.getProperties().set("primary", true);
    analyzeButton.onClick = [this] { model.analyze(); };
    waveform.onTimeClicked = [this](double seconds) { dashboard.setSelectedTime(seconds); };
    fileLabel.setColour(juce::Label::textColourId, Colours::text);
    fileLabel.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    statusLabel.setColour(juce::Label::textColourId, Colours::muted);
    statusLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    stageLabel.setColour(juce::Label::textColourId, Colours::muted);
    stageLabel.setFont(juce::FontOptions(11.0f));
    errorLabel.setColour(juce::Label::textColourId, Colours::danger);
    errorLabel.setFont(juce::FontOptions(11.0f));
    errorLabel.setJustificationType(juce::Justification::centredRight);
    progressBar.setPercentageDisplay(false);
    model.addChangeListener(this);
    setTab(static_cast<Tab>(juce::jlimit(0, 4, processor.getLastSelectedTab())));
    if (model.getSelectedFile().existsAsFile()) waveform.setFile(model.getSelectedFile());
    startTimerHz(20);
    refresh();
}

MainEditor::~MainEditor()
{
    stopTimer(); model.removeChangeListener(this); setLookAndFeel(nullptr);
}

void MainEditor::paint(juce::Graphics& g)
{
    g.fillAll(Colours::background);
    auto header = getLocalBounds().removeFromTop(64);
    g.setColour(Colours::surface); g.fillRect(header);
    g.setColour(Colours::border); g.drawHorizontalLine(header.getBottom() - 1, 0.0f, static_cast<float>(getWidth()));
    auto brand = header.reduced(18, 9).removeFromLeft(230);
    g.setColour(Colours::accent); g.fillRoundedRectangle(brand.removeFromLeft(4).toFloat(), 2.0f); brand.removeFromLeft(10);
    g.setColour(Colours::text); g.setFont(juce::FontOptions(19.0f, juce::Font::bold)); g.drawText("TRACK ANALYZER", brand.removeFromTop(25), juce::Justification::centredLeft);
    g.setColour(Colours::muted); g.setFont(juce::FontOptions(9.5f, juce::Font::bold)); g.drawText("LOCAL AUDIO INTELLIGENCE", brand, juce::Justification::centredLeft);
    const auto statusBounds = statusLabel.getBounds();
    const auto colour = model.getError().isNotEmpty() ? Colours::danger : model.isAnalyzing() ? Colours::warning : model.getResult() != nullptr ? Colours::accent : Colours::accentBlue;
    g.setColour(colour); g.fillEllipse(static_cast<float>(statusBounds.getX() - 1), static_cast<float>(statusBounds.getCentreY() - 3), 6.0f, 6.0f);
}

void MainEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop(64).reduced(18, 10);
    header.removeFromLeft(245);
    auto actions = header.removeFromRight(260);
    analyzeButton.setBounds(actions.removeFromRight(132)); actions.removeFromRight(8); chooseButton.setBounds(actions.removeFromRight(112));
    statusLabel.setBounds(actions.removeFromLeft(70).translated(8, 0));
    fileLabel.setBounds(header.reduced(8, 0));

    area.reduce(14, 10);
    auto summary = area.removeFromTop(104);
    const auto gap = 10;
    const auto cardWidth = (summary.getWidth() - gap * 3) / 4;
    for (auto& metric : metrics)
    {
        metric.setBounds(summary.removeFromLeft(cardWidth)); summary.removeFromLeft(gap);
    }
    area.removeFromTop(10);
    const auto waveHeight = juce::jlimit(132, 205, static_cast<int>(getHeight() * 0.25f));
    waveform.setBounds(area.removeFromTop(waveHeight));
    progressBar.setBounds(waveform.getBounds().reduced(12).removeFromBottom(5));
    area.removeFromTop(6);
    auto progressRow = area.removeFromTop(18);
    stageLabel.setBounds(progressRow.removeFromLeft(260)); errorLabel.setBounds(progressRow);
    auto tabs = area.removeFromTop(36);
    const auto tabWidth = tabs.getWidth() / static_cast<int>(tabButtons.size());
    for (auto& button : tabButtons) button.setBounds(tabs.removeFromLeft(tabWidth).reduced(2, 1));
    dashboard.setBounds(area);
    progressPanel.setBounds(area);
}

bool MainEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    // Ask the format manager rather than hard-coding extensions: the decodable
    // set differs per platform (Media Foundation on Windows, Core Audio on macOS).
    return ! files.isEmpty() && loader.isSupported(juce::File(files[0]));
}

void MainEditor::fileDragEnter(const juce::StringArray&, int, int) { waveform.setDragActive(true); }
void MainEditor::fileDragExit(const juce::StringArray&) { waveform.setDragActive(false); }

void MainEditor::filesDropped(const juce::StringArray& files, int, int)
{
    waveform.setDragActive(false);
    if (isInterestedInFileDrag(files)) loadFile(juce::File(files[0]));
}

void MainEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser>("Choose an audio track", model.getSelectedFile(), loader.getWildcardFilter());
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             const auto file = fc.getResult();
                             if (file.existsAsFile()) loadFile(file);
                         });
}

void MainEditor::loadFile(const juce::File& file)
{
    // selectFile() reports a decode failure through the model's error string,
    // which refresh() surfaces in the header - a bad file must never crash here.
    if (model.selectFile(file).wasOk()) waveform.setFile(file);
    refresh();
}

void MainEditor::setTab(Tab tab)
{
    selectedTab = tab;
    for (size_t i = 0; i < tabButtons.size(); ++i) tabButtons[i].setToggleState(static_cast<size_t>(tab) == i, juce::dontSendNotification);
    dashboard.setTab(tab);
    processor.setLastSelectedTab(static_cast<int>(tab));
}

void MainEditor::timerCallback()
{
    progressValue = model.getProgress();
    if (! model.isAnalyzing()) return;

    stageLabel.setText(model.getStage(), juce::dontSendNotification);
    progressPanel.setProgress(model.getStageIndex(), static_cast<float>(progressValue), model.getStage());
    repaint();
}

void MainEditor::changeListenerCallback(juce::ChangeBroadcaster*) { refresh(); }

void MainEditor::refresh()
{
    const auto result = model.getResult();
    const auto metadata = model.getSelectedMetadata();
    dashboard.setResult(result); waveform.setResult(result);
    if (metadata.fileName.isNotEmpty())
        fileLabel.setText(metadata.fileName + Glyphs::dotSeparator() + Formatting::duration(metadata.durationSeconds) + Glyphs::dotSeparator() + Formatting::sampleRate(metadata.sourceSampleRate) + Glyphs::dotSeparator() + juce::String(metadata.channels) + (metadata.channels == 1 ? " channel" : " channels"), juce::dontSendNotification);
    else
        fileLabel.setText("No reference track loaded", juce::dontSendNotification);
    analyzeButton.setEnabled(metadata.fileName.isNotEmpty() && !model.isAnalyzing());
    analyzeButton.setButtonText(model.isAnalyzing() ? "ANALYZING" + Glyphs::ellipsis() : juce::String("ANALYZE TRACK"));
    chooseButton.setEnabled(!model.isAnalyzing());
    statusLabel.setText(model.getError().isNotEmpty() ? "ERROR" : model.isAnalyzing() ? "ANALYZING" : result != nullptr && result->valid ? "COMPLETE" : metadata.fileName.isNotEmpty() ? "READY" : "EMPTY", juce::dontSendNotification);
    errorLabel.setText(model.getError(), juce::dontSendNotification);
    stageLabel.setText(model.isAnalyzing() ? model.getStage() : result != nullptr ? "Analysis complete " + Glyphs::middleDot() + " click waveform to capture a correction time" : juce::String("Drop a file or choose one to begin"), juce::dontSendNotification);
    progressValue = model.getProgress();
    progressBar.setVisible(model.isAnalyzing());
    progressPanel.setVisible(model.isAnalyzing());
    if (model.isAnalyzing())
    {
        progressPanel.setProgress(model.getStageIndex(), static_cast<float>(progressValue), model.getStage());
        progressPanel.toFront(false);
    }

    if (result != nullptr && result->valid)
    {
        // Show the category alongside the number so a low-confidence estimate
        // reads as an estimate, without turning the panel into a warning.
        const auto confidenceText = [](float value, bool corrected)
        {
            return corrected ? juce::String("Set manually")
                             : Formatting::confidence(value) + " confidence " + Glyphs::middleDot() + " " + Formatting::percent(value);
        };
        metrics[0].setMetric("BPM", result->tempo.bpm > 0.0 ? juce::String(result->tempo.bpm, 2) : Glyphs::emDash(),
                             confidenceText(result->tempo.confidence, result->tempo.manuallyCorrected), Colours::accent);
        metrics[0].setConfidence(result->tempo.manuallyCorrected ? 1.0f : result->tempo.confidence);
        metrics[1].setMetric("Key", result->key.name,
                             confidenceText(result->key.confidence, result->key.manuallyCorrected), Colours::accentBlue);
        metrics[1].setConfidence(result->key.manuallyCorrected ? 1.0f : result->key.confidence);
        metrics[2].setMetric("Camelot", result->key.camelot, "Relative: " + result->key.relativeKey, juce::Colour::fromRGB(166, 106, 205));
        metrics[3].setMetric("Energy", Formatting::rating(result->energy.rating), juce::String(result->sections.size()) + " sections " + Glyphs::middleDot() + " " + juce::String(result->phrases.size()) + " phrases", Colours::warning);
    }
    else
    {
        metrics[0].setMetric("BPM", Glyphs::emDash(), "Waiting for analysis", Colours::accent);
        metrics[1].setMetric("Key", Glyphs::emDash(), "Waiting for analysis", Colours::accentBlue);
        metrics[2].setMetric("Camelot", Glyphs::emDash(), "Harmonic mixing code", juce::Colour::fromRGB(166, 106, 205));
        metrics[3].setMetric("Energy", Glyphs::emDash(), "Musical energy profile", Colours::warning);
    }
    repaint();
}
}
