#!/usr/bin/env bash
# xvfb-run -a bash tests/cave-spider-ui.sh build opengl
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/cave-spider-ui/$backend}")
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
trap 'if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi; rm -rf "$XDG_CONFIG_HOME"' EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Poison/world.json"
mkdir -p "$(dirname "$save")" "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
cat >"$save" <<'JSON'
{"format":1,"name":"Poison","seed":"91","generator":"flat","mode":0,"difficulty":2,"food":17,
 "position":[48.5,4,48.5],"spawn":[48.5,4,48.5],"yaw":0,"pitch":26,
 "dayTime":18000,"doDaylightCycle":false,"doMobSpawning":false,
 "animals":{"entities":[[59,48.5,4,50.25,180,"71",0,0,0,0,0,12,0,{"tracking":true}]]}}
JSON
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
    echo "Timed out opening cave spider fixture" >&2
    return 1
}
saveAndExit() { xdotool key Escape; sleep .4; click 427 297; cp "$save" "$out/$1.json"; }
openWorld
sleep .7
import -window "$win" "$out/bitten.png"
saveAndExit bitten
# Isolate the persisted status by removing the attacker between runs.
python3 - "$save" <<'PY'
import json,pathlib,sys
path=pathlib.Path(sys.argv[1])
world=json.loads(path.read_text())
assert 0<world["health"]<20 and 80<=world["playerPoison"]<=140,world
world["animals"]["entities"]=[]
path.write_text(json.dumps(world))
PY
openWorld
sleep 2.1
import -window "$win" "$out/reopened.png"
saveAndExit reopened
python3 - "$out" <<'PY'
import json,pathlib,sys
from PIL import Image
p=pathlib.Path(sys.argv[1])
a,b=[json.loads((p/f"{name}.json").read_text()) for name in ("bitten","reopened")]
assert 0<b["health"]<a["health"] and 0<b["playerPoison"]<a["playerPoison"],(a,b)
assert not b["animals"]["entities"],b["animals"]
for name in ("bitten","reopened"):
    patch=Image.open(p/f"{name}.png").convert("RGB").crop((244,400,278,420))
    assert any(rgb==(148,120,24) for _,rgb in patch.getcolors(patch.width*patch.height)),name
print("Verified cave spider bite, poison damage, vanilla hearts and saved duration.")
PY
grep -iF "Graphics backend: $backend" "$out/client.log"
