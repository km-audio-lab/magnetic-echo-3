# Magnetic Echo 3

Tape-style stereo delay with spring reverb and 14 factory presets by KM Audio Lab.

**Version 1.0.1**

[![Download for Mac (Apple Silicon  /  AU + VST3)](docs/images/download-mac.svg)](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/km-audio-lab-magnetic-echo-3-1.0.1-macos-arm64-au-vst3.zip)
[![Download for Windows (Windows x64  /  VST3)](docs/images/download-windows.svg)](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/km-audio-lab-magnetic-echo-3-1.0.1-windows-x64-vst3.zip)

Direct links: [Mac ZIP](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/km-audio-lab-magnetic-echo-3-1.0.1-macos-arm64-au-vst3.zip) · [Windows ZIP](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/km-audio-lab-magnetic-echo-3-1.0.1-windows-x64-vst3.zip)

Mac requires Apple Silicon and macOS 14 or later. The Windows build is unsigned and requires the Microsoft Visual C++ 2015–2022 x64 runtime.

[Installation](INSTALL.md) · [Release notes and all downloads](https://github.com/km-audio-lab/magnetic-echo-3/releases/tag/v1.0.1) · [Checksums](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/SHA256SUMS)

![Magnetic Echo 3 plugin showing its tape controls and preset menu](docs/images/magnetic-echo-3.png)

## Features

- Three transport types: Fixed (tape speed sets the time), Multi (two playback heads) and Single (a moving head, plus Sound on Sound looping)
- Nine machine/mode combinations and fourteen factory presets
- Wow and flutter, tape age, crinkle, bias and low-end contour controls
- Spring reverb
- Host sync, tap tempo, trails and infinite repeats
- Mono, mono-to-stereo and stereo operation

## Downloads

| Platform | Format | File |
|---|---|---|
| macOS 14 or later, Apple Silicon | AU, VST3 | [km-audio-lab-magnetic-echo-3-1.0.1-macos-arm64-au-vst3.zip](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/km-audio-lab-magnetic-echo-3-1.0.1-macos-arm64-au-vst3.zip) |
| Windows x64 | VST3 | [km-audio-lab-magnetic-echo-3-1.0.1-windows-x64-vst3.zip](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/km-audio-lab-magnetic-echo-3-1.0.1-windows-x64-vst3.zip) |
| Complete source | | [km-audio-lab-magnetic-echo-3-1.0.1-source-build1005.tar.gz](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/km-audio-lab-magnetic-echo-3-1.0.1-source-build1005.tar.gz) |
| Checksums | | [SHA256SUMS](https://github.com/km-audio-lab/magnetic-echo-3/releases/download/v1.0.1/SHA256SUMS) |

Check downloads against `SHA256SUMS` from the same release. See [INSTALL.md](INSTALL.md) for installation.

The Mac plugins are signed by Klemmer Services LLC and notarized by Apple. The Windows plugin is **unsigned**, so Windows may warn about an unknown publisher. If you would rather not run a download, [build from source](BUILD.md).

## What has been tested

Version 1.0.1 (build 1005) has the same DSP, parameters, presets and plugin identities as 1.0.1-beta.1 (build 1004). Settings saved with either load in the other.

| Automated tests of build 1005 | macOS | Windows |
|---|---|---|
| Build and portable DSP tests | Pass | Pass |
| VST3 host tests | Pass | Pass |
| Audio Unit host tests | Pass | Not applicable |
| 21 VST3 renders compared with 1.0.1-beta.1 on the same platform | Identical | Identical |
| 14 Audio Unit presets at 48 and 96 kHz compared with 1.0.1-beta.1 | Identical | Not applicable |
| Settings saved in 1.0.1-beta.1 load in 1.0.1, and the reverse | Pass | Pass |
| Preset and clock division menus, by simulated menu choices and keys | Pass, none lost in 1,350 | Pass, none lost in 465 |
| 14 factory preset files, all values compared | Pass | Pass |
| 14 VST3 presets exported on the other platform, all values compared | Pass | Pass |

Not repeated for build 1005: `auval`, REAPER, and manual checks in a DAW. For 1.0.1-beta.1, `auval` passed, an automated REAPER 7.84 check passed on Windows, and 13 of 13 manual checks passed in each of these: Mac Audio Unit, Mac VST3 and Windows VST3 in Ableton Live, and Windows VST3 in REAPER (DAW versions not recorded).

The Mac and Windows audio outputs were each compared with their own earlier builds, not with each other.

## Known limitations

- The Mac build needs macOS 14 or later on Apple Silicon. It has only been tested on macOS 26.5.2, not on macOS 14 or 15. There is no Intel Mac build.
- The Windows build needs the Microsoft Visual C++ 2015-2022 x64 runtime. It has only been tested on Windows 11.
- The Audio Unit accepts MIDI but is registered as a normal effect (`aufx`), so some hosts may not route MIDI to it.
- The plugin window, hosts and Windows file properties show version 1.0.1, not the build number.
- Settings saved with the earliest development builds are not restored by this version.
- In automated mouse tests of 1.0.1-beta.1 on the Mac, before signing, 2 of 881 preset choices went wrong: one in the VST3 selected the neighboring preset, and one in the Audio Unit kept the previous preset. The causes were not established. All 420 clock division choices were correct. Later manual checks of the beta in Ableton Live, with at least 40 preset changes in each Mac format, passed. The menu code is the same in 1.0.1, and the mouse tests were not repeated.
- Neither build has been tested on a clean computer without development tools. Memory allocation during audio processing has not been measured on either platform.
- There is no AAX, CLAP, Linux or standalone version.

## Source code

The JUCE 9.0.1 framework archive (about 24 MB) is not stored in the Git repository; [BUILD.md](BUILD.md) shows how to fetch the exact file.

For the complete corresponding source of the released plugins, use the `source-build1005` release file. It holds the same files as the repository, plus JUCE. GitHub's automatic "Source code" downloads do not include it. It is the source for both platforms.

## AI-assisted development

Magnetic Echo 3 was developed with help from AI assistants, including OpenAI Codex and Anthropic's Claude, for code, testing and documentation. KM Audio Lab directed the work, carried out the manual DAW checks and is responsible for the result.

## License and credits

The KM Audio Lab code is licensed under [AGPL-3.0-only](LICENSE). Other parts keep their own licenses:

- **NULL JSFX** by Christos Koulaxizis, MIT: tape filter, saturation and spring reverb components
- **JUCE 9.0.1**, used under its AGPLv3 option, with its bundled libraries and SDKs under their own terms
- The optional VST3 test host, GPL-3.0-or-later

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [LICENSE_AND_PROVENANCE.md](LICENSE_AND_PROVENANCE.md).

Magnetic Echo 3 is an independent project inspired by classic tape echoes. It is not affiliated with or endorsed by any hardware manufacturer, and it does not claim to reproduce any product exactly.
