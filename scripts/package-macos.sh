#!/usr/bin/env bash
# Produce the ZIP that is sent to a non-developer tester.
# Run scripts/build-macos.sh first.
#
# Written for the bash 3.2 that ships with macOS.
set -euo pipefail

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "This script must be run on macOS (it uses ditto and codesign)." >&2
    exit 1
fi

project_root="$(cd "$(dirname "$0")/.." && pwd)"
plugin="$project_root/build/macos/TrackAnalyzer_artefacts/Release/VST3/Track Analyzer.vst3"
output_directory="$project_root/dist"

version="$(sed -n 's/^project(TrackAnalyzer VERSION \([0-9.]*\).*/\1/p' "$project_root/CMakeLists.txt" | head -n 1)"
version="${version:-0.1.0}"
output="$output_directory/TrackAnalyzer-v${version}-macOS.zip"

if [[ ! -d "$plugin" ]]; then
    echo "VST3 not found at:" >&2
    echo "  $plugin" >&2
    echo "Run scripts/build-macos.sh first." >&2
    exit 1
fi

# Package the whole .vst3 bundle, never just the inner Mach-O binary.
if [[ ! -f "$plugin/Contents/MacOS/Track Analyzer" ]]; then
    echo "The bundle at $plugin has no Contents/MacOS binary - refusing to ship it." >&2
    exit 1
fi

staging="$(mktemp -d "${TMPDIR:-/tmp}/track-analyzer-package.XXXXXX")"
trap 'rm -rf "$staging"' EXIT
mkdir -p "$output_directory"
rm -f "$output"

ditto "$plugin" "$staging/Track Analyzer.vst3"

# Ad-hoc signature only. This is enough for a private tester on their own Mac.
# It is NOT Apple Developer ID signing and NOT notarization - public
# distribution requires both. See TRACK_ANALYZER_BUILD_REPORT.md.
codesign --force --deep --sign - "$staging/Track Analyzer.vst3"
codesign --verify --deep --strict "$staging/Track Analyzer.vst3"

cp "$project_root/TESTER_INSTALL.txt" "$staging/INSTALL.txt"
(cd "$staging" && ditto -c -k --sequesterRsrc . "$output")

echo "Created $output"
echo -n "Size: "; du -h "$output" | cut -f1
echo -n "Architectures: "; lipo -info "$plugin/Contents/MacOS/Track Analyzer" 2>/dev/null || echo "(lipo unavailable)"
