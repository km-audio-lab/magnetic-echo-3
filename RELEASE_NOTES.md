# Magnetic Echo 3 1.0.1

Tape-style stereo delay with Fixed, Multi and Single modes, spring reverb and fourteen factory presets. Build 1005 on both platforms.

## Files

- **macOS** (Apple Silicon, macOS 14 or later): AU and VST3. Signed by Klemmer Services LLC and notarized by Apple.
- **Windows** x64: VST3. **Unsigned**. Needs the Microsoft Visual C++ 2015-2022 x64 runtime.
- **Complete source**: `source-build1005.tar.gz`, including the exact JUCE 9.0.1 archive. GitHub's automatic "Source code" downloads do not include JUCE.
- **SHA256SUMS**: checksums for the three files above.

Windows may warn about an unknown publisher. Follow the installation instructions, and do not turn off your system's security features.

## Changes since 1.0.1-beta.1

The plugin window now shows 1.0.1. The DSP, parameters, factory presets and plugin identities are the same, so projects and presets saved with the beta should keep working. This version replaces the beta: install it over the old one.

## Testing

Results for build 1005:

- On macOS, the portable DSP tests and the VST3 and Audio Unit host tests pass. 21 VST3 renders, and 14 Audio Unit presets at 48 and 96 kHz, are identical to 1.0.1-beta.1.
- On macOS, settings saved in the beta load in 1.0.1 unchanged, and the reverse. No choice was lost in 1,350 simulated menu and keyboard selections.
- On Windows, the portable DSP tests and the VST3 host tests pass, and 21 VST3 renders are identical to 1.0.1-beta.1. Settings saved in the beta load in 1.0.1 unchanged, and the reverse. No choice was lost in 465 simulated menu and keyboard selections.
- VST3 presets exported on the Mac load on Windows, and the reverse. All values match; levels differ by at most 0.000001 dB.
- Not repeated for build 1005: `auval`, REAPER, and manual checks in a DAW. These passed with 1.0.1-beta.1.

## Known limitations

- The Mac plugins have only been tested on macOS 26.5.2, not on macOS 14 or 15. The Windows plugin has only been tested on Windows 11.
- In automated mouse tests of 1.0.1-beta.1 on the Mac, before signing, 2 of 881 preset choices went wrong: one in the VST3 selected the neighboring preset, and one in the Audio Unit kept the previous preset. The causes were not established. All 420 clock division choices were correct. Later manual checks of the beta in Ableton Live, with at least 40 preset changes in each Mac format, passed. The menu code is the same in 1.0.1, and the mouse tests were not repeated.
- Neither build has been tested on a clean computer without development tools. Memory allocation during audio processing has not been measured.
- No Intel Mac, AAX, CLAP, Linux or standalone version.
- Some hosts may not route MIDI to the Audio Unit, because it is registered as a normal effect.
- The plugin window, hosts and Windows file properties show version 1.0.1, not the build number.
- Settings saved with the earliest development builds are not restored by this version.

## Credits

Includes NULL JSFX by Christos Koulaxizis (MIT) and JUCE 9.0.1 (AGPLv3 option). THIRD_PARTY_NOTICES.md lists all components. KM Audio Lab code is AGPL-3.0-only. This is an independent project, not affiliated with or endorsed by any hardware manufacturer.
