#include "Camelot.h"
#include "Glyphs.h"

#include <array>
#include <utility>

namespace trackanalyzer::Camelot
{
namespace
{
constexpr std::array<const char*, 12> sharpNames {
    "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
};

constexpr std::array<const char*, 12> minorCamelot {
    "5A", "12A", "7A", "2A", "9A", "4A", "11A", "6A", "1A", "8A", "3A", "10A"
};

constexpr std::array<const char*, 12> majorCamelot {
    "8B", "3B", "10B", "5B", "12B", "7B", "2B", "9B", "4B", "11B", "6B", "1B"
};

int wrap(int value) { return (value % 12 + 12) % 12; }
}

juce::String fromPitchClass(int pitchClass, bool minor)
{
    if (pitchClass < 0)
        return Glyphs::emDash();
    return minor ? minorCamelot[static_cast<size_t>(wrap(pitchClass))]
                 : majorCamelot[static_cast<size_t>(wrap(pitchClass))];
}

juce::String keyName(int pitchClass, bool minor)
{
    if (pitchClass < 0)
        return "Unknown";
    return juce::String(sharpNames[static_cast<size_t>(wrap(pitchClass))])
           + (minor ? " Minor" : " Major");
}

juce::String relativeKeyName(int pitchClass, bool minor)
{
    return keyName(minor ? wrap(pitchClass + 3) : wrap(pitchClass - 3), !minor);
}

bool parseKeyName(const juce::String& text, int& pitchClass, bool& minor)
{
    auto normalized = text.trim().replaceCharacter(0x266d, 'b').replaceCharacter(0x266f, '#');
    minor = normalized.containsIgnoreCase("minor") || normalized.endsWithIgnoreCase("m");
    auto root = normalized.upToFirstOccurrenceOf(" ", false, false).trim();
    if (root.endsWithIgnoreCase("m"))
        root = root.dropLastCharacters(1);

    for (int pc = 0; pc < 12; ++pc)
        if (root.equalsIgnoreCase(sharpNames[static_cast<size_t>(pc)]))
        {
            pitchClass = pc;
            return true;
        }

    static const std::array<std::pair<const char*, int>, 5> enharmonics {{
        { "DB", 1 }, { "D#", 3 }, { "GB", 6 }, { "G#", 8 }, { "A#", 10 }
    }};
    for (const auto& [name, pc] : enharmonics)
        if (root.equalsIgnoreCase(name))
        {
            pitchClass = pc;
            return true;
        }
    return false;
}

juce::StringArray allKeyNames()
{
    juce::StringArray result;
    for (bool minor : { false, true })
        for (int pc = 0; pc < 12; ++pc)
            result.add(keyName(pc, minor));
    return result;
}
}

