# Installing Magnetic Echo 3

Download the ZIP for your platform and `SHA256SUMS` from the same release.

If you have 1.0.1-beta.1, copy the new plugin over it. Your projects and presets should keep working.

## macOS

Requires an Apple Silicon Mac with macOS 14 or later.

1. In Terminal, run `shasum -a 256` on the ZIP and compare the result with `SHA256SUMS`.
2. Close your DAW and unzip the download.
3. Copy the plugins you want:
   - `AU/Magnetic Echo 3.component` to `~/Library/Audio/Plug-Ins/Components/`
   - `VST3/Magnetic Echo 3.vst3` to `~/Library/Audio/Plug-Ins/VST3/`
4. Open the DAW and rescan plugins. Look for Magnetic Echo 3 under KM Audio Lab.

The Mac plugins are signed by Klemmer Services LLC and notarized by Apple. macOS may still ask you to confirm the first time. If it reports that a plugin is damaged or from an unidentified developer, do not override the warning: download it again and check the checksum.

To uninstall, close the DAW and delete the two items you copied.

## Windows

Requires 64-bit Windows, a 64-bit VST3 host and the [Microsoft Visual C++ 2015-2022 x64 Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe). Tested on Windows 11 only.

1. In PowerShell, run `Get-FileHash` on the ZIP and compare the result with `SHA256SUMS`.
2. Close your DAW and unzip the download.
3. Copy the whole `Magnetic Echo 3.vst3` folder to `C:\Program Files\Common Files\VST3\`. Windows asks for administrator permission.
4. Open the DAW and rescan plugins. Look for Magnetic Echo 3 under KM Audio Lab.

The plugin is unsigned, so Windows may warn about an unknown publisher. Do not turn off Windows security features to use it.

To uninstall, close the DAW and delete `C:\Program Files\Common Files\VST3\Magnetic Echo 3.vst3`.

## Presets

The fourteen factory presets are built in: use the Factory Presets menu in the plugin. The Windows ZIP also has them as `.vstpreset` files for hosts with a preset browser. Copy them to `Documents\VST3 Presets\KM Audio Lab\Magnetic Echo 3\`.
