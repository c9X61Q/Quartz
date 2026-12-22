#!/usr/bin/env bash
# xvfb-run -a bash tests/item-drops-ui.sh build vulkan OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
work=$(mktemp -d)
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
save="$XDG_DATA_HOME/Quartz/Game/saves/Pickup/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
printf '%s\n' '[General]' language=en_US guiScale=2 distance=2 bobbing=false particles=2 >"$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$save" <<'PY'
import json, sys
inventory = [[0, 0]] * 36
inventory[1] = [118, 62]
inventory[8] = [118, 63]
w = dict(format=1, name="Pickup", seed="91", generator="flat", mode=0,
         doMobSpawning=False, position=[48.5,4,48.5], spawn=[48.5,4,48.5],
         yaw=0, pitch=27, slot=8, inventory=inventory,
         drops=[[[118,7,0],48.5,4,49.45,0,0,0,200,5,180,0],
                [[3,1,0],46.5,4,50.5,0,0,0,42]]) # a legacy-format row
json.dump(w,open(sys.argv[1],'w'))
PY
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
open_world() { click 427 235; xdotool key Return; waitWorldFrame "$win" "$out/$1.png"; }
save_exit() { xdotool key Escape; sleep .3; click 427 297; cp "$save" "$out/$1.json"; }
open_world before
save_exit paused
python3 - "$out/paused.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
items={d[0][0]:d for d in w["drops"]}
assert 0<items[118][9]<180 and items[118][7]>200,items
assert items[3][9]==0,items
assert w["inventory"][1][:2]==[118,62] and w["inventory"][8][:2]==[118,63],w
PY
open_world resumed
sleep 9.5
import -window "$win" "$out/after.png"
save_exit picked
python3 - "$out" <<'PY'
from pathlib import Path
import json,sys
w=json.loads((Path(sys.argv[1])/"picked.json").read_text())
assert w["inventory"][0][:2]==[118,4],w["inventory"]
assert w["inventory"][1][:2]==[118,64] and w["inventory"][8][:2]==[118,64],w["inventory"]
assert [d[0][:2] for d in w["drops"]]==[[3,1]],w["drops"]
print("Saved delay resumed, both partial stacks filled before the first empty slot, and the pickup effect was not saved.")
PY
