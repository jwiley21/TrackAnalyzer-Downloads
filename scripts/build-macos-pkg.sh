#!/bin/bash
# Wrap the signed tester ZIP without modifying the VST3 inside.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(sed -n 's/^project(TrackAnalyzer VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
archive="dist/TrackAnalyzer-v$version-macOS.zip"
pkg="dist/TrackAnalyzer-v$version-macOS-Universal.pkg"
receipt=audio.trackanalyzer.plugin.pkg.vst3
name="Track Analyzer.vst3"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/root" "$work/resources"
ditto -x -k "$archive" "$work/source"
bundle="$work/root/$name"
ditto "$work/source/$name" "$bundle"
info="$bundle/Contents/Info.plist"
test "$(plutil -extract CFBundleIdentifier raw "$info")" = audio.trackanalyzer.plugin
test "$(plutil -extract CFBundleShortVersionString raw "$info")" = "$version"
binary="$bundle/Contents/MacOS/Track Analyzer"
test -x "$binary"
lipo "$binary" -verify_arch arm64 x86_64
codesign --verify --strict --all-architectures --verbose=2 "$bundle"

# Always install to the system VST3 folder, even if another copy is in Downloads.
pkgbuild --analyze --root "$work/root" "$work/components.plist"
python3 - "$work/components.plist" <<'PY'
import plistlib, sys
from pathlib import Path
path = Path(sys.argv[1])
components = plistlib.loads(path.read_bytes())
for component in components:
    component["BundleIsRelocatable"] = False
    component["BundleOverwriteAction"] = "upgrade"
path.write_bytes(plistlib.dumps(components))
PY
pkgbuild --root "$work/root" --component-plist "$work/components.plist" \
    --identifier "$receipt" --version "$version" --ownership recommended \
    --install-location /Library/Audio/Plug-Ins/VST3 "$work/VST3.pkg"

cat > "$work/distribution.xml" <<XML
<installer-gui-script minSpecVersion="2">
  <title>Track Analyzer v$version</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
  <volume-check><allowed-os-versions><os-version min="10.15"/></allowed-os-versions></volume-check>
  <welcome file="welcome.html"/>
  <conclusion file="finish.html"/>
  <choices-outline><line choice="vst3"/></choices-outline>
  <choice id="vst3" visible="false" title="Track Analyzer VST3"><pkg-ref id="$receipt"/></choice>
  <pkg-ref id="$receipt" version="$version">VST3.pkg</pkg-ref>
</installer-gui-script>
XML
cat > "$work/resources/welcome.html" <<HTML
<html><body style="font: 14px Helvetica">
<h2>Track Analyzer v$version</h2>
<p><b>Quit Ableton Live and other audio apps before continuing.</b></p>
<p>This installs one VST3 audio effect for all users in
<code>/Library/Audio/Plug-Ins/VST3/</code>. An earlier copy at this location will be replaced.</p>
<p>If you previously installed Track Analyzer manually, move that copy out of
your personal VST3 folder to avoid duplicates.</p>
<p>Intel and Apple silicon &middot; Test build</p>
</body></html>
HTML
cat > "$work/resources/finish.html" <<HTML
<html><body style="font: 14px Helvetica">
<h2>Try Track Analyzer in Ableton Live</h2>
<p>Open Live, search for <b>Track Analyzer</b> under <b>Plug-ins</b>
and drag it onto an audio track.</p>
<p>Drop a song into the plug-in window and click <b>Analyze Track</b>.</p>
<p>If the effect is missing, open Settings or Preferences &rarr; Plug-Ins,
enable <b>Use VST3 Plug-In System Folders</b> and click <b>Rescan</b>.</p>
</body></html>
HTML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" \
    --package-path "$work" --version "$version" --identifier "$receipt" "$pkg"
pkgutil --expand-full "$pkg" "$work/expanded"
diff -r "$work/root" "$work/expanded/VST3.pkg/Payload"
shasum -a 256 "$pkg"
