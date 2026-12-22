#!/usr/bin/env bash
set -euo pipefail
# xvfb-run -a bash tests/creative-inventory-ui.sh <build> [output]
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
out=$(realpath -m "${2:-$build/creative-check}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
save="$XDG_DATA_HOME/Quartz/Game/saves/Creative/world.json"
mkdir -p "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$save" <<'PY'
import json, sys
with open(sys.argv[1], "w") as file:
    json.dump(dict(format=1, name="Creative", seed="1", generator="flat", mode=1,
                   position=[48.5, 4, 48.5], yaw=0, pitch=20,
                   inventory=[[1, 2]]+[[0, 0]]*35), file)
PY

"${CXX:-c++}" -std=c++20 -I "$root/src" -x c++ -o "$XDG_CONFIG_HOME/catalog" - <<'CPP'
#include "items.hpp"
#include <iostream>
int main() {
    for (auto def : Item::catalog) if (def.block && !Item::creativeRedstone(def.id)) std::cout << def.id << ' ';
}
CPP
read -ra blocks <<< "$("$XDG_CONFIG_HOME/catalog")"
count=${#blocks[@]}
((count > 54))
last_row=$(((count+8)/9-5))
first_wheel_row=1
last_col=$(((count-1)%9))

click() { xdotool mousemove --window "$win" "$1" "$2" click "${3:-1}"; sleep .24; }
key() { xdotool key "$@"; sleep .28; }
snap() {
    xdotool mousemove --window "$win" 200 92
    sleep .25
    import -window "$win" "$out/$1.png"
}
"$build/quartz" --opengl > "$out/run.log" 2>&1 &
pid=$!
win=$(timeout 14 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .6
click 427 235; click 269 398
waitWorldFrame "$win" "$out/world.png"
key e; snap top

# Optional frame sampling under Xvfb. Slow software renderers can coalesce
# animation frames, so the regular regression below checks stable endpoints.
if [[ ${QUARTZ_VERIFY_GLIDE:-0} == 1 ]]; then
    python3 - "$out" "$win" <<'PY'
import os, subprocess, sys, time
from pathlib import Path
from PIL import Image, ImageGrab
out = Path(sys.argv[1])
geometry = dict(line.split("=", 1) for line in subprocess.check_output(
    ["xdotool", "getwindowgeometry", "--shell", sys.argv[2]], text=True).splitlines() if "=" in line)
x, y = int(geometry["X"]), int(geometry["Y"])
grid = (248, 138, 572, 318)
rect = (x + grid[0], y + grid[1], x + grid[2], y + grid[3])
with Image.open(out/"top.png") as image:
    top = image.convert("RGB").crop(grid).tobytes()
def grab():
    return ImageGrab.grab(rect, xdisplay=os.environ["DISPLAY"])
assert grab().tobytes() == top, "wrong X11 capture region"
subprocess.run(["xdotool", "click", "--delay", "0", "5"], check=True)
deadline = time.monotonic() + .45
frames = {}
while time.monotonic() < deadline:
    shot = grab()
    frames[shot.tobytes()] = shot
    time.sleep(.004)
bottom = shot.tobytes()
intermediate = [frame for pixels, frame in frames.items() if pixels not in (top, bottom)]
assert top != bottom and intermediate, "wheel did not render an intermediate position"
intermediate[len(intermediate)//2].save(out/"wheel-intermediate.png")
print(f"Verified {len(intermediate)} distinct intermediate wheel frames")
PY
    click 200 92 4
fi

# Scroll from outside the panel. Capture the window before changing the hotbar.
click 200 92 5; snap wheel-down
click 200 92 4; snap wheel-up
xdotool click --repeat 30 5
snap wheel-bottom
click 200 92 5; snap wheel-clamped
xdotool mousemove --window "$win" 585 349 mousedown 1 mousemove --window "$win" 615 113
sleep .25
xdotool mouseup 1
snap drag-top
click 585 171; snap drag-partial
xdotool mousemove --window "$win" 585 149 mousedown 1 mousemove --window "$win" 615 393
sleep .25
xdotool mouseup 1
snap drag-bottom

click 425 76; snap tools
click 200 92 5; click 585 349; snap tools-wheel
click 538 76; snap redstone
click 260 76; snap tab-reset
click 598 407; snap equipment
click 200 92 5
click 260 76; snap equipment-reset

click 200 92 5
xdotool mousemove --window "$win" 264 156
key 2
click 585 349
xdotool mousemove --window "$win" 264 156
key 3
# Click the last real catalog item and place it into a real hotbar slot.
click "$((264+36*last_col))" 300
click 372 344
if ((last_col < 8)); then
    xdotool mousemove --window "$win" "$((300+36*last_col))" 300
    key 5
fi
xdotool mousemove --window "$win" 264 415
key 6
# What used to be the sixth catalog row must pick up the actual hotbar item.
click 264 344; click 552 344
snap hotbar
key e
click 200 92 5
key Escape; click 427 297
cp "$save" "$out/world.json"

python3 - "$out" "$count" "${blocks[first_wheel_row*9]}" "${blocks[last_row*9]}" "${blocks[count-1]}" <<'PY'
import json, sys
from pathlib import Path
from PIL import Image, ImageChops
out = Path(sys.argv[1])
count, first_wheel, bottom_first, last = map(int, sys.argv[2:])

def crop(name, box):
    return Image.open(out/(name+".png")).convert("RGB").crop(box)

def same(a, b, box):
    return ImageChops.difference(crop(a, box), crop(b, box)).getbbox() is None

grid = (248, 138, 572, 318)
bar = (248, 326, 572, 362)
thumb = (582, 140, 606, 364)
assert not same("top", "wheel-down", grid)
assert not same("top", "wheel-bottom", grid)
assert not same("top", "wheel-bottom", thumb)
assert not same("drag-partial", "top", grid) and not same("drag-partial", "wheel-down", grid)
assert same("top", "drag-partial", (248, 318, 572, 326)), "partial row crossed viewport"
for name in ("wheel-up", "drag-top", "tab-reset", "equipment-reset"):
    assert same("top", name, grid) and same("top", name, thumb), name
for name in ("wheel-clamped", "drag-bottom"):
    assert same("wheel-bottom", name, grid) and same("wheel-bottom", name, thumb), name
assert same("tools", "tools-wheel", grid) and same("tools", "tools-wheel", thumb)
assert not same("top", "redstone", grid) and not same("tools", "redstone", grid)
for name in ("wheel-down", "wheel-bottom", "drag-bottom", "drag-partial", "tools"):
    assert same("top", name, bar), name
world = json.loads((out/"world.json").read_text())
items = [stack[:2] for stack in world["inventory"][:9]]
assert items == [[0, 0], [first_wheel, 64], [bottom_first, 64], [last, 1]]+[[0, 0]]*4+[[1, 2]], items
assert world["slot"] == 1, world["slot"]
assert not world["drops"], world["drops"]
print(f"Verified clipping, wheel, drag, tab reset and hit targets with {count} building blocks")
PY
