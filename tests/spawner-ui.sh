#!/usr/bin/env bash
# xvfb-run -a bash tests/spawner-ui.sh build vulkan
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/spawner-ui/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Dungeon/world.json"
mkdir -p "$(dirname "$save")" "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
# Vanilla seed 231, in sight of its natural Zombie spawner at (-11,33,19).
cat >"$save" <<'JSON'
{"format":1,"name":"Dungeon","seed":"231","generator":"default","populationVersion":3,"mode":1,
 "position":[-10.5,33,16.5],"spawn":[-10.5,33,16.5],"yaw":0,"pitch":22,"difficulty":2,
 "dayTime":18000,"doDaylightCycle":false,"doMobSpawning":false}
JSON
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
openWorld() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/client.log" || true)
    click 427 235
    xdotool key Return
    for _ in {1..90}; do
        if [[ $(grep -c 'Graphics backend:' "$out/client.log" || true) -gt $seen ]]; then return; fi
        sleep .15
    done
    echo "Timed out opening dungeon" >&2
    return 1
}
saveAndExit() { xdotool key Escape; sleep .4; click 427 297; cp "$save" "$out/$1.json"; }
openWorld
sleep .55
snap cage
sleep 3.3
snap spawned
saveAndExit spawned
openWorld
sleep .6
snap reopened
saveAndExit reopened
openWorld
sleep .6
xdotool click 1
sleep .7
snap broken
saveAndExit broken
python3 - "$out" <<'PY'
import json,pathlib,sys
p=pathlib.Path(sys.argv[1])
a,b,c=[json.loads((p/f"{name}.json").read_text()) for name in ("spawned","reopened","broken")]
pos=[-11,33,19]
def cage(world): return next(s for s in world["spawners"] if s[:3]==pos)
def zombies(world): return {e[5] for e in world["animals"]["entities"] if e[0]==54}
start=zombies(a)
assert start and not a["doMobSpawning"],a["animals"]
before,after=cage(a),cage(b)
assert not before[4] and 0<=after[3]<before[3]<=799,(before,after)
assert zombies(b)==start,(start,zombies(b))
assert [*pos,0] in c["edits"] and not any(s[:3]==pos for s in c["spawners"]),c
assert zombies(c)==start,(start,zombies(c))
print("Verified a natural zombie cage spawns with natural mob spawning disabled, saves its timer and stops when broken.")
PY
grep -iF "Graphics backend: $backend" "$out/client.log"
