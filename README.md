# Track Analyzer for Mac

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
