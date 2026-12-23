#!/usr/bin/env bash
# Run on a dedicated display with a 1920x1080 drawable area.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?isolated Quartz build directory}")
backend=${2:?opengl or vulkan}
pack=$(realpath "${3:?original Mellow-v3.5.1.zip}")
out=$(realpath -m "${4:?capture directory}")
scenario=${5:?coast, slope, beach, or saved}
mode=${6:-mellow}
[[ $backend == opengl || $backend == vulkan ]]
[[ $mode == mellow || $mode == reference ]]
mkdir -p "$out"
if [[ -e $out/1 || -e $out/request ]]; then
    echo "Use a fresh capture directory: $out" >&2
    exit 1
fi
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb
export QUARTZ_QSB=${QUARTZ_QSB:-$root/.local/tools/qsb}
export QUARTZ_SCENE_TRACE="$out"
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    python3 -c 'import shutil,sys; shutil.rmtree(sys.argv[1])' "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
mkdir -p "$XDG_CONFIG_HOME/Quartz"
printf '[General]\nlanguage=en_US\ndistance=%s\nfov=%s\nbobbing=false\n' \
    "${QUARTZ_TRACE_DISTANCE:-4}" "${QUARTZ_TRACE_FOV:-70}" >"$XDG_CONFIG_HOME/Quartz/Game.conf"
python3 - "$XDG_DATA_HOME/Quartz/Game/saves/Overworld/world.json" "$scenario" <<'PY'
from pathlib import Path
import json, os, sys
p = Path(sys.argv[1])
p.parent.mkdir(parents=True)
if sys.argv[2]=='saved':
    state=json.loads(Path(os.environ['QUARTZ_TRACE_SAVE']).read_text())
    assert state['generator']=='default', 'expected a normal Overworld'
    state.update(name='Overworld', mode=1, flying=True)
else:
    pos, yaw, pitch = {
        'coast': ([-310.5, 88, -504.5], 135, 12),
        'slope': ([-351.5, 147, -564.5], 320, 44),
        'beach': ([-308.5, 67, -501.5], 135, 5),
    }[sys.argv[2]]
    state=dict(format=1, name='Overworld', seed='8675309', generator='default',
        populationVersion=8, mode=1, flying=True, position=pos, spawn=pos, yaw=yaw, pitch=pitch,
        inventory=[[0, 0]]*36, edits=[])
if os.environ.get('QUARTZ_TRACE_POSE'):
    x, y, z, yaw, pitch = map(float, os.environ['QUARTZ_TRACE_POSE'].split())
    state.update(position=[x, y - 1.62, z], yaw=yaw, pitch=pitch)
p.write_text(json.dumps(state))
PY
sha256sum "$pack" >"$out/pack.sha256"
selected=$pack
if [[ $mode == reference ]]; then
    # Pass through the regular Quartz renderer and expose its color/depth MRT
    # for readback. The Mellow run always uses the original archive above.
    selected=$XDG_CONFIG_HOME/scene-reference
    mkdir -p "$selected/shaders"
    cp "$root/tests/shader-packs/depth/shaders/final.vsh" "$selected/shaders/"
    cat >"$selected/shaders/final.fsh" <<'GLSL'
#version 130
uniform sampler2D colortex0;
uniform sampler2D depthtex0;
void main() {
    vec2 uv=gl_TexCoord[0].xy;
    if (texture(depthtex0,uv).r<0.) discard;
    gl_FragColor=texture(colortex0,uv);
}
GLSL
fi
cd "$XDG_CONFIG_HOME"
"$build/quartz" --"$backend" --shader-pack "$selected" >"$out/client.log" 2>&1 &
pid=$!
waitForLog() {
    local needle=$1 count=${2:-1}
    local limit=$((SECONDS+${QUARTZ_TRACE_TIMEOUT:-80}))
    while (( SECONDS<limit )); do
        if [[ $(grep -Fc "$needle" "$out/client.log" || true) -ge $count ]]; then return; fi
        kill -0 "$pid"
        sleep .15
    done
    tail -45 "$out/client.log" >&2
    echo "Timed out waiting for $needle" >&2
    return 1
}
win=$(timeout 25 xdotool search --sync --onlyvisible --all --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
waitForLog 'OptiFine shader pack loaded:'
xdotool mousemove --window "$win" 427 235 click 1
sleep .5
xdotool key Return
waitForLog 'OptiFine shader pack applied:'
xdotool windowsize --sync "$win" 1920 1080
waitForLog 'QSize(1920, 1080)'
sleep .7
xdotool key F1
sleep .4
capture() {
    local id=$1 last=${2:-}
    mkdir "$out/request"
    waitForLog "Scene capture \"$out/$id\""
    if [[ -n $last ]]; then waitForLog "Scene readback \"$out/$id/$last\" QSize(1920, 1080)"; fi
    import -window "$win" "$out/$id/screen.png"
}
if [[ $mode == reference ]]; then
    capture 1 reference-depth
else
    capture 1 world-color
    if [[ ${QUARTZ_TRACE_MOVEMENT:-1} == 1 ]]; then
        xdotool keydown d
        sleep .9
        xdotool keyup d
        sleep 2
        capture 2 world-color
    fi
fi
next=2
if [[ -d $out/2 ]]; then next=3; fi
xdotool key F4
sleep .4
capture "$next"
if [[ $mode == mellow && ${QUARTZ_TRACE_REENABLE:-0} == 1 ]]; then
    submitted=$(grep -Fc 'Mellow Overworld scene and post passes submitted:' "$out/client.log")
    xdotool key F4
    waitForLog 'Mellow Overworld scene and post passes submitted:' "$((submitted+1))"
    capture "$((next+1))" world-color
fi
grep -E 'Graphics backend:|^Scene capture' "$out/client.log"
if grep -Ei 'validation error|texture sampling with optimal tiling|rendering without the pack' "$out/client.log"; then
    exit 1
fi
sha256sum -c "$out/pack.sha256"
