#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a tests/swamp-hut-ui.sh build vulkan
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/structure-population/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d) XDG_DATA_HOME
XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Swamp/world.json"
mkdir -p "$out" "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .4; }
play() {
    local features=$1 shot=$2
    local position='[60.5,67.5,763.5]' yaw=135 pitch=12
    if [[ $shot == interior ]]; then
        position='[51.5,66,755.5]'
        yaw=-116.565
        pitch=20
    fi
    cat > "$save" <<JSON
{"format":1,"name":"Swamp","seed":"0","generator":"default","populationVersion":7,"mapFeatures":$features,
 "mode":1,"flying":true,"spawn":[60.5,67.5,763.5],"position":$position,"yaw":$yaw,"pitch":$pitch}
JSON
    "$build/quartz" "--$backend" >> "$out/run.log" 2>&1 &
    pid=$!
    win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235
    click 269 398
    sleep 1.6
    xdotool key F1
    sleep .45
    import -window "$win" "$out/$shot.png"
    xdotool key Escape
    sleep .45
    click 427 297
    click 531 404
    wait "$pid"; pid=
    python3 - "$save" "$features" <<'PY'
import json, sys
world = json.load(open(sys.argv[1]))
assert world["populationVersion"] == 7 and world["mapFeatures"] == (sys.argv[2] == "true"), world
assert "inventory" in world, "game did not save"
PY
}
: > "$out/run.log"
play true hut
play false no-hut
play true interior
python3 - "$out" <<'PY'
from pathlib import Path
from PIL import Image, ImageChops
import sys
out=Path(sys.argv[1])
enabled, disabled=(Image.open(out/f"{name}.png").convert("RGB") for name in ("hut","no-hut"))
assert enabled.size == disabled.size
w,h=enabled.size
mid=ImageChops.difference(enabled,disabled).crop((w//4,h//4,w*3//4,h*3//4))
changed=sum(max(px)>12 for px in mid.getdata())
assert changed>2000, f"Only {changed} building pixels changed"
interior=Image.open(out/"interior.png").convert("RGB")
inside=interior.crop((w//4,h//4,w*3//4,h*3//4))
witch=sum(b>g+10 and r>g+10 for r,g,b in inside.getdata())
assert witch>250, f"Only {witch} purple witch pixels"
print(f"Swamp hut, witch model and saved structure toggle verified ({changed} hut pixels, {witch} witch pixels)")
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
if grep -Ei 'Invalid texture upload|Texture bank .* unavailable' "$out/run.log"; then exit 1; fi
