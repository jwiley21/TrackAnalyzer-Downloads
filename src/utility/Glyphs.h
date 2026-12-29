#pragma once

#include <JuceHeader.h>

namespace trackanalyzer::Glyphs
{
/*
    Typographic characters used in the UI.

    These exist because juce::String(const char*) decodes its argument as
    ASCII/Latin-1, not UTF-8 - JUCE requires CharPointer_UTF8 for anything above
    U+007F. Writing "—" directly in a string literal therefore produces three
    junk code points (U+00E2, U+0080, U+0094) and renders as mojibake, which is
    exactly what the summary cards used to show instead of an em dash.

    The bytes are written as hex escapes rather than as literal characters so the
    result does not depend on the source file's encoding or on the compiler's
    source/execution charset either.
*/
inline juce::String emDash()    { return juce::String(juce::CharPointer_UTF8("\xe2\x80\x94")); } // U+2014
inline juce::String enDash()    { return juce::String(juce::CharPointer_UTF8("\xe2\x80\x93")); } // U+2013
inline juce::String bullet()    { return juce::String(juce::CharPointer_UTF8("\xe2\x80\xa2")); } // U+2022
inline juce::String middleDot() { return juce::String(juce::CharPointer_UTF8("\xc2\xb7")); }     // U+00B7
inline juce::String ellipsis()  { return juce::String(juce::CharPointer_UTF8("\xe2\x80\xa6")); } // U+2026

/** " – " - an en dash with spaces, for time ranges. */
inline juce::String rangeSeparator() { return " " + enDash() + " "; }

/** "   ·   " - a spaced middle dot, for inline metadata lists. */
inline juce::String dotSeparator() { return "   " + middleDot() + "   "; }
}
