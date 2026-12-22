#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25673 xvfb-run -a bash tests/tripwire-multiplayer-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?backend}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25673}
[[ $port != 25565 && -z $(ss -Hltn "sport = :$port") ]]
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
work=$(mktemp -d)
pid= server=
send() { printf '%s\n' "$*" >&9; }
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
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
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzWire
export QUARTZ_PROFILE_ID=00000000000000000000000000000064
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=2' 'bobbing=false' >"$XDG_CONFIG_HOME/Quartz/Game.conf"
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
difficulty=0
EOF
printf '%s\n' eula=true >"$work/eula.txt"
mkfifo "$work/console"
exec 9<>"$work/console"
(cd "$work"; exec "$java" -Xms192M -Xmx384M -jar "$jar" nogui <&9) >"$out/server.log" 2>&1 &
server=$!
expect() {
    local log=$1 needle=$2 count=${3:-1}
    for _ in {1..120}; do
        if [[ $(grep -Fc -- "$needle" "$log" || true) -ge $count ]]; then return; fi
        kill -0 "$server"
        if [[ $pid ]]; then kill -0 "$pid"; fi
        sleep .15
    done
    tail -35 "$log" >&2
    echo "Missing: $needle ($count times)" >&2
    return 1
}
expect "$out/server.log" 'Done ('
send 'gamerule doMobSpawning false'
send 'gamerule doDaylightCycle false'
send 'time set 6000'
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .32; }
snap() { import -window "$win" "$out/$1.png"; }
sleep .65
click 427 282; click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"; xdotool key Return
expect "$out/server.log" 'QuartzWire joined the game'
expect "$out/client.log" 'Java 1.8.9 ready:'
send 'tp QuartzWire 48.5 8 47.5'
sleep .8
send 'fill 42 189 44 54 189 54 minecraft:stone'
send 'fill 44 190 53 44 192 53 minecraft:stone'
send 'setblock 44 190 50 minecraft:dispenser 3 replace {Items:[{Slot:0b,id:"minecraft:arrow",Count:6b}]}'
send 'setblock 45 190 50 minecraft:stone'
send 'setblock 46 190 50 minecraft:tripwire_hook 3'
send 'setblock 51 190 50 minecraft:stone'
send 'setblock 47 190 50 minecraft:tripwire'
send 'setblock 49 190 50 minecraft:tripwire'
send 'replaceitem entity QuartzWire slot.hotbar.0 minecraft:tripwire_hook 1'
send 'replaceitem entity QuartzWire slot.hotbar.1 minecraft:string 3'
send 'replaceitem entity QuartzWire slot.hotbar.2 minecraft:shears 1'
send 'tp QuartzWire 48.5 190 50.5 -90 28'
sleep .8
xdotool click 3; sleep .5
send 'testforblock 50 190 50 minecraft:tripwire_hook 1'
expect "$out/server.log" 'Successfully found the block at 50,190,50.'
send 'tp QuartzWire 48.5 190 47.5 0 28.5'
sleep .55
xdotool key 2; xdotool click 3; sleep .45
snap attached
send 'testforblock 46 190 50 minecraft:tripwire_hook 7'
expect "$out/server.log" 'Successfully found the block at 46,190,50.'
send 'testforblock 48 190 50 minecraft:tripwire 4'
expect "$out/server.log" 'Successfully found the block at 48,190,50.'
send 'tp QuartzWire 48.5 190 50.5 0 28.5'
sleep .75
snap powered
send 'testforblock 44 190 50 minecraft:dispenser 11 {Items:[{Slot:0b,id:"minecraft:arrow",Count:5b}]}'
expect "$out/server.log" 'Successfully found the block at 44,190,50.'
send 'testfor @e[type=Arrow] {pickup:1b}'
expect "$out/server.log" 'Found Arrow'
send 'tp QuartzWire 48.5 190 47.5 0 28.5'
sleep .85
xdotool key 3; xdotool click 1; sleep .75
snap cut
send 'testforblock 48 190 50 minecraft:air'
expect "$out/server.log" 'Successfully found the block at 48,190,50.' 2
send 'testforblock 44 190 50 minecraft:dispenser 3 {Items:[{Slot:0b,id:"minecraft:arrow",Count:5b}]}'
expect "$out/server.log" 'Successfully found the block at 44,190,50.' 2
send 'testfor QuartzWire {Inventory:[{Slot:2b,id:"minecraft:shears",Damage:1s}]}'
expect "$out/server.log" 'Found QuartzWire'
xdotool key 2; xdotool click 3; sleep .8
xdotool key 4; xdotool click 1; sleep .85
send 'testforblock 44 190 50 minecraft:dispenser 3 {Items:[{Slot:0b,id:"minecraft:arrow",Count:4b}]}'
expect "$out/server.log" 'Successfully found the block at 44,190,50.' 3
printf 'Passed %s tripwire placement, collision, shears and tamper pulse on Java 1.8.9.\n' "$backend"
