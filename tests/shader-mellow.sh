#!/usr/bin/env bash
# Only the explicitly supplied Mellow v3.5.1 archive is tested; no extraction.
set -euo pipefail
build=$(realpath "${1:?pass the separate Quartz build directory}")
backend=${2:?pass opengl or vulkan}
pack=$(realpath "${3:?pass the original Mellow-v3.5.1 ZIP}")
output=$(realpath -m "${4:-$build/mellow-live/$backend}")
workspace=$(cd "$(dirname "$0")/.." && pwd)
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb
export QUARTZ_SHADER_LOAD_TRACE=1
export QUARTZ_QSB=${QUARTZ_QSB:-$workspace/.local/tools/qsb}
if [[ $backend == vulkan ]]; then
    export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}
    label=Vulkan
else
    label=OpenGL
fi
mkdir -p "$output"
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf -- "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
mkdir -p "$XDG_CONFIG_HOME/Quartz"
cat > "$XDG_CONFIG_HOME/Quartz/Game.conf" <<'PREFS'
[General]
language=en_US
distance=3
bobbing=false
PREFS
shaderArgs=(--shader-pack "$pack")
if [[ ${QUARTZ_MELLOW_TEST_SAVED:-0} == 1 ]]; then
    printf 'shaderPack=%s\n' "$pack" >> "$XDG_CONFIG_HOME/Quartz/Game.conf"
    shaderArgs=()
fi
python3 - "$XDG_DATA_HOME/Quartz/Game/saves" "${QUARTZ_MELLOW_TEST_DRY:-0}" <<'PY'
from pathlib import Path
import json, sys

root = Path(sys.argv[1])
wet = sys.argv[2] != '1'
name = 'Mellow-Pool' if wet else 'Mellow-Dry'
folder = root / name
folder.mkdir(parents=True)
# Recessed 11x14 pool with a stone floor, grass rim and asymmetric markers.
edits = [[x, 3, z, 184 if wet else 0] for x in range(43, 54) for z in range(53, 67)] # Item::Water
edits += [[x, 2, z, 3] for x in range(43, 54) for z in range(53, 67)]
edits += [[44, y, 61, 3] for y in range(4, 9)]
edits += [[52, y, 65, 7] for y in range(4, 7)]
edits += [[40, y, 62, 3] for y in range(4, 10)]
state = dict(format=1, name=name, seed='1', mode=1, flying=True,
             generator='flat', position=[48.5, 6, 48.5], yaw=0, pitch=8,
             edits=edits, inventory=[[1,64]]+[[0,0]]*35)
(folder/'world.json').write_text(json.dumps(state))
PY
sha256sum "$pack" > "$output/zip-before.sha256"
cd "$XDG_CONFIG_HOME"
"$build/quartz" --"$backend" "${shaderArgs[@]}" > "$output/client.log" 2>&1 &
pid=$!
waitForLog() {
    local needle=$1 count=${2:-1}
    for _ in {1..170}; do
        if [[ $(grep -Fc "$needle" "$output/client.log" || true) -ge $count ]]; then return; fi
        if ! kill -0 "$pid" 2>/dev/null; then cat "$output/client.log" >&2; return 1; fi
        sleep .2
    done
    cat "$output/client.log" >&2
    echo "Timed out waiting for $needle" >&2
    return 1
}
win=$(timeout 60 xdotool search --sync --onlyvisible --all --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .4; }
key() { xdotool key "$@"; sleep .35; }
snap() { import -window "$win" "$output/$1.png"; }
waitForLog 'Shader loading animation painted:' 2
snap compiling
sleep .7
click 427 235
# World picker uses the first selected row. Record it in case of a UI change.
snap worlds
click 275 398
waitForLog "Mellow Overworld scene and post passes submitted: 8 frames; $label"
key F1
snap pack-pool
key F4
snap vanilla-pool
key F4
waitForLog "Mellow Overworld scene and post passes submitted: 8 frames; $label" 2
snap pack-restored
xdotool windowsize --sync "$win" 640 360
waitForLog "Mellow Overworld scene and post passes submitted: 8 frames; $label QSize(640, 360)"
snap pack-small
key F4
snap vanilla-small
key F4
waitForLog "Mellow Overworld scene and post passes submitted: 8 frames; $label QSize(640, 360)" 2
# Let the camera move for several frames so the water/history path consumes
# a previous camera matrix that differs from the current one.
xdotool keydown d
sleep .65
xdotool keyup d
sleep .4
snap pack-moved
if [[ ${QUARTZ_MELLOW_TEST_BAD_IMPORT:-0} == 1 ]]; then
    # Deliberately invalid authored GLSL. It reaches qsb and fails there.
    bad="$XDG_CONFIG_HOME/invalid-shader"
    mkdir -p "$bad/shaders"
    printf '#version 120\nvoid main() { gl_Position=ftransform(); }\n' >"$bad/shaders/final.vsh"
    printf '#version 120\nvoid main() { gl_FragColor=undefinedTestColor; }\n' >"$bad/shaders/final.fsh"
    xdotool windowsize --sync "$win" 854 480
    waitForLog "Mellow Overworld scene and post passes submitted: 8 frames; $label QSize(854, 480)" 3
    snap before-rejected-import
    key Escape
    click 372 254
    click 340 280
    click 500 170
    click 330 124
    dialog=$(timeout 8 xdotool search --sync --onlyvisible --all --pid "$pid" --name 'Choose OptiFine shader pack folder' | head -1)
    xdotool windowfocus "$dialog"
    sleep .35
    dialogGeometry=$(xdotool getwindowgeometry --shell "$dialog")
    dialogHeight=$(sed -n 's/^HEIGHT=//p' <<<"$dialogGeometry")
    dialogWidth=$(sed -n 's/^WIDTH=//p' <<<"$dialogGeometry")
    xdotool mousemove --window "$dialog" 300 "$((dialogHeight-62))" click 1
    xdotool key ctrl+a
    xdotool type -- "$bad"
    key Return
    if xdotool getwindowname "$dialog" >/dev/null 2>&1; then
        xdotool mousemove --window "$dialog" "$((dialogWidth-138))" "$((dialogHeight-22))" click 1
    fi
    waitForLog 'Shader pack could not be loaded: final.frag:'
    snap rejected-import
    grep -Fx "shaderPack=$pack" "$XDG_CONFIG_HOME/Quartz/Game.conf"
    [[ $(grep -Fc 'OptiFine shader pack loaded:' "$output/client.log") == 1 ]]
    [[ $(grep -Fc 'OptiFine shader pack applied:' "$output/client.log") == 5 ]]
    xdotool windowfocus "$win"
    key Escape Escape Escape Escape
    snap after-rejected-import
