#!/usr/bin/env bash
# xvfb-run -a bash tests/redstone-ui.sh build opengl OUT
set -euo pipefail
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
save="$XDG_DATA_HOME/Quartz/Game/saves/Circuit/world.json"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz" "$(dirname "$save")"
cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONFIG'
[General]
language=en_US
guiScale=2
distance=2
bobbing=false
particles=0
CONFIG
python3 - "$save" <<'PY'
import json,sys
fixture=dict(format=1,name='Circuit',seed='91',generator='flat',mode=0,difficulty=0,
             doMobSpawning=False,dayTime=6000,doDaylightCycle=False,
             position=[48.5,4,48.5],spawn=[48.5,4,48.5],yaw=0,pitch=28,
             inventory=[[174,2,0]]+[[0,0,0]]*35,
             edits=[[47,4,51,314],[49,4,51,313],[50,4,51,9]])
with open(sys.argv[1],'w') as f: json.dump(fixture,f)
PY
"$build/quartz" "--$backend" >"$out/game.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
open_world() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/game.log" || true)
    click 427 235
    xdotool key Return
    for _ in {1..100}; do
        if [[ $(grep -c 'Graphics backend:' "$out/game.log" || true) -gt $seen ]]; then
            sleep .4
            return
        fi
        kill -0 "$pid"
        sleep .12
    done
    tail "$out/game.log" >&2
    return 1
}
save_exit() {
    xdotool key Escape
    sleep .35
    click 427 297
    cp "$save" "$out/$1.json"
}
open_world
xdotool click 3
sleep .35
import -window "$win" "$out/dust-placed.png"
save_exit placed
python3 - "$save" <<'PY'
import json,sys
p=sys.argv[1]
w=json.load(open(p))
assert w['inventory'][0]==[174,1,0],w['inventory'][0]
assert [48,4,51,1105] in w['edits'],w['edits']
w.update(position=[47.5,4,51.5],yaw=-90,pitch=46,mode=1)
with open(p,'w') as f: json.dump(w,f)
PY
open_world
import -window "$win" "$out/dust-powered.png"
save_exit powered
python3 - "$out/powered.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert [[47,4,51,1104],[48,4,51,1120]]==[b for b in w['edits'] if b[3] in (1104,1120)],w['edits']
assert len(w['plateTicks'])==1 and 0 <= w['plateTicks'][0][3]<=20,w['plateTicks']
assert len(w['primedTnt'])==1 and 0 < w['primedTnt'][0][6] <80,w['primedTnt']
PY
open_world
sleep 4.5
import -window "$win" "$out/blast-resolved.png"
save_exit detonated
python3 - "$out/detonated.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert not w['primedTnt'] and not any(b[:3]==[50,4,51] for b in w['edits']),w['edits']
assert w['inventory'][0]==[174,1,0],w['inventory'][0]
print('Placed dust consumed one item. Plate lit the dust and primed the TNT. Saved fuse resumed and cleared the marker.')
PY
python3 - "$out/placed.json" "$save" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
w['animals']={'entities':[[90,47.5,4,51.5,0,'91',0,0,0,0,0,10,0]]}
with open(sys.argv[2],'w') as f: json.dump(w,f)
PY
open_world
import -window "$win" "$out/pig-pressed.png"
save_exit pig
python3 - "$out/pig.json" <<'PY'
import json,sys
w=json.load(open(sys.argv[1]))
assert w['position'][0]>48 and len(w['primedTnt'])==1,w
assert w['animals']['entities'][0][0]==90,w['animals']
print('A pig primed the circuit with the player standing clear.')
PY
grep -iF "Graphics backend: $backend" "$out/game.log"
