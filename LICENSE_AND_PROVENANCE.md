# Licensing and origin of the source

- **KM Audio Lab code** (integration, interface, build scripts): AGPL-3.0-only, see LICENSE.
- **NULL JSFX** by Christos Koulaxizis: MIT, from https://github.com/koulaxizis/null-jsfx at commit 701f5857812c6fe146e5f6c703ff10c6582f19f2. The selected files are unmodified and keep their notices.
- **JUCE 9.0.1**: used under its AGPLv3 option. The complete, unmodified framework archive is part of the release source archive.
- **Optional VST3 test hosts** in source/tests: GPL-3.0-or-later. They are not part of the plugin.

THIRD_PARTY_NOTICES.md lists the other libraries inside JUCE.

## Checking the source

- `source_manifest.json` records the SHA-256 of the JUCE archive and each NULL JSFX file. Run `python3 source/tools/verify_sources.py` to check them.
- `SOURCE_MANIFEST.sha256` lists every file in the complete source archive.
- `DEPENDENCIES.lock.csv` lists versions, licenses and origins.

## Changes in 1.0.1

Compared with the unpublished 1.0.0 development version, 1.0.1 changes the public name, plugin identities, version metadata, the class IDs in the VST3 preset files, build scripts, license documents and documentation. It also corrects the preset and clock division menus and gives the saved state a new name, so settings from the earliest development builds are not restored. The DSP, parameters and factory settings are unchanged.
