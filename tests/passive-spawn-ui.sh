#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a bash tests/passive-spawn-ui.sh build opengl
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/passive-spawn/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Pasture/world.json"
mkdir -p "$(dirname "$save")" "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
cat > "$save" <<'JSON'
{"format":1,"name":"Pasture","seed":"91","generator":"flat","mode":1,"difficulty":0,"commands":true,"spawn":[0.5,4,0.5],"position":[0.5,4,0.5],"yaw":45,"pitch":4}
JSON
"$build/quartz" "--$backend" > "$out/client.log" 2>&1 &
pid=$!
win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
openWorld() {
    click 427 235
    xdotool key Return
    waitWorldFrame "$win" "$1"
    sleep .4
}
saveAndExitWorld() {
    xdotool key Escape
    sleep .35
    click 427 297
    cp "$save" "$1"
}

openWorld "$out/pasture.png"
saveAndExitWorld "$out/first.json"
openWorld "$out/rejoined.png"
xdotool key slash
sleep .2
xdotool type 'gamerule doM'
xdotool key Tab
xdotool type ' false'
xdotool key Return
sleep .4
import -window "$win" "$out/command.png"
saveAndExitWorld "$out/reopened.json"
python3 - "$out/first.json" "$out/reopened.json" <<'PY'
import json,sys
first, reopened = [json.load(open(path)) for path in sys.argv[1:]]
assert first["doMobSpawning"] is True and reopened["doMobSpawning"] is False, reopened
assert first["animals"]["chunks"] == [], "A flat world has no chunk generation herds"
assert int(first["animals"]["spawnSerial"]) > 0 and first["animals"]["entities"], first
identity=lambda state: {(e[0],e[5]) for e in state["animals"]["entities"]}
assert identity(first)==identity(reopened), "Actors were lost or duplicated on reopening"
assert first["animals"]["spawnRandom"]==reopened["animals"]["spawnRandom"], "Reopening consumed another spawn pass"
print("Verified runtime animals in a flat world, same identities after rejoining, and completed gamerule persisted")
PY
