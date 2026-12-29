#include "PluginProcessor.h"
#include "PluginEditor.h"

TrackAnalyzerAudioProcessor::TrackAnalyzerAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
}

void TrackAnalyzerAudioProcessor::prepareToPlay(double, int) {}
void TrackAnalyzerAudioProcessor::releaseResources() {}

bool TrackAnalyzerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();
    return input == output && (output == juce::AudioChannelSet::mono()
                                || output == juce::AudioChannelSet::stereo());
}

void TrackAnalyzerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (auto channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());
    // Deliberately transparent: imported reference audio is analyzed off the audio thread.
}

void TrackAnalyzerAudioProcessor::processBlock(juce::AudioBuffer<double>& buffer,
                                               juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (auto channel = getTotalNumInputChannels(); channel < getTotalNumOutputChannels(); ++channel)
        buffer.clear(channel, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* TrackAnalyzerAudioProcessor::createEditor()
{
    return new TrackAnalyzerAudioProcessorEditor(*this);
}

void TrackAnalyzerAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    if (const auto xml = model.createState(lastSelectedTab.load()).createXml())
        copyXmlToBinary(*xml, destination);
}

void TrackAnalyzerAudioProcessor::setStateInformation(const void* data, int size)
{
    if (const auto xml = getXmlFromBinary(data, size))
        lastSelectedTab.store(model.restoreState(juce::ValueTree::fromXml(*xml)));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TrackAnalyzerAudioProcessor();
}
