#!/usr/bin/env bash
set -euo pipefail
# Run on an isolated X display: xvfb-run -a tests/normal-world-ui.sh build opengl
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/worldgen-verify/$backend}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 QUARTZ_LOADING_TRACE=1
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
mkdir -p "$XDG_CONFIG_HOME/Quartz"
cat > "$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONF'
[General]
language=en_US
distance=3
guiScale=2
CONF
start() {
    "$build/quartz" "--$backend" >> "$out/run.log" 2>&1 &
    pid=$!
    win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
}
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .25; }
key() { xdotool key "$@"; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
: > "$out/run.log"
start
click 427 235
click 565 398
click 400 140
key ctrl+a
xdotool type --delay 70 'Normal test'
sleep .3
# Survival → Hardcore → Creative, retaining the default terrain preset.
click 427 247
click 427 247
click 427 383
snap presets
click 400 140
key ctrl+a
xdotool type --delay 70 '1'
sleep .3
click 427 383
# Cancel a normal world during loading; the menu and name must survive and
# the interrupted attempt must not allocate a world folder.
xdotool mousemove --window "$win" 267 434 click 1 key Escape
for attempt in {1..100}; do
    if grep -qF 'World loading cancelled' "$out/run.log"; then break; fi
    sleep .1
done
grep -qF 'World loading cancelled' "$out/run.log"
sleep .2
[[ ! -e "$XDG_DATA_HOME/Quartz/Game/saves/Normal test" ]]
click 267 434
waitWorldFrame "$win" "$out/created.png"
key F3
snap debug
key F3
# Break the targeted ground block. Escape returns to the save controls.
xdotool click 1
sleep .45
key Escape
click 427 297
save="$XDG_DATA_HOME/Quartz/Game/saves/Normal test/world.json"
cp "$save" "$out/first.json"
click 531 404
wait "$pid"; pid=
start
click 427 235
click 269 398
waitWorldFrame "$win" "$out/reopened.png"
key Escape
click 427 297
python3 - "$out/first.json" "$save" <<'PY'
import json,sys
from collections import Counter
def read(path):
    with open(path,encoding="utf-8") as file:
        return json.load(file)
first,reopened=map(read,sys.argv[1:])
for state in (first,reopened):
    assert state["generator"]=="default" and state["seed"]=="1",state
    assert state["populationVersion"]==8 and state["mapFeatures"] is True,state
    assert state["spawn"][1]>60 and state["position"][1]>60,state
    assert state["mode"]==1 and state["edits"] and state["edits"][0][3]==0,state
assert first["edits"]==reopened["edits"],(first,reopened)
assert first["spawn"]==reopened["spawn"],(first,reopened)
def animals(state):
    return Counter((row[0],row[5]) for row in state["animals"]["entities"])
assert animals(first) and not (animals(first)-animals(reopened)), (animals(first),animals(reopened))
assert set(map(tuple,first["animals"]["chunks"])) <= set(map(tuple,reopened["animals"]["chunks"]))
print(f'Normal world reopened at {reopened["spawn"]}; edit persisted: {reopened["edits"]}')
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
python3 - "$out/run.log" <<'PY'
import re,sys
with open(sys.argv[1],encoding="utf-8") as log:
    lines=log.read()
for stage in ("Startup", "World loading"):
    states=set(re.findall(rf"{stage} animation painted: (\d+)",lines))
    assert len(states)>1,(stage,states)
    print(f"{stage}: {len(states)} different animation frames painted")
PY
