#!/usr/bin/env bash
set -euo pipefail
if [[ $# -lt 2 ]]; then
  printf 'Usage %s JUCE_MODULES COMMAND [ARGS...]\n' "$0" >&2
  exit 64
fi
module="$1/juce_gui_basics/native/juce_XWindowSystem_linux.cpp"
shift
if [[ -n ${DISPLAY:-} ]]; then exec "$@"; fi
id=${FS_X_DISPLAY:-143}
auth=$(mktemp)
export DISPLAY="127.0.0.1:$id" XAUTHORITY="$auth"
xauth -f "$auth" add "$DISPLAY" . "$(python3 -c 'import secrets; print(secrets.token_hex(16))')"
Xvfb ":$id" -screen 0 2320x1536x24 -listen tcp -nolisten unix -nolisten local -noreset -auth "$auth" >/dev/null 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; rm -f "$auth"' EXIT
python3 - "$module" <<'PY'
import ctypes
import re
import sys
import time
from pathlib import Path
lib=ctypes.CDLL('libX11.so.6')
lib.XOpenDisplay.argtypes=(ctypes.c_char_p,)
lib.XOpenDisplay.restype=ctypes.c_void_p
lib.XInternAtom.argtypes=(ctypes.c_void_p,ctypes.c_char_p,ctypes.c_int)
lib.XCloseDisplay.argtypes=(ctypes.c_void_p,)
for _ in range(40):
    d=lib.XOpenDisplay(None)
    if d:break
    time.sleep(.06)
else:raise SystemExit('Could not open isolated X11 display')
for n in re.findall(r'getIfExists [(]display, "([^"]+)"[)]',Path(sys.argv[1]).read_text()):
    lib.XInternAtom(d,n.encode(),0)
lib.XCloseDisplay(d)
PY
"$@"
