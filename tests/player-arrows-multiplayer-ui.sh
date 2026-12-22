#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25665 xvfb-run -a -s '-screen 0 1800x600x24' bash tests/player-arrows-multiplayer-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25665}
[[ $port != 25565 ]]
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
work=$(mktemp -d)
mkdir -p "$out"
server=
pids=()
send() { printf '%s\n' "$*" >&9; }
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; done
    if [[ $server ]] && kill -0 "$server" 2>/dev/null; then
        send stop || true
        for _ in {1..40}; do kill -0 "$server" 2>/dev/null || break; sleep .1; done
        kill "$server" 2>/dev/null || true
        wait "$server" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 MESA_VK_WSI_DEBUG=sw
cat >"$work/server.properties" <<EOF
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
level-seed=231
generate-structures=false
gamemode=0
spawn-protection=0
view-distance=4
difficulty=1
pvp=true
EOF
printf '%s\n' eula=true >"$work/eula.txt"
mkfifo "$work/console"
exec 9<>"$work/console"
(cd "$work"; exec "$java" -Xms192M -Xmx384M -jar "$jar" nogui <&9) >"$out/server.log" 2>&1 &
server=$!
expect() {
    for _ in {1..160}; do
        if grep -Fq -- "$2" "$1"; then return; fi
        kill -0 "$server" 2>/dev/null
        sleep .15
    done
    tail -35 "$1" >&2
    echo "Missing: $2" >&2
    return 1
}
client() {
    local name=$1 left=$2 id=$3
    mkdir -p "$work/$name/Quartz"
    printf '%s\n' '[General]' language=en_US guiScale=2 distance=2 bobbing=false particles=2 pauseOnBlur=false >"$work/$name/Quartz/Game.conf"
    XDG_CONFIG_HOME="$work/$name" XDG_DATA_HOME="$work/$name/data" QUARTZ_PROFILE_NAME="$name" \
        QUARTZ_PROFILE_ID="$id" "$build/quartz" "--$backend" >"$out/$name.log" 2>&1 &
    local pid=$!
    pids+=("$pid")
    win=$(timeout 20 xdotool search --sync --all --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowmove "$win" "$left" 0
    xdotool windowraise "$win" windowfocus "$win"
    sleep .65
    xdotool mousemove --window "$win" 427 282 click 1
    sleep .4
    xdotool mousemove --window "$win" 427 397 click 1
    sleep .4
    xdotool key ctrl+a
    xdotool type "127.0.0.1:$port"
    xdotool key Return
    expect "$out/server.log" "$name joined the game"
    expect "$out/$name.log" 'Java 1.8.9 ready:'
    grep -iF "Graphics backend: $backend" "$out/$name.log"
    xdotool key Escape
    sleep .4
}
focus() {
    xdotool windowraise "$1" windowfocus "$1"
    sleep .25
}
resume() {
    focus "$1"
    xdotool mousemove --window "$1" 427 155 click 1
    sleep .35
}
snap() { import -window "$1" "$out/$2.png"; }
inventory() {
    for x in 170 354 560; do
        xdotool mousemove --window "$target" "$x" 165
        sleep .22
        snap "$target" "inventory-$1-$x"
    done
}
expect "$out/server.log" 'Done ('
send 'gamerule doMobSpawning false'
send 'gamerule naturalRegeneration false'
send 'gamerule doDaylightCycle false'
send 'time set 6000'
send 'scoreboard objectives add hp health'
client QuartzArcher 0 00000000000000000000000000000161
archer=$win
client QuartzTarget 900 00000000000000000000000000000162
target=$win
send 'tp QuartzArcher -17.5 4 -22.5 0 6'
send 'tp QuartzTarget -17.5 4 -18.5 180 0'
sleep 1.4
send 'fill -25 189 -26 -11 189 -10 minecraft:bedrock'
expect "$out/server.log" 'blocks filled'
position() {
    send 'tp QuartzArcher -17.5 190 -22.5 0 6'
    send 'tp QuartzTarget -17.5 190 -18.5 180 0'
    sleep 1
}
position
send 'replaceitem entity QuartzArcher slot.hotbar.0 minecraft:bow'
send 'replaceitem entity QuartzArcher slot.hotbar.1 minecraft:arrow 3'
resume "$target"
xdotool key F5
sleep .55
snap "$target" f5-before
xdotool key e
sleep .45
inventory before
xdotool key e Escape
sleep .35
resume "$archer"
snap "$archer" remote-before
xdotool mousedown 3
sleep .76
xdotool mouseup 3
sleep 1.15
send 'testfor @a[name=QuartzTarget,score_hp=19]'
expect "$out/server.log" 'Found QuartzTarget'
# Restore the pre-shot pose and camera after the server applies knockback.
position
snap "$archer" remote-hit
xdotool key Escape
sleep .35
resume "$target"
snap "$target" f5-hit
xdotool key e
sleep .45
inventory hit
# With a single arrow the original server clears watcher 9 after 580 ticks.
sleep 31
inventory decayed
xdotool key e
sleep .55
snap "$target" f5-decayed
xdotool key Escape
sleep .35
resume "$archer"
snap "$archer" remote-decayed
python3 "$root/tests/player-arrows-pixels.py" "$out" multiplayer
