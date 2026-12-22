#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a tests/dungeon-ui.sh build vulkan
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/dungeon-ui/$backend}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Dungeon/world.json"
mkdir -p "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
cat > "$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONF'
[General]
language=en_US
distance=3
guiScale=2
bobbing=false
CONF
# The vanilla oracle finds a west-facing chest with an enchanted book
# at (-8,33,17) in seed 231.
# Begin inside its room so the real ray, UI, and save path are exercised.
cat > "$save" <<'JSON'
{"format":1,"name":"Dungeon","seed":"231","generator":"default","populationVersion":3,
 "position":[-9.5,33,17.5],"spawn":[-9.5,33,17.5],"yaw":-90,"pitch":36,"mode":1,
 "inventory":[[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],
 [0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],
 [0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],
 [0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0],[0,0]]}
JSON
click() { xdotool mousemove --window "$win" "$1" "$2" click "${3:-1}"; sleep .3; }
key() { xdotool key "$@"; sleep .4; }
snap() { import -window "$win" "$out/$1.png"; }
start() {
    "$build/quartz" "--$backend" >> "$out/run.log" 2>&1 &
    pid=$!
    win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235
    click 269 398
    sleep 1.1
}
save_game() { key Escape; click 427 297; sleep .25; }
quit() { click 531 404; wait "$pid"; pid=; }
: > "$out/run.log"
start
snap aimed
xdotool click 3
sleep .5
snap loot
xdotool mousemove --window "$win" 463 124
sleep .35
snap book
xdotool keydown Shift_L
click 463 124
xdotool keyup Shift_L
key Escape
save_game
cp "$save" "$out/first.json"
quit
start
xdotool click 3
sleep .5
snap reopened
key Escape
xdotool click 1
sleep .4
save_game
cp "$save" "$out/broken.json"
python3 - "$out/first.json" "$out/broken.json" <<'PY'
import json, sys
before, after = [json.load(open(path)) for path in sys.argv[1:]]
(chest,) = before["chests"]
assert chest[:4] == [-8, 33, 17, 0], chest
assert not chest[4][5][1] and sum(bool(s[1]) for s in chest[4]) == 6, chest
taken = before["inventory"][8]
assert taken[1:] == [1, 0, [[6, 1], [35, 2]]] and before["inventory"] == after["inventory"], (before, after)
assert [-8, 33, 17, 0] in after["edits"] and not after["chests"], after
assert sorted(d[0] for d in after["drops"]) == sorted(s for s in chest[4] if s[1]), (chest, after["drops"])
print("Generated loot was transferred once; reopened chest dropped only its remaining contents")
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
