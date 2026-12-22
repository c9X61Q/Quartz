#!/usr/bin/env bash
# xvfb-run -a bash tests/frozen-surface-ui.sh build opengl|vulkan OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:?build}")
backend=${2:?backend}
out=$(realpath -m "${3:?capture directory}")
work=$(mktemp -d)
pid=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export QUARTZ_QSB=${QUARTZ_QSB:-$root/.local/tools/qsb}
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
export QUARTZ_PROFILE_NAME=QuartzFrost QUARTZ_PROFILE_ID=00000000000000000000000000000025
save="$XDG_DATA_HOME/Quartz/Game/saves/Frost/world.json"
mkdir -p "$out" "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
# Seed 1, chunk (-124,-44). The platform creates a visible horizontal
# fixture entirely inside an Ice Plains chunk above the generated terrain.
python3 - "$save" <<'PY'
import json,sys
x,z=-1984,-704
world=dict(format=1,name="Frost",seed="1",generator="default",populationVersion=0,mode=1,
           commands=True,doMobSpawning=False,doDaylightCycle=False,dayTime=6000,
           flying=True,position=[x+7.5,202,z+.5],spawn=[x+7.5,202,z+.5],yaw=0,pitch=24,
           weather=dict(clearTime=20000),randomTickSpeed=0)
world["edits"]=[[x+i,199,z+j,3] for i in range(16) for j in range(16)]
world["edits"] += [[x+i,200,z+j,3 if i in (0,15) or j in (7,15) else 184]
                   for i in range(16) for j in range(7,16)]
world["edits"] += [[x+4,200,z+5,152],[x+5,200,z+5,1083],[x+5,200,z+6,1088],[x+6,200,z+5,347]]
json.dump(world,open(sys.argv[1],"w"))
PY
cp "$save" "$out/input.json"
: >"$out/client.log"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .4; }
start() {
    "$build/quartz" "--$backend" >>"$out/client.log" 2>&1 &
    pid=$!
    win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowfocus "$win"
    sleep .7
    click 427 235; xdotool key Return
    waitWorldFrame "$win" "$out/$1.png"
}
command() { xdotool key t; sleep .2; xdotool type "$*"; xdotool key Return; sleep .2; }
pause() { xdotool key Escape; sleep .5; }
check() {
    python3 - "$save" "$1" <<'PY'
import json,sys
x,z=-1984,-704
d=json.load(open(sys.argv[1]))
e={(a,b,c):v for a,b,c,v in d["edits"]}
phase=sys.argv[2]
ice=sum(e.get((x+i,200,z+j))==152 for i in range(16) for j in range(8,16))
snow=sum(e.get((x+i,200,z+j))==1088 for i in range(16) for j in range(8) if (i,j)!=(5,6))
assert e[x+6,200,z+5]==347
if phase=="clear":
    assert ice>0 and not snow and d["randomTickSpeed"]==0,(ice,snow,d["randomTickSpeed"])
    assert e[x+4,200,z+5]==152 and e[x+5,200,z+6]==1088
else:
    assert ice>0 and snow>0 and d["randomTickSpeed"]==512,(ice,snow,d["randomTickSpeed"])
    melted=(e.get((x+4,200,z+5),0),e.get((x+5,200,z+6),0),e.get((x+5,200,z+5),0))
    assert melted==(184,0,1083),melted
assert d["weather"]["surfaceRandom"]>=0 and d["weather"]["surfaceLocations"]>=0
print(f"{phase}: {ice} frozen pond cells, {snow} fresh snow layers")
PY
}
wait_surface() {
    local phase=$1
    for _ in {1..12}; do
        sleep 2
        pause
        if check "$phase" >"$out/$phase.txt" 2>&1; then
            cat "$out/$phase.txt"
            xdotool key Escape; sleep .5
            import -window "$win" "$out/$phase.png"
            return
        fi
        xdotool key Escape
    done
    cp "$save" "$out/failed.json"
    import -window "$win" "$out/failed.png"
    cat "$out/$phase.txt";return 1
}
start entered
wait_surface clear
command /weather rain 1000
command /gamerule randomTickSpeed 512
wait_surface snow
pause
cp "$save" "$out/saved.json"
click 427 297; click 531 404
wait "$pid";pid=
start reopened
pause
check reopened
cp "$save" "$out/reopened.json"
grep -iF "Graphics backend: $backend" "$out/client.log"
