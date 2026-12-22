#!/usr/bin/env bash
# Close the title window while the shader worker owns a live compiler child.
set -euo pipefail
build=$(realpath "${1:?pass the separate Quartz build directory}")
backend=${2:?pass opengl or vulkan}
pack=$(realpath "${3:?pass the original Mellow archive}")
out=$(realpath -m "${4:?pass an output directory}")
mkdir -p "$out"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb XDG_CONFIG_HOME
XDG_CONFIG_HOME=$(mktemp -d)
export XDG_DATA_HOME="$XDG_CONFIG_HOME/data" QUARTZ_SHADER_LOAD_TRACE=1
export QUARTZ_TEST_CHILD="$XDG_CONFIG_HOME/baker.pid"
export QUARTZ_QSB="$XDG_CONFIG_HOME/hold-baker"
export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}
pid=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf -- "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
mkdir -p "$XDG_CONFIG_HOME/Quartz"
cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<EOF
[General]
language=en_US
shaderPack=$pack
EOF
cat >"$QUARTZ_QSB" <<'EOF'
#!/bin/sh
printf '%s\n' "$$" >"$QUARTZ_TEST_CHILD"
exec sleep 25
EOF
chmod +x "$QUARTZ_QSB"
"$build/quartz" --"$backend" >"$out/close-$backend.log" 2>&1 &
pid=$!
win=$(timeout 15 xdotool search --sync --onlyvisible --all --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
for _ in {1..100}; do
    [[ ! -s $QUARTZ_TEST_CHILD ]] || break
    sleep .05
done
read -r baker <"$QUARTZ_TEST_CHILD"
kill -0 "$baker"
xdotool windowfocus "$win" mousemove --window "$win" 476 404 click 1
start=$SECONDS
while kill -0 "$pid" 2>/dev/null && (( SECONDS-start<3 )); do sleep .05; done
if kill -0 "$pid" 2>/dev/null; then echo "Quartz did not close while compiling" >&2; exit 1; fi
wait "$pid"
pid=
if kill -0 "$baker" 2>/dev/null; then echo "Shader Baker child was not reaped" >&2; exit 1; fi
echo "$backend: Quartz closed and reaped the active shader compiler in $((SECONDS-start)) s"
