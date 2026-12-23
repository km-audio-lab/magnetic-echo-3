# Magnetic Echo 3 1.0.1-beta.1

Tape-style stereo delay with Fixed, Multi and Single modes, spring reverb and fourteen factory presets. Build 1004 on both platforms. This is a beta.

## Files

- **macOS** (Apple Silicon, macOS 14 or later): AU and VST3. Signed by Klemmer Services LLC and notarized by Apple.
- **Windows** x64: VST3. **Unsigned**. Needs the Microsoft Visual C++ 2015-2022 x64 runtime.
- **Complete source**: `source-build1004.tar.gz`, including the exact JUCE 9.0.1 archive. GitHub's automatic "Source code" downloads do not include JUCE.
- **SHA256SUMS**: checksums for the three files above.

Windows may warn about an unknown publisher. Follow the installation instructions, and do not turn off your system's security features.

## Testing so far

All results are for build 1004.

- On each platform, 21 VST3 renders are identical to earlier development builds for that platform.
- On macOS, the portable DSP tests, the VST3 and Audio Unit host tests, and `auval` pass.
- On Windows, the portable DSP tests, the VST3 host tests and an automated check in REAPER 7.84 pass.
- The 14 factory preset files load with matching values on both platforms (VST3), including Windows files on the Mac.
- Manual checks: 13 of 13 passed in each of these: Mac Audio Unit in Ableton Live, Mac VST3 in Ableton Live, Windows VST3 in Ableton Live, and Windows VST3 in REAPER. The DAW versions were not recorded.

## Known limitations

- The Mac plugins have only been tested on macOS 26.5.2, not on macOS 14 or 15. The Windows plugin has only been tested on Windows 11.
- In automated mouse tests of the Mac build before signing, 2 of 881 preset choices went wrong: one in the VST3 selected the neighboring preset, and one in the Audio Unit kept the previous preset. The causes were not established. All 420 clock division choices were correct. The mouse tests were not repeated on the signed plugins. Later manual checks in Ableton Live, with at least 40 preset changes in each Mac format, passed.
- Neither build has been tested on a clean computer without development tools. Memory allocation during audio processing has not been measured.
- No Intel Mac, AAX, CLAP, Linux or standalone version.
- Some hosts may not route MIDI to the Audio Unit, because it is registered as a normal effect.
- Hosts show version 1.0.1 without the beta label. Windows file properties do not show the build number.
- Settings saved with the earliest development builds are not restored by this version.

## Credits

Includes NULL JSFX by Christos Koulaxizis (MIT) and JUCE 9.0.1 (AGPLv3 option). THIRD_PARTY_NOTICES.md lists all components. KM Audio Lab code is AGPL-3.0-only. This is an independent project, not affiliated with or endorsed by any hardware manufacturer.
