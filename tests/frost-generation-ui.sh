#!/usr/bin/env bash
# xvfb-run -a bash tests/frost-generation-ui.sh build opengl|vulkan OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:?build}")
backend=${2:?backend}
out=$(realpath -m "${3:?capture directory}")
work=$(mktemp -d)
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
export QUARTZ_PROFILE_NAME=QuartzFrost QUARTZ_PROFILE_ID=00000000000000000000000000000025
save="$XDG_DATA_HOME/Quartz/Game/saves/Generated Frost/world.json"
mkdir -p "$out" "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
# Java fixture: [−1994, 63, −705] is a generated thin layer by the frozen river.
cat >"$save" <<'JSON'
{"format":1,"name":"Generated Frost","seed":"1","generator":"default","populationVersion":10,
 "mode":1,"flying":true,"position":[-1993.5,65,-704.5],"spawn":[-1993.5,65,-704.5],
 "yaw":0,"pitch":90,"doDaylightCycle":false,"doMobSpawning":false,"dayTime":6000,
 "weather":{"clearTime":20000},"randomTickSpeed":0,"edits":[]}
JSON
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .5; }
start() {
    "$build/quartz" "--$backend" >>"$out/client.log" 2>&1 &
    pid=$!
    win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235; xdotool key Return
    waitWorldFrame "$win" "$out/$1.png"
}
pause() { xdotool key Escape; sleep .6; }
: >"$out/client.log"
start generated
xdotool click 1
sleep 1
import -window "$win" "$out/removed.png"
pause
click 427 297; click 531 404
wait "$pid";pid=
start reopened
pause
cp "$save" "$out/saved.json"
python3 - "$out" <<'PY'
from pathlib import Path
from PIL import Image
import json,sys
root=Path(sys.argv[1])
world=json.loads((root/"saved.json").read_text())
assert world["populationVersion"]==10 and world["edits"]==[[-1994,63,-705,0]],world["edits"]
def snow_pixels(name):
    with Image.open(root/(name+".png")) as p:
        w,h=p.size
        return sum(min(c)>180 for c in p.convert("RGB").crop((w//2-45,h//2-45,w//2+45,h//2+45)).getdata())
before,removed,after=(snow_pixels(name) for name in ("generated","removed","reopened"))
assert before>removed+1800 and before>after+1800,(before,removed,after)
print(f"Generated snow at the original coordinates, removed it, and retained the edit after reopening ({before}, {removed}, {after} bright pixels).")
PY
grep -iF "Graphics backend: $backend" "$out/client.log"
