# Third-party notices

KM Audio Lab's own code is licensed under AGPL-3.0-only. The components below keep their own licenses. In the plugin downloads, the license texts are in the `licenses` folder. In the source archive they are in `source/licenses`, in `source/third_party/null-jsfx`, and inside the JUCE archive.

## NULL JSFX

Copyright (c) 2026 Christos Koulaxizis. MIT. https://github.com/koulaxizis/null-jsfx, commit 701f5857812c6fe146e5f6c703ff10c6582f19f2.

The TapeEchoDSP, SpringReverbDSP, TapeDSP and ClipperDSP headers provide playback filter, tape saturation and spring reverb components. The original JSFX files are included for reference.

## JUCE 9.0.1

Copyright (c) Raw Material Software Limited. Used under the AGPLv3 option. https://github.com/juce-framework/JUCE

JUCE includes these components, which are compiled into the plugins:

| Component | License |
|---|---|
| Steinberg VST 3 SDK (VST3) | MIT |
| Apple AudioUnitSDK (macOS Audio Unit) | Apache-2.0 |
| HarfBuzz | Old MIT |
| SheenBidi | Apache-2.0 |
| LunaSVG and PlutoVG | MIT |
| FreeType rasterizer code in PlutoVG | FreeType License |
| stb libraries in PlutoVG | MIT or public domain |
| libpng | libpng license |
| Independent JPEG Group library | IJG license |
| zlib | zlib license |

This software is based in part on the work of the Independent JPEG Group.

Portions of this software are copyright © The FreeType Project (https://freetype.org). All rights reserved.

The JUCE archive also contains components that this plugin does not use. Their notices are inside the archive.

## Optional test hosts

The VST3 test hosts in `source/tests` are GPL-3.0-or-later. They are not part of the plugins.

## Trademarks

VST is a trademark of Steinberg Media Technologies GmbH. Other product and company names belong to their owners. References to Strymon El Capistan and Roland Space Echo describe historical inspiration only. Magnetic Echo 3 is independent, is not affiliated with or endorsed by those companies, and does not claim exact hardware equivalence. It includes no manufacturer manuals, logos, firmware or factory presets.
