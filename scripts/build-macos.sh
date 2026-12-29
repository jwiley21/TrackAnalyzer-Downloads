#!/usr/bin/env bash
# Build the macOS VST3 (and the test binary) from a fresh clone.
#
#   ./scripts/build-macos.sh              # native architecture only
#   ./scripts/build-macos.sh --universal  # x86_64 + arm64 fat binary
#
# Requires CMake 3.22+, Git, and either full Xcode or the Xcode Command Line
# Tools. Full Xcode is preferred (the Xcode generator is used when available);
# otherwise the script falls back to Ninja or Unix Makefiles, which produce the
# plug-in at the same path.
#
# Written for the bash 3.2 that ships with macOS - no associative arrays, no
# mapfile, no ${var,,}.
set -euo pipefail

project_root="$(cd "$(dirname "$0")/.." && pwd)"
build_directory="$project_root/build/macos"
architectures=""

case "${1:-}" in
    "")
        ;;
    --universal)
        architectures="x86_64;arm64"
        ;;
    *)
        echo "Usage: $0 [--universal]" >&2
        exit 2
        ;;
esac

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "This script must be run on macOS." >&2
    exit 1
fi

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake was not found on PATH." >&2
    echo "Install it from https://cmake.org/download/ or with 'brew install cmake'," >&2
    echo "then make sure 'cmake --version' works in a new terminal." >&2
    exit 1
fi

if ! xcrun --find clang >/dev/null 2>&1; then
    echo "No C++ toolchain found. Run 'xcode-select --install' and try again." >&2
    exit 1
fi

# The Xcode generator needs a full Xcode installation, not just the Command Line
# Tools. Detect that here rather than failing several minutes into a build.
generator="Unix Makefiles"
if xcodebuild -version >/dev/null 2>&1 && [[ "$(xcode-select -p 2>/dev/null)" != "/Library/Developer/CommandLineTools" ]]; then
    generator="Xcode"
elif command -v ninja >/dev/null 2>&1; then
    generator="Ninja"
fi

# Bound parallelism by installed RAM, not just core count. Each JUCE translation
# unit can need about a gigabyte at -O3, and the reference development machine is
# an 8 GB iMac - letting make -j spawn one job per core swaps it to death or gets
# the compiler killed by the OOM reaper.
cores="$(sysctl -n hw.ncpu 2>/dev/null || echo 2)"
memory_gb=$(( $(sysctl -n hw.memsize 2>/dev/null || echo 4294967296) / 1073741824 ))
jobs=$(( memory_gb / 3 ))
if [[ "$jobs" -lt 1 ]]; then jobs=1; fi
if [[ "$jobs" -gt "$cores" ]]; then jobs="$cores"; fi

echo "Generator     : $generator"
echo "Architectures : ${architectures:-native ($(uname -m))}"
echo "Parallel jobs : $jobs  (${cores} cores, ${memory_gb} GB RAM)"

configure_args=(
    -S "$project_root"
    -B "$build_directory"
    -G "$generator"
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15
    -DTRACK_ANALYZER_BUILD_STANDALONE=ON
    -DTRACK_ANALYZER_BUILD_TESTS=ON
)
if [[ -n "$architectures" ]]; then
    configure_args+=(-DCMAKE_OSX_ARCHITECTURES="$architectures")
fi

cmake "${configure_args[@]}"
cmake --build "$build_directory" --config Release --parallel "$jobs" \
      --target TrackAnalyzer_VST3 TrackAnalyzerTests
ctest --test-dir "$build_directory" -C Release --output-on-failure

plugin="$build_directory/TrackAnalyzer_artefacts/Release/VST3/Track Analyzer.vst3"
binary="$plugin/Contents/MacOS/Track Analyzer"

if [[ ! -d "$plugin" ]]; then
    echo "Build reported success but the VST3 bundle is missing at:" >&2
    echo "  $plugin" >&2
    exit 1
fi

echo
echo "Built: $plugin"
if [[ -f "$binary" ]]; then
    echo -n "Architectures: "
    lipo -info "$binary" 2>/dev/null || echo "(lipo unavailable)"
else
    echo "Warning: no Mach-O binary inside the bundle - the host will not load it." >&2
fi
