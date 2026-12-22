#!/usr/bin/env bash
# xvfb-run -a bash tests/skeleton-arrow-ui.sh build opengl
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/skeleton-arrow/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Skeleton/world.json"
mkdir -p "$(dirname "$save")" "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$save" <<'PY'
import json,sys
stone=3
pos=[48.5,4,48.5]
wall=[[x,y,47,stone] for x in range(46,51) for y in range(4,7)]
wall+= [[50,5,51,stone]]
skeleton=[51,48.5,4,55.5,180,"77",0,0,0,0,0,20,0,dict(tracking=True,bowTimer=6)]
def arrow(pos,vel,seed):
    return dict(pos=pos,vel=vel,rot=[0,0],block=[-1,-1,-1,0],damage=2,random=seed)
# One arrow in flight toward the player and one toward a block. The
# skeleton's own shots are identified separately by its saved serial.
shots=[arrow([48.5,5.3,51.2],[0,0,-1],12),arrow([48.5,5.7,51.5],[1.,0,0],13)]
world=dict(format=1,name="Skeleton",seed="91",generator="flat",mode=0,food=17,commands=True,doMobSpawning=False,
           dayTime=18000,doDaylightCycle=False,position=pos,spawn=pos,yaw=0,pitch=0,
           animals=dict(entities=[skeleton]),arrows=shots,edits=wall)
with open(sys.argv[1],"w") as f: json.dump(world,f)
PY
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
openWorld() {
    local seen
    seen=$(grep -c 'Graphics backend:' "$out/client.log" || true)
    click 427 235
    xdotool key Return
    for _ in {1..60}; do
        if [[ $(grep -c 'Graphics backend:' "$out/client.log" || true) -gt $seen ]]; then return; fi
        sleep .15
    done
    echo "Timed out opening skeleton fixture" >&2
    return 1
}
saveAndExit() { xdotool key Escape; sleep .35; click 427 297; cp "$save" "$1"; }
openWorld
sleep 2.1
import -window "$win" "$out/after.png"
saveAndExit "$out/after.json"
openWorld
sleep .4
import -window "$win" "$out/reopened.png"
saveAndExit "$out/reopened.json"
python3 - "$out" <<'PY'
import json,pathlib,sys
p=pathlib.Path(sys.argv[1])
after,reopened=(json.loads((p/name).read_text()) for name in ("after.json","reopened.json"))
assert 0 < after["health"] <= 18,after["health"]
assert any(e[0]==51 and e[-1]["bowTimer"]!=6 for e in after["animals"]["entities"]),after["animals"]
def lodged(world):
    return next(a for a in world["arrows"] if a["block"][:3]==[50,5,51] and a["ground"])
a,b=lodged(after),lodged(reopened)
assert a["pos"]==b["pos"] and a["vel"]==b["vel"] and b["life"]>a["life"],(a,b)
print("Verified survival arrow damage, active skeleton and embedded arrow across reopening on",p.name)
PY
