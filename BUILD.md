# Building Magnetic Echo 3

You can build from the complete source archive in the release, which already includes JUCE, or from this repository after fetching JUCE once.

## 1. Fetch JUCE (repository only)

The build needs the exact JUCE 9.0.1 archive at `source/framework/JUCE-9.0.1.tar.gz`. Run this from the repository root.

macOS:

```sh
curl -fL -o source/framework/JUCE-9.0.1.tar.gz https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.1.tar.gz
```

Windows PowerShell:

```powershell
Invoke-WebRequest -Uri https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.1.tar.gz -OutFile source\framework\JUCE-9.0.1.tar.gz
```

Its SHA-256 must be:

```text
3d8561ee685592513eb546b10d10dc078ae857644e18aeb1e1b4c1f1758492eb
```

The build checks this and stops if it differs. If the download ever stops matching, take the file from the complete source archive in the release instead.

To check it together with the vendored NULL JSFX files:

```sh
python3 source/tools/verify_sources.py
```

## 2. Build

Use a new output directory each time. Neither script installs anything.

### macOS (Apple Silicon)

Needs the Xcode Command Line Tools, CMake 3.22 or later and Python 3.

```sh
bash source/tools/build_macos_arm64.sh "$PWD/build-macos-arm64"
```

The plugins are written to `build-macos-arm64/MagneticEcho3_artefacts/Release/`, in `AU` and `VST3`. The script does not apply a final signature. To sign for your own use:

```sh
codesign --force --sign - "build-macos-arm64/MagneticEcho3_artefacts/Release/AU/Magnetic Echo 3.component"
codesign --force --sign - "build-macos-arm64/MagneticEcho3_artefacts/Release/VST3/Magnetic Echo 3.vst3"
```

After installing the Audio Unit you can validate it with `auval -v aufx MEa3 Kmal`.

### Windows x64

Needs Visual Studio 2022 with the C++ tools, CMake 3.22 or later and Python 3 available as `python`.

```powershell
.\source\tools\build_windows_x64.ps1 -OutputDirectory build-windows-x64
```

The plugin is written to `build-windows-x64\MagneticEcho3_artefacts\Release\VST3\`.

## Notes

- The Mac build targets macOS 14.0, set in `source/CMakeLists.txt`. The build script checks that the finished plugins match.
- Both scripts run the portable DSP tests after building.
- Keep the floating-point settings in `CMakeLists.txt` (`-ffp-contract=off` or `/fp:precise`); they affect the DSP results.
- The released Mac plugins were built with AppleClang 21.0.0, the macOS 26.5 SDK and CMake 4.5.1. The Windows plugin was built with MSVC 19.44.35230 and Windows SDK 10.0.26100.0. Both are build 1004. A rebuild may not be byte-identical.
- When the Windows plugin was built, `source/tools/finalize_bundle_metadata.py` still had the previous build number. Only the Mac build runs that script. Apart from that script, only documentation and `SOURCE_MANIFEST.sha256` have changed since either build.
- The Linux and native Mac test hosts under `source/tests` are optional.
