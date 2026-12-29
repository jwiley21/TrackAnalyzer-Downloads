#pragma once

#include <JuceHeader.h>

namespace trackanalyzer::Camelot
{
juce::String fromPitchClass(int pitchClass, bool minor);
juce::String keyName(int pitchClass, bool minor);
juce::String relativeKeyName(int pitchClass, bool minor);
bool parseKeyName(const juce::String& text, int& pitchClass, bool& minor);
juce::StringArray allKeyNames();
}

