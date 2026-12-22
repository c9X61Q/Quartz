#!/usr/bin/env bash
# xvfb-run -a bash tests/player-arrows-local-ui.sh build opengl OUT
set -euo pipefail
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/ArrowHit/world.json"
mkdir -p "$(dirname "$save")" "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' language=en_US guiScale=2 distance=2 bobbing=false >"$XDG_CONFIG_HOME/Quartz/Game.conf"
cat >"$save" <<'JSON'
{"format":1,"name":"ArrowHit","seed":"91","generator":"flat","mode":0,"food":17,"position":[48.5,4,48.5],
 "spawn":[48.5,4,48.5],"yaw":0,"pitch":0,"doMobSpawning":false,"dayTime":6000,"doDaylightCycle":false,
 "arrows":[{"pos":[48.5,5.3,51.2],"vel":[0,0,-1],"rot":[180,0],"block":[-1,-1,-1,0],"damage":2,"random":12}]}
JSON
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .4; }
openWorld() {
    click 427 235
    xdotool key Return
    sleep 2
}
inventorySnapshot() {
    xdotool key e
    sleep .45
    for x in 170 354 560; do
        xdotool mousemove --window "$win" "$x" 165
        sleep .22
        import -window "$win" "$out/$1-$x.png"
    done
    xdotool key e
    sleep .35
}
openWorld
inventorySnapshot inventory-hit
xdotool key Escape
sleep .4
click 427 297
cp "$save" "$out/after-hit.json"
openWorld
inventorySnapshot inventory-reopened
python3 - "$out" <<'PY'
import json,sys
from pathlib import Path
saved=json.loads((Path(sys.argv[1])/"after-hit.json").read_text())
assert 0 < saved["health"] <= 18, saved
assert not saved["arrows"], saved
PY
python3 "$(dirname "$0")/player-arrows-pixels.py" "$out" local
