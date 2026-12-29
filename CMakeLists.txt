cmake_minimum_required(VERSION 3.22)

project(TrackAnalyzer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The sources are UTF-8 without a BOM and contain typographic characters
# (em dash, bullet, middle dot) in user-visible strings. Without this, MSVC
# reads them in the system ANSI code page and juce::String - which always
# decodes narrow literals as UTF-8 - renders mojibake in the plug-in UI.
# Clang and GCC already default to UTF-8 for both source and execution.
if (MSVC)
    add_compile_options(/utf-8)
endif()

# ---------------------------------------------------------------------------
# Portability guard: no explicit template arguments on juce::jmin/jmax/jlimit.
#
# juce_dsp declares, in namespace juce:
#     template <typename Type>
#     dsp::SIMDRegister<Type> jmin (dsp::SIMDRegister<Type>, dsp::SIMDRegister<Type>);
#
# Writing juce::jmin<size_t>(a, b) makes the compiler form that overload's
# signature too, which instantiates SIMDRegister<size_t>. On macOS size_t is
# 'unsigned long' while uint64_t is 'unsigned long long', so no
# SIMDNativeOps<size_t> specialisation exists and the build fails hard. Windows
# and Linux both have size_t == uint64_t, so neither platform reproduces it -
# which is exactly how it reached the Mac unnoticed.
#
# Use std::min / std::max (or unqualified juce::jmin with matching argument
# types) instead. This check fails configuration rather than letting the error
# surface one file at a time on the Mac.
file(GLOB_RECURSE TRACK_ANALYZER_PORTABILITY_SOURCES
     "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
     "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
set(TRACK_ANALYZER_BAD_MINMAX "")
foreach(source_file IN LISTS TRACK_ANALYZER_PORTABILITY_SOURCES)
    file(STRINGS "${source_file}" offending_lines REGEX "juce::j(min|max|limit)[ \t]*<")
    foreach(offending_line IN LISTS offending_lines)
        # Ignore the explanatory comments that reference the pattern by name.
        if (NOT offending_line MATCHES "^[ \t]*(//|\\*)")
            file(RELATIVE_PATH relative_path "${CMAKE_CURRENT_SOURCE_DIR}" "${source_file}")
            list(APPEND TRACK_ANALYZER_BAD_MINMAX "  ${relative_path}: ${offending_line}")
        endif()
    endforeach()
endforeach()
if (TRACK_ANALYZER_BAD_MINMAX)
    string(REPLACE ";" "\n" TRACK_ANALYZER_BAD_MINMAX "${TRACK_ANALYZER_BAD_MINMAX}")
    message(FATAL_ERROR
        "Explicit template arguments on juce::jmin/jmax/jlimit are not portable to macOS.\n"
        "Use std::min/std::max instead. Offending lines:\n${TRACK_ANALYZER_BAD_MINMAX}")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

option(TRACK_ANALYZER_BUILD_STANDALONE "Build the standalone development application" ON)
option(TRACK_ANALYZER_BUILD_TESTS "Build Track Analyzer tests" ON)

set(TRACK_ANALYZER_FORMATS VST3)
if (TRACK_ANALYZER_BUILD_STANDALONE)
    list(APPEND TRACK_ANALYZER_FORMATS Standalone)
endif()

juce_add_plugin(TrackAnalyzer
    COMPANY_NAME "Track Analyzer Audio"
    BUNDLE_ID "audio.trackanalyzer.plugin"
    PLUGIN_MANUFACTURER_CODE TrAn
    PLUGIN_CODE TAn1
    FORMATS ${TRACK_ANALYZER_FORMATS}
    PRODUCT_NAME "Track Analyzer"
    VERSION ${PROJECT_VERSION}
    VST3_CATEGORIES Analyzer Fx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE

    # macOS only. The Standalone dev build opens a default audio device, which
    # on Monterey and later means the microphone. Without NSMicrophoneUsageDescription
    # in the Info.plist, macOS terminates the process outright rather than
    # showing a prompt. Track Analyzer never uses live input - analysis is always
    # offline on an imported file - but the plist entry has to exist for the
    # Standalone to launch. Ignored by the VST3 and on Windows.
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Track Analyzer does not record audio. macOS requires this permission because the standalone build opens the default audio device."
)

juce_generate_juce_header(TrackAnalyzer)

target_sources(TrackAnalyzer PRIVATE
    src/PluginProcessor.cpp
    src/PluginProcessor.h
    src/PluginEditor.cpp
    src/PluginEditor.h
    src/analysis/AnalysisEngine.cpp
    src/analysis/AnalysisEngine.h
    src/analysis/AnalysisResult.h
    src/analysis/AudioFileLoader.cpp
    src/analysis/AudioFileLoader.h
    src/analysis/ContentAnalyzer.cpp
    src/analysis/ContentAnalyzer.h
    src/analysis/EnergyAnalyzer.cpp
    src/analysis/EnergyAnalyzer.h
    src/analysis/KeyAnalyzer.cpp
    src/analysis/KeyAnalyzer.h
    src/analysis/LoudnessAnalyzer.cpp
    src/analysis/LoudnessAnalyzer.h
    src/analysis/RemixAnalyzer.cpp
    src/analysis/RemixAnalyzer.h
    src/analysis/RhythmAnalyzer.cpp
    src/analysis/RhythmAnalyzer.h
    src/analysis/SpectralAnalyzer.cpp
    src/analysis/SpectralAnalyzer.h
    src/analysis/StereoAnalyzer.cpp
    src/analysis/StereoAnalyzer.h
    src/analysis/StructureAnalyzer.cpp
    src/analysis/StructureAnalyzer.h
    src/analysis/TempoAnalyzer.cpp
    src/analysis/TempoAnalyzer.h
    src/model/AnalysisSettings.h
    src/model/Section.h
    src/model/TrackAnalysisModel.cpp
    src/model/TrackAnalysisModel.h
    src/ui/AnalysisProgressComponent.cpp
    src/ui/AnalysisProgressComponent.h
    src/ui/LookAndFeel.cpp
    src/ui/LookAndFeel.h
    src/ui/MainEditor.cpp
    src/ui/MainEditor.h
    src/ui/MetricCard.cpp
    src/ui/MetricCard.h
    src/ui/WaveformComponent.cpp
    src/ui/WaveformComponent.h
    src/utility/AudioUtils.cpp
    src/utility/AudioUtils.h
    src/utility/Camelot.cpp
    src/utility/Camelot.h
    src/utility/Formatting.cpp
    src/utility/Formatting.h
    src/utility/Glyphs.h
    src/utility/MathUtils.cpp
    src/utility/MathUtils.h
    src/utility/Serialization.cpp
    src/utility/Serialization.h
)

target_compile_definitions(TrackAnalyzer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(TrackAnalyzer PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if (TRACK_ANALYZER_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(TrackAnalyzerTests PRODUCT_NAME "Track Analyzer Tests")
    juce_generate_juce_header(TrackAnalyzerTests)
    target_sources(TrackAnalyzerTests PRIVATE
        tests/TestMain.cpp
        src/analysis/AnalysisEngine.cpp
        src/analysis/AnalysisEngine.h
        src/analysis/AudioFileLoader.cpp
        src/analysis/AudioFileLoader.h
        src/analysis/ContentAnalyzer.cpp
        src/analysis/ContentAnalyzer.h
        src/analysis/EnergyAnalyzer.cpp
        src/analysis/EnergyAnalyzer.h
        src/analysis/KeyAnalyzer.cpp
        src/analysis/KeyAnalyzer.h
        src/analysis/LoudnessAnalyzer.cpp
        src/analysis/LoudnessAnalyzer.h
        src/analysis/RemixAnalyzer.cpp
        src/analysis/RemixAnalyzer.h
        src/analysis/RhythmAnalyzer.cpp
        src/analysis/RhythmAnalyzer.h
        src/analysis/SpectralAnalyzer.cpp
        src/analysis/SpectralAnalyzer.h
        src/analysis/StereoAnalyzer.cpp
        src/analysis/StereoAnalyzer.h
        src/analysis/StructureAnalyzer.cpp
        src/analysis/StructureAnalyzer.h
        src/analysis/TempoAnalyzer.cpp
        src/analysis/TempoAnalyzer.h
        src/analysis/AnalysisResult.h
        src/model/Section.h
        src/model/AnalysisSettings.h
        src/utility/AudioUtils.cpp
        src/utility/AudioUtils.h
        src/utility/Camelot.cpp
        src/utility/Camelot.h
        src/utility/Formatting.cpp
        src/utility/Formatting.h
        src/utility/Glyphs.h
        src/utility/MathUtils.cpp
        src/utility/MathUtils.h
        src/utility/Serialization.cpp
        src/utility/Serialization.h
    )
    target_compile_definitions(TrackAnalyzerTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(TrackAnalyzerTests PRIVATE
        juce::juce_audio_formats
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )
    add_test(NAME TrackAnalyzerTests COMMAND TrackAnalyzerTests)
endif()
