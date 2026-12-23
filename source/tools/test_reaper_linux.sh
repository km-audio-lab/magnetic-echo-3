#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 4 ]] || [[ -z ${DISPLAY:-} ]]; then
  printf 'Usage (from X11) %s REAPER VST3_BUNDLE_PARENT INPUT_WAV NEW_OUTPUT_DIR\n' "$0" >&2
  exit 64
fi
root=$(cd "$(dirname "$0")/.." && pwd)
reaper_path=$(realpath "$1")
bundle_parent=$(realpath "$2")
test -x "$reaper_path"
test -d "$bundle_parent/Magnetic Echo 3.vst3"
mkdir "$4"
work=$(realpath "$4")
printf '[reaper]\nvstpath=%s\nverchk=0\n' "$bundle_parent" > "$work/reaper.ini"
cp "$3" "$work/reference-input.wav"
export MAG_REAPER_WORK="$work"
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_CACHE_HOME="$work/cache"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
}
trap cleanup EXIT
"$reaper_path" -newinst -cfgfile "$work/reaper.ini" -nosplash -ignoreerrors -new \
    "$root/tests/reaper_verify.lua" > "$work/reaper_app.log" 2>&1 &
pid=$!
for _ in {1..100}; do
    if [[ -s "$work/reaper_verify.log" ]] && rg -q '^(PASS|FAIL)' "$work/reaper_verify.log"; then break; fi
    kill -0 "$pid" 2>/dev/null || break
    sleep 0.25
done
cat "$work/reaper_verify.log"
rg -q '^PASS' "$work/reaper_verify.log"
cleanup
pid=
for name in dry fixed multi automation; do
    test -s "$work/$name.rpp"
    timeout 45 "$reaper_path" -newinst -cfgfile "$work/reaper.ini" -nosplash -ignoreerrors \
        -renderproject "$work/$name.rpp" > "$work/$name-render.log" 2>&1
done
mv "$work/magnetic-reaper-automation.wav" "$work/magnetic-reaper-automation-first.wav"
timeout 45 "$reaper_path" -newinst -cfgfile "$work/reaper.ini" -nosplash -ignoreerrors \
    -renderproject "$work/automation.rpp" > "$work/automation-repeat-render.log" 2>&1
python3 "$root/tests/reaper_check.py" "$work"