fi
grep -F "Graphics backend: $label" "$output/client.log"
grep -F "Mellow default Overworld shaders compiled: 16 programs" "$output/client.log"
awk '/Shader loading animation painted:/ { phases[$NF]=1 }
     /OptiFine shader pack loaded:/ { for (p in phases) n++; exit n<2 }
     END { if (n<2) exit 1; print n " distinct animation phases painted before activation" }' "$output/client.log"
grep -F "Mellow Overworld scene and post passes submitted: 8 frames;" "$output/client.log"
if grep -Eiq 'validation error|failed to|rendering without the pack|could not create graphics pipeline' "$output/client.log"; then
    # The optional video decoder probe is unrelated to the renderer.
    grep -Ei 'validation error|failed to|rendering without the pack|could not create graphics pipeline' "$output/client.log" |
        grep -vE 'Failed to open VDPAU backend|^Shader pack could not be loaded: final\.frag: QSpirvCompiler: Failed to parse shader$' &&
        exit 1 || true
fi
sha256sum -c "$output/zip-before.sha256"
python3 - "$output" <<'PY'
from pathlib import Path
from PIL import Image, ImageChops
from collections import Counter
import sys

out = Path(sys.argv[1])
def read(name):
    with Image.open(out/(name+'.png')) as im:
        return im.convert('RGB')

def difference(a,b,threshold):
    return sum(max(p)>threshold for p in ImageChops.difference(a,b).getdata())/(a.width*a.height)

for suffix in ('pool','small'):
    plain=read('vanilla-'+suffix)
    packed=read('pack-'+suffix)
    assert plain.size==packed.size
    w,h=plain.size
    print(f'{w}x{h}: pack vs vanilla (sky, scene, pool regions)')
    for name, region in (
        ('sky',(.04,.05,.96,.26)),('scene',(.04,.35,.96,.65)),('pool',(.28,.57,.72,.83))
    ):
        x0,y0,x1,y1=region
        box=(int(x0*w),int(y0*h),int(x1*w),int(y1*h))
        a,b=plain.crop(box),packed.crop(box)
        changed=difference(a,b,6)
        colors=len(Counter(b.getdata()))
        print(f'  {name}: {changed:.2%} different, {colors} colors')
        assert changed>.08 and colors>12,(suffix,name,changed,colors)
assert difference(read('pack-pool'),read('pack-restored'),24)<.3,'pack output did not return after recreation'
assert difference(read('pack-small'),read('pack-moved'),10)>.02,'camera motion did not affect rendering'
if (out/'after-rejected-import.png').exists():
    assert difference(read('before-rejected-import'),read('after-rejected-import'),24)<.3,'old pack was lost on compile failure'
PY
