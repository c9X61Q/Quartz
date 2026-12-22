#!/usr/bin/env bash
# Real clicks at a saved pig in an isolated vanilla-terrain world.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/animal-combat/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Combat/world.json"
mkdir -p "$(dirname "$save")" "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$save" <<'PY'
import json,sys
stone,sandstone_slab=3,310
floor=[[x,189,z,stone] for x in range(46,52) for z in range(46,54)]
# Leave a sightline over the lower slab. The low ceiling keeps the pig in
# reach through its normal wandering and through both hits' knockback.
pen=[[x,y,z,stone] for x,z in [(47,50),(49,50),(48,51)] for y in (190,191)]
pen += [[48,191,50,stone],[48,190,49,sandstone_slab]]
pos=[48.5,190,48.5]
pig=[90,48.5,190,50.5,0,"42",0,0,0,0,0]
fixture=dict(format=1,name="Combat",seed="1",generator="default",populationVersion=8,mapFeatures=False,
             mode=0,position=pos,spawn=pos,yaw=0,pitch=28,inventory=[[31,1]]+[[0,0]]*35,
             animals=dict(chunks=[[3,3]],entities=[pig]),edits=floor+pen)
json.dump(fixture,open(sys.argv[1],"w"))
PY
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
xdotool mousemove --window "$win" 427 235 click 1
sleep .35
xdotool key Return
waitWorldFrame "$win" "$out/before.png"
sleep .5
xdotool click 1
sleep .22
import -window "$win" "$out/hurt.png"
sleep .7
xdotool click 1
sleep 1.5
import -window "$win" "$out/after.png"
xdotool key Escape
sleep .4
xdotool mousemove --window "$win" 427 297 click 1
sleep .6
cp "$save" "$out/world.json"
python3 - "$out/world.json" <<'PY'
import json,sys
world=json.load(open(sys.argv[1]))
assert world["inventory"][0][:3]==[31,1,2], "Two sword hits must consume two durability"
assert not any(e[0]==90 and e[5]=="42" for e in world["animals"]["entities"]), "The spawned pig survived or came back"
assert any(d[0][0]==330 and 1<=d[0][1]<=3 and
           48<=d[1]<=49 and 189<=d[2]<192 and 49<=d[3]<=51 for d in world["drops"]), "No pork at the pen"
assert 1<=world["experience"]["total"]+sum(orb[-1] for orb in world["experienceOrbs"])<=3, "Missing or repeated pig XP"
print("Verified solo aiming, two melee hits, sword durability, death, pork and pig XP")
PY
