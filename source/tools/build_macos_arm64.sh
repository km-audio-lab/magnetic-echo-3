#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
if [[ $# -ne 1 || $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then
  printf 'Usage: build_macos_arm64.sh NEW_BUILD_DIRECTORY (native arm64 macOS)\n' >&2; exit 64
fi
out="$1"
if [[ -e "$out" ]]; then printf 'Use a new build directory\n' >&2; exit 1; fi
cmake_bin="${KMA_CMAKE_EXECUTABLE:-cmake}"
python_bin="${KMA_PYTHON_EXECUTABLE:-python3}"
"$python_bin" "$root/tools/verify_sources.py"
"$cmake_bin" -S "$root" -B "$out" -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DMAG_BUILD_PLUGIN=ON -DMAG_LINUX_PROBE=OFF -DBUILD_TESTING=ON
"$cmake_bin" --build "$out" --parallel 4
ctest --test-dir "$out" --output-on-failure --no-tests=error
for bundle in "$out"/MagneticEcho3_artefacts/Release/AU/*.component "$out"/MagneticEcho3_artefacts/Release/VST3/*.vst3; do
  built=$(xcrun vtool -show-build "$bundle/Contents/MacOS/Magnetic Echo 3" | awk '$1 == "minos" {print $2}')
  declared=$(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$bundle/Contents/Info.plist")
  if [[ -z "$built" || "$built" != "$declared" ]]; then printf 'Unexpected minimum macOS version in %s\n' "$bundle" >&2; exit 1; fi
done
printf 'Build completed. No installation or final signing performed; use explicit reviewed qualification actions.\n'
