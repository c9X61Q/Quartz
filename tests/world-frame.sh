#!/usr/bin/env bash
# Source in Xvfb UI tests. The static menus use a small palette; wait for
# the terrain frame before sending input or capturing further screenshots.
waitWorldFrame() {
    local window=$1 output=$2 attempt
    for attempt in {1..24}; do
        import -window "$window" "$output"
        if python3 - "$output" <<'PY'
from PIL import Image
from sys import argv, exit
with Image.open(argv[1]) as frame:
    exit(frame.convert("RGB").getcolors(512) is not None)
PY
        then return; fi
        sleep .5
    done
    echo "Timed out waiting for a terrain frame: $output" >&2
    return 1
}
