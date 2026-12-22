#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a tests/desert-pyramid-ui.sh build vulkan
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/desert-pyramid/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d) XDG_DATA_HOME
XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Pyramid/world.json"
mkdir -p "$out" "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .4; }
play() {
    local features=$1 shot=$2
    local position='[193.5,74,1786.5]' yaw=-90 pitch=16
    if [[ $shot == chest ]]; then
        position='[218.5,53,1786.5]'
        yaw=90
        pitch=32
    fi
    cat > "$save" <<JSON
{"format":1,"name":"Pyramid","seed":"0","generator":"default","populationVersion":8,"mapFeatures":$features,
 "mode":1,"flying":true,"spawn":$position,"position":$position,"yaw":$yaw,"pitch":$pitch}
JSON
    "$build/quartz" "--$backend" >> "$out/run.log" 2>&1 &
    pid=$!
    win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235
    click 269 398
    sleep 1.8
    if [[ $shot == chest ]]; then
        xdotool click 3
    else
        xdotool key F1
    fi
    sleep .45
    import -window "$win" "$out/$shot.png"
    if [[ $shot == chest ]]; then xdotool key Escape; sleep .45; fi
    xdotool key Escape
    sleep .45
    click 427 297
    click 531 404
    wait "$pid"; pid=
    python3 - "$save" "$features" "$shot" <<'PY'
import json, sys
world = json.load(open(sys.argv[1]))
assert world["populationVersion"] == 8 and world["mapFeatures"] == (sys.argv[2] == "true"), world
assert "inventory" in world, "game did not save"
if sys.argv[3] == "chest":
    (chest,) = world["chests"]
    assert chest[:4] == [216, 53, 1786, 0] and any(s[1] for s in chest[4]), chest
    print("The generated treasury chest opened and persisted its loot")
PY
}
: > "$out/run.log"
play true pyramid
play false no-pyramid
play true chest
python3 - "$out" <<'PY'
from pathlib import Path
from PIL import Image, ImageChops
import sys
out=Path(sys.argv[1])
enabled, disabled=(Image.open(out/f"{name}.png").convert("RGB") for name in ("pyramid","no-pyramid"))
w,h=enabled.size
mid=ImageChops.difference(enabled,disabled).crop((w//4,h//4,w*3//4,h*3//4))
changed=sum(max(px)>12 for px in mid.getdata())
assert changed>2000, f"Only {changed} pixels changed with structures disabled"
print(f"Cross-chunk pyramid rendered ({changed} differing center pixels)")
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
if grep -Ei 'Invalid texture upload|Texture bank .* unavailable' "$out/run.log"; then exit 1; fi
