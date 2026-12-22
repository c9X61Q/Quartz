#!/usr/bin/env bash
set -euo pipefail
# Run on an isolated 24-bit X display. The world starts with known ingredients.
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/inventory-check/$backend}")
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
save="$XDG_DATA_HOME/Quartz/Game/saves/Inventory/world.json"
mkdir -p "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
cat > "$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONF'
[General]
language=en_US
guiScale=2
bobbing=false
CONF
python3 - "$save" <<'PY'
import json,sys
with open(sys.argv[1],"w",encoding="utf-8") as f:
    json.dump(dict(format=1,name="Inventory",seed="1",mode=0,
        position=[48.5,4,48.5],yaw=0,pitch=0,commands=True,
        edits=[[48,5,51,113]],inventory=[[1,64],[31,1],[113,1],[8,2],[5,6],[115,4],
        [0,0],[348,4],[340,4]]+[[0,0]]*27),f)
PY
click() { xdotool mousemove --window "$win" "$1" "$2" click "${3:-1}"; sleep .28; }
key() { xdotool key "$@"; sleep .38; }
snap() { import -window "$win" "$out/$1.png"; }
"$build/quartz" --"$backend" >"$out/run.log" 2>&1 &
pid=$!
win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .7
click 427 235
click 269 398
sleep .9
snap hand-grass
key 2; snap hand-sword
key 3; snap hand-table
key F5 F5; snap front-table
key F5
key e
snap backpack
# Backpack: turn one oak log into four planks, then spread those four
# across the crafting grid. Taking the second result crafts a table.
click 390 374
click 442 142 3
click 390 374
click 554 162
xdotool mousemove --window "$win" 442 142 mousedown 3
for slot in '478 142' '478 178' '442 178'; do
    read -r x y <<< "$slot"
    xdotool mousemove --window "$win" "$x" "$y"
    sleep .08
done
xdotool mouseup 3
sleep .32
snap backpack-result
xdotool keydown Shift_L
click 554 162
xdotool keyup Shift_L
key e
# Right-click the existing workbench. Place three planks across the top,
# then two sticks below, and take the output with the 7 key.
key 1
xdotool click 3
sleep .45
snap workbench
click 426 374
click 326 124 3; click 362 124 3; click 398 124 3
click 426 374
click 462 374
click 362 160 3; click 362 196 3
click 462 374
snap workbench-result
xdotool mousemove --window "$win" 514 160
key 7
# Make two batches of arrows. Right-click takes the complete first batch;
# Q on the result drops all four items of the second batch.
for input in '536 124' '462 160' '572 196'; do
    read -r x y <<< "$input"
    click "$x" 374
    click 326 "$y" 3; click 326 "$y" 3
    if [[ $x != 462 ]]; then click "$x" 374; fi
done
snap arrows-preview
click 514 160 3
click 282 258
xdotool mousemove --window "$win" 514 160
key q
snap arrows-taken
key e
key Escape
click 425 298
sleep .4
python3 - "$save" <<'PY'
import json,sys
with open(sys.argv[1],encoding="utf-8") as f:
    world=json.load(f)
items=world["inventory"]
assert items[3][:2]==[8,1],items
assert items[4][:2]==[5,3],items
assert items[5][:2]==[0,0],items
assert items[6][:2]==[122,1],items
assert items[2][:2]==[113,2],items
assert items[7][:2]==[348,2] and items[8][:2]==[340,2],items
assert items[9][:2]==[343,4],items
assert [d[0][:2] for d in world["drops"]]==[[343,4]],world["drops"]
PY
grep -iF "Graphics backend: $backend" "$out/run.log"
