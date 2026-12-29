# Track Analyzer for Mac

[**Download Track Analyzer 0.1.0 for Mac (.pkg, 4.7 MB)**](https://github.com/jwiley21/TrackAnalyzer-Downloads/releases/download/v0.1.0/TrackAnalyzer-v0.1.0-macOS-Universal.pkg)

This test build includes one VST3 audio effect for Intel and Apple silicon Macs. You'll need Ableton Live or another host that supports VST3 effects. The plug-in analyzes imported audio locally and leaves the audio playing on your track unchanged.

## Install in Ableton Live

1. Quit Live and any other audio apps. If you already copied `Track Analyzer.vst3` into your personal VST3 folder, move that copy outside the folder first.
2. Open the downloaded package and follow the prompts. The installer requires administrator approval and installs `/Library/Audio/Plug-Ins/VST3/Track Analyzer.vst3` for all users.
3. Reopen Live. Under **Plug-ins**, search for **Track Analyzer** and drag it onto an audio track. If it doesn't appear, go to **Settings → Plug-Ins**, enable **Use VST3 Plug-In System Folders**, and click **Rescan**.
4. Drop a song into the plug-in window and click **Analyze Track**. Use **DJ / Remix** to explore suggested mix points.

## If macOS asks for verification

The installer is unsigned and the plug-in is ad-hoc signed. Neither is Apple notarized. If you trust the source and have verified the file, see [Apple's instructions for Privacy & Security](https://support.apple.com/en-us/102445). Stop if macOS reports malware or a damaged file.

## Build checks

The installer passed clean installation, reinstallation and pluginval at strictness level 5 on an Intel Mac running macOS 15.8.3 and an Apple silicon Mac running macOS 26.7.3. These are automated checks. Testing in Ableton Live is still needed.

SHA-256 for the installer

```text
d81f76c0cf76257589a7b794fcdc34f589c4c0f1c588cc65346b128d97c69f17
```

## Source and license

[Track Analyzer source for this release](https://github.com/jwiley21/TrackAnalyzer-Downloads/tree/v0.1.0) · [JUCE 8.0.15 source](https://github.com/jwiley21/TrackAnalyzer-Downloads/releases/download/v0.1.0/JUCE-8.0.15.tar.gz)

The combined VST3 is distributed under the [GNU Affero General Public License v3](https://github.com/jwiley21/TrackAnalyzer-Downloads/blob/v0.1.0/COPYING), without warranty. Track Analyzer's own source is also available under the [MIT license](https://github.com/jwiley21/TrackAnalyzer-Downloads/blob/v0.1.0/LICENSE). See the [third-party notices](https://github.com/jwiley21/TrackAnalyzer-Downloads/blob/v0.1.0/LICENSE_NOTICES.md) and JUCE source for additional notices.

### Build on a Mac

Install Xcode or the Xcode Command Line Tools, CMake 3.22 or newer, Ninja, Python 3 and Git. From the source directory run the following commands. CMake fetches JUCE 8.0.15. To use the release archive instead, extract it first and add `-DFETCHCONTENT_SOURCE_DIR_JUCE=/absolute/path/to/extracted/JUCE` to the configure command.

```bash
cmake -S . -B build/macos -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15 \
  -DTRACK_ANALYZER_BUILD_STANDALONE=OFF \
  -DTRACK_ANALYZER_BUILD_TESTS=ON
cmake --build build/macos --parallel 3 --target TrackAnalyzer_VST3 TrackAnalyzerTests
ctest --test-dir build/macos -C Release --output-on-failure
bash scripts/package-macos.sh
bash scripts/build-macos-pkg.sh
```

The installer is written to `dist/`. The workflows in `.github/workflows/` include the additional architecture and installation checks.
