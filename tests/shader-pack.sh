#!/usr/bin/env bash
# Run each backend on a separate Xvfb display.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?pass the Quartz build directory}")
backend=${2:?pass opengl or vulkan}
out=$(realpath -m "${3:-$build/shader-pack-check/$backend}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1
export QUARTZ_QSB=${QUARTZ_QSB:-$root/.local/tools/qsb}
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
fixtures="$root/tests/shader-packs"
save="$XDG_DATA_HOME/Quartz/Game/saves/Shader/world.json"
zip="$XDG_CONFIG_HOME/flip-invert.zip"
depthPack="$XDG_CONFIG_HOME/depth"
mkdir -p "$(dirname "$save")" "$XDG_CONFIG_HOME/Quartz"
cat > "$XDG_CONFIG_HOME/Quartz/Game.conf" <<'PREFS'
[General]
language=en_US
distance=2
bobbing=false
PREFS
python3 - "$save" "$zip" "$fixtures/flip-invert" <<'PY'
import json
from pathlib import Path
from sys import argv
from zipfile import ZipFile, ZIP_DEFLATED
save, archive, fixture = map(Path, argv[1:])
save.write_text(json.dumps(dict(format=1, name="Shader", seed="1", mode=1,
    generator="flat", position=[48.5,4,48.5], yaw=0, pitch=0,
    edits=[[48,5,51,6],[46,5,51,9],[47,5,45,1]],
    inventory=[[1,64]]+[[0,0]]*35)))
with ZipFile(archive, "w", ZIP_DEFLATED) as pack:
    for shader in fixture.rglob("*"):
        if shader.is_file():
            pack.write(shader, shader.relative_to(fixture).as_posix())
PY
cp -r "$fixtures/depth" "$depthPack"
bad="$XDG_CONFIG_HOME/unsupported"
cp -r "$fixtures/flip-invert" "$bad"
sed -i 's/DRAWBUFFERS:0/DRAWBUFFERS:04/' "$bad/shaders/composite.fsh"
if timeout 10 "$build/quartz" --"$backend" --shader-pack "$bad" >"$out/rejected.log" 2>&1; then
    echo "Unsupported draw buffer was accepted" >&2
    exit 1
fi
grep -F 'Only DRAWBUFFERS:0 or RENDERTARGETS:0 is supported' "$out/rejected.log"
cd "$XDG_CONFIG_HOME"
: > "$out/client.log"
"$build/quartz" --"$backend" --shader-pack "$zip" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 15 xdotool search --sync --onlyvisible --all --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .4; }
key() { xdotool key "$@"; sleep .4; }
snap() { import -window "$win" "$out/$1.png"; }
waitApplied() {
    local size=$1 count=$2
    for _ in {1..80}; do
        if [[ $(grep -Fc "OptiFine shader pack applied: $backend_label QSize($size)" "$out/client.log" || true) -ge $count ]]; then
            sleep .35
            return
        fi
        kill -0 "$pid"
        sleep .15
    done
    cat "$out/client.log" >&2
    return 1
}
backend_label=OpenGL
if [[ $backend == vulkan ]]; then backend_label=Vulkan; fi
sleep .7
click 427 235
click 275 398
waitApplied '854, 480' 1
grep -F "Graphics backend: $backend_label" "$out/client.log"
snap packed-hud
key F1
snap packed
key F4
snap plain
key F4
waitApplied '854, 480' 2
xdotool windowsize --sync "$win" 640 360
waitApplied '640, 360' 1
snap packed-small
key F4
snap plain-small
xdotool windowsize --sync "$win" 854 480
sleep .5

# Pause, Options, Video Settings, Shader Packs, then choose the authored directory.
key Escape
click 372 254
click 340 280
click 500 170
click 330 124
dialog=$(timeout 8 xdotool search --sync --onlyvisible --all --pid "$pid" --name 'Choose OptiFine shader pack folder' | head -1)
xdotool windowfocus "$dialog"
pickerGeometry=$(xdotool getwindowgeometry --shell "$dialog")
pickerHeight=$(sed -n 's/^HEIGHT=//p' <<< "$pickerGeometry")
pickerWidth=$(sed -n 's/^WIDTH=//p' <<< "$pickerGeometry")
xdotool mousemove --window "$dialog" 300 "$((pickerHeight-62))" click 1
xdotool key ctrl+a
xdotool type -- "$depthPack"
key Return
# Some desktop dialogs consume the first Return to accept path completion.
if xdotool getwindowname "$dialog" >/dev/null 2>&1; then
    xdotool mousemove --window "$dialog" "$((pickerWidth-138))" "$((pickerHeight-22))" click 1
fi
waitApplied '854, 480' 3
grep -F "shaderPack=$depthPack" "$XDG_CONFIG_HOME/Quartz/Game.conf"
xdotool windowfocus "$win"
key Escape Escape Escape Escape
snap depth
key F4
snap depth-plain

python3 - "$out" <<'PY'
from pathlib import Path
from sys import argv
from PIL import Image, ImageChops, ImageOps

out=Path(argv[1])
def shot(name):
    return Image.open(out / (name+".png")).convert("RGB")

for suffix in ("", "-small"):
    plain=shot("plain"+suffix)
    actual=shot("packed"+suffix)
    expected=ImageOps.invert(ImageOps.flip(plain))
    delta=ImageChops.difference(actual,expected)
    bad=sum(max(p)>2 for p in delta.getdata())
    fraction=1-bad/(plain.width*plain.height)
    assert fraction>.995, (suffix, fraction)
    print(f"{plain.width}x{plain.height}: {fraction:.2%} of pixels match the flipped, inverted scene")

hud=shot("packed-hud")
bare=shot("packed")
assert sum(a!=b for a,b in zip(hud.crop((240,447,614,480)).getdata(),
                               bare.crop((240,447,614,480)).getdata()))>1000
depth=shot("depth")
plain=shot("depth-plain")
sky=(143,188,248)
red=(255,0,0)
blue=(0,0,255)
sky_hits=terrain_hits=0
for source,value in zip(plain.getdata(),depth.getdata()):
    if source==sky and value==blue:
        sky_hits+=1
    elif source!=sky and value==red:
        terrain_hits+=1
assert sky_hits>plain.width*plain.height*.2, sky_hits
assert terrain_hits>plain.width*plain.height*.2, terrain_hits
assert sky_hits+terrain_hits>plain.width*plain.height*.97, (sky_hits,terrain_hits)
print(f"Depth agrees with {sky_hits} sky pixels and {terrain_hits} terrain pixels")
PY
