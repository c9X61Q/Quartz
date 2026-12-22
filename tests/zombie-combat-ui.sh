#!/usr/bin/env bash
# xvfb-run -a bash tests/zombie-combat-ui.sh build opengl
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/zombie-combat/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Zombie/world.json"
mkdir -p "$(dirname "$save")" "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$save" <<'PY'
import json,sys
stone,oak_fence=3,289
# The fence prevents walking past the crosshair. Both actors can attack
# over it, and the back walls keep both in reach after knockback.
wall=[[x,y,z,stone] for z in (47,51) for x in range(47,50) for y in (4,5)]
wall += [[x,y,z,stone] for x in (47,49) for z in (48,49,50) for y in (4,5)]
wall += [[48,4,49,oak_fence]]
pos=[48.5,4,49.05]
mob=[54,48.5,4,49.96,180,"42",0,0,0,0,0,20,0,{}]
world=dict(format=1,name="Zombie",seed="91",generator="flat",mode=0,food=17,commands=True,doMobSpawning=False,
           dayTime=18000,doDaylightCycle=False,position=pos,spawn=pos,yaw=0,pitch=0,inventory=[[31,1]]+[[0,0]]*35,
           animals=dict(entities=[mob]),edits=wall)
json.dump(world,open(sys.argv[1],"w"))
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
        if [[ $(grep -c 'Graphics backend:' "$out/client.log" || true) -gt $seen ]]; then
            sleep .35
            import -window "$win" "$1"
            return
        fi
        sleep .15
    done
    echo "Timed out opening the night fixture" >&2
    return 1
}
chat() { xdotool key t; sleep .2; xdotool type "$1"; xdotool key Return; sleep .3; }
saveAndExit() { xdotool key Escape; sleep .35; click 427 297; cp "$save" "$1"; }

openWorld "$out/night.png"
# The saved pose starts at melee range. Give the AI time to acquire the player.
sleep 2.5
import -window "$win" "$out/combat.png"
for _ in {1..3}; do xdotool click 1; sleep .68; done
sleep .65
saveAndExit "$out/after.json"
openWorld "$out/reopened.png"
chat '/time set day'
import -window "$win" "$out/day.png"
saveAndExit "$out/day.json"
python3 - "$out" <<'PY'
import json, pathlib, sys
from PIL import Image
p=pathlib.Path(sys.argv[1])
after,day=(json.loads((p/name).read_text()) for name in ('after.json','day.json'))
assert 0 < after["health"] <= 17, after
assert after["inventory"][0][:3]==[31,1,3], after["inventory"][0]
assert not any(e[0]==54 for e in after["animals"]["entities"]+day["animals"]["entities"]), "Dead zombie respawned"
assert after["dayTime"]==18000 and day["dayTime"]==1000 and not day["doDaylightCycle"], "Frozen time failed to round-trip"
def brightness(name):
    im=Image.open(p/name).convert("RGB")
    return sum(im.getpixel((12,15)))
assert brightness("day.png")>brightness("reopened.png")+45, "The view did not brighten at /time set day"
print("Verified zombie melee both ways, death persisted across reopening, and frozen night/day on",p.name)
PY
