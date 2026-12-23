# Magnetic Echo 3

A tape-style stereo delay plugin by **KM Audio Lab**, for macOS (Audio Unit and VST3) and Windows (VST3).

Version 1.0.1-beta.1, build 1004 on both platforms. This is a beta.

- Three transport types: Fixed (tape speed sets the time), Multi (two playback heads) and Single (a moving head, plus Sound on Sound looping)
- Nine machine/mode combinations and fourteen factory presets
- Wow and flutter, tape age, crinkle, bias and low-end contour controls
- Spring reverb
- Host sync, tap tempo, trails and infinite repeats
- Mono, mono-to-stereo and stereo operation

## Downloads

| Platform | Format | Release file |
|---|---|---|
| macOS 14 or later, Apple Silicon | AU, VST3 | `km-audio-lab-magnetic-echo-3-1.0.1-beta.1-macos-arm64-au-vst3.zip` |
| Windows x64 | VST3 | `km-audio-lab-magnetic-echo-3-1.0.1-beta.1-windows-x64-vst3.zip` |
| Complete source | | `km-audio-lab-magnetic-echo-3-1.0.1-beta.1-source-build1004.tar.gz` |

Check downloads against `SHA256SUMS` from the same release. See [INSTALL.md](INSTALL.md) for installation.

The Mac plugins are signed by Klemmer Services LLC and notarized by Apple. The Windows plugin is **unsigned**, so Windows may warn about an unknown publisher. If you would rather not run a download, [build from source](BUILD.md).

## What has been tested

All results are for build 1004.

| Automated tests | macOS | Windows |
|---|---|---|
| Build and portable DSP tests | Pass | Pass |
| Audio Unit validation (`auval`) | Pass, with a note about MIDI below | Not applicable |
| VST3 host tests | Pass | Pass |
| 21 VST3 renders compared with earlier development builds on the same platform | Identical | Identical |
| 14 factory preset files loaded, all values compared | Pass, using files exported on Windows | Pass, using files exported on Windows and on a Mac |
| Loading, recall, automation and rendering in REAPER 7.84 | Not run | Pass |

| Manual checks in a DAW (versions not recorded) | Result |
|---|---|
| macOS Audio Unit, Ableton Live | 13 of 13 passed |
| macOS VST3, Ableton Live | 13 of 13 passed |
| Windows VST3, Ableton Live | 13 of 13 passed |
| Windows VST3, REAPER | 13 of 13 passed |

The Mac and Windows audio outputs were each compared with their own earlier builds, not with each other.

## Known limitations

- The Mac build needs macOS 14 or later on Apple Silicon. It has only been tested on macOS 26.5.2, not on macOS 14 or 15. There is no Intel Mac build.
- The Windows build needs the Microsoft Visual C++ 2015-2022 x64 runtime. It has only been tested on Windows 11.
- The Audio Unit accepts MIDI but is registered as a normal effect (`aufx`), so some hosts may not route MIDI to it.
- Hosts show the version as 1.0.1. The beta label appears in the plugin window. Windows file properties do not show the build number.
- Settings saved with the earliest development builds are not restored by this version.
- In automated mouse tests of the Mac build before signing, 2 of 881 preset choices went wrong: one in the VST3 selected the neighboring preset, and one in the Audio Unit kept the previous preset. The causes were not established. All 420 clock division choices were correct. The mouse tests were not repeated on the signed plugins. Later manual checks in Ableton Live, with at least 40 preset changes in each Mac format, passed.
- Neither build has been tested on a clean computer without development tools. Memory allocation during audio processing has not been measured on either platform.
- There is no AAX, CLAP, Linux or standalone version.

## Source code

The JUCE 9.0.1 framework archive (about 24 MB) is not stored in the Git repository; [BUILD.md](BUILD.md) shows how to fetch the exact file.

For the complete corresponding source of the released plugins, use the `source-build1004` release file. It holds the same files as the repository, plus JUCE. GitHub's automatic "Source code" downloads do not include it. It is the source for both platforms.

## AI-assisted development

Magnetic Echo 3 was developed with help from AI assistants, including OpenAI Codex and Anthropic's Claude, for code, testing and documentation. KM Audio Lab directed the work, carried out the manual DAW checks and is responsible for the result.

## License and credits

The KM Audio Lab code is licensed under [AGPL-3.0-only](LICENSE). Other parts keep their own licenses:

- **NULL JSFX** by Christos Koulaxizis, MIT: tape filter, saturation and spring reverb components
- **JUCE 9.0.1**, used under its AGPLv3 option, with its bundled libraries and SDKs under their own terms
- The optional VST3 test host, GPL-3.0-or-later

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [LICENSE_AND_PROVENANCE.md](LICENSE_AND_PROVENANCE.md).

Magnetic Echo 3 is an independent project inspired by classic tape echoes. It is not affiliated with or endorsed by any hardware manufacturer, and it does not claim to reproduce any product exactly.
