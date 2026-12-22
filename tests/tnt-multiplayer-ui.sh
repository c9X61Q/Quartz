#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25641 xvfb-run -a bash tests/tnt-multiplayer-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25641}
[[ $port != 25565 ]]
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
work=$(mktemp -d)
mkdir -p "$out" "$work/config/Quartz"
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
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzBlast
export QUARTZ_PROFILE_ID=00000000000000000000000000000051
cat >"$XDG_CONFIG_HOME/Quartz/Game.conf" <<'CONFIG'
[General]
language=en_US
guiScale=2
distance=2
bobbing=false
particles=2
CONFIG
cat >"$work/server.properties" <<EOF_SERVER
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
level-seed=231
generate-structures=false
gamemode=1
spawn-protection=0
view-distance=4
difficulty=0
EOF_SERVER
printf '%s\n' eula=true >"$work/eula.txt"
mkfifo "$work/console"
exec 9<>"$work/console"
(cd "$work"; exec "$java" -Xms192M -Xmx384M -jar "$jar" nogui <&9) >"$out/server.log" 2>&1 &
server=$!
expect() {
    local log=$1 needle=$2
    for _ in {1..160}; do
        if grep -Fq -- "$needle" "$log"; then return; fi
        kill -0 "$server" 2>/dev/null
        if [[ $pid ]]; then kill -0 "$pid" 2>/dev/null; fi
        sleep .15
    done
    tail -35 "$log" >&2
    echo "Missing: $needle" >&2
    return 1
}
expect "$out/server.log" 'Done ('
send 'gamerule doMobSpawning false'
send 'gamerule doDaylightCycle false'
send 'gamerule doTileDrops false'
send 'time set 6000'
"$build/quartz" "--$backend" >"$out/client.log" 2>&1 &
pid=$!
win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
sleep .65
click 427 282
click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"
xdotool key Return
expect "$out/server.log" 'QuartzBlast joined the game'
expect "$out/client.log" 'Java 1.8.9 ready:'
grep -iF "Graphics backend: $backend" "$out/client.log"
send 'tp QuartzBlast -16.5 9 -16.5 0 0'
sleep 1
send 'fill -22 189 -27 -10 189 0 minecraft:bedrock'
send 'setblock -18 190 -12 minecraft:gold_block'
send 'setblock -16 190 -12 minecraft:gold_block'
send 'setblock -19 190 -12 minecraft:bedrock'
send 'tp QuartzBlast -16.5 190 -16.5 0 0'
sleep 2
snap blocks
# The original server spawns object 50 and sends both damage/knockback
# and affected block packets. Use creative first so the comparison
# camera is fixed, and minimal particles to exercise the vanilla exception.
send 'summon PrimedTnt -16.5 190 -11.5 {Fuse:80b,Motion:[0.0d,0.0d,0.0d]}'
sleep 1.2
snap fuse-a
sleep .17
snap fuse-b
sleep 2
for i in {1..10}; do snap "blast-$i"; sleep .07; done
sleep 1
snap cleared
send 'testforblock -18 190 -12 minecraft:air'
send 'testforblock -16 190 -12 minecraft:air'
send 'testforblock -19 190 -12 minecraft:bedrock'
# A survival player must be moved by the packet, with no input. Enough
# resistance to survive but no cover obstructing the explosion ray.
send 'gamemode 0 QuartzBlast'
send 'effect QuartzBlast 11 20 4 true'
send 'tp QuartzBlast -16.5 190 -16.5 0 0'
sleep .8
send 'testfor @a[x=-17,y=190,z=-17,r=1,name=QuartzBlast]'
expect "$out/server.log" 'Found QuartzBlast'
send 'summon PrimedTnt -16.5 190 -12.5 {Fuse:3b,Motion:[0.0d,0.0d,0.0d]}'
sleep 1.25
send 'save-all'
expect "$out/server.log" 'Saved the world'
python3 - "$out" "$work/world/playerdata" <<'PY'
from pathlib import Path
from sys import argv
from PIL import Image
import gzip, struct
path=Path(argv[1])
data=gzip.decompress(next(Path(argv[2]).glob('*.dat')).read_bytes())
tag=b'\x09\x00\x03Pos\x06\x00\x00\x00\x03'
xyz=struct.unpack_from('>ddd',data,data.index(tag)+len(tag))
assert xyz[2] < -17., ("player failed to move away from blast",xyz)
print('Server observed player position after blast:',xyz)
def pixels(name, bounds):
    im=Image.open(path/(name+'.png')).convert('RGB')
    w,h=im.size
    crop=im.crop(tuple(int(unit*edge) for unit,edge in zip(bounds,(w,h,w,h))))
    return list(crop.get_flattened_data() if hasattr(crop,'get_flattened_data') else crop.getdata())
def color_count(name, bounds, condition):
    return sum(condition(r,g,b) for r,g,b in pixels(name,bounds))
def smoke_against_sky(name):
    sky=(.08,.12,.92,.46)
    return sum((p[2]-p[0])<15 and (q[2]-q[0])>30
               for p,q in zip(pixels(name,sky),pixels('cleared',sky)))
tnt=(.39,.53,.62,.79)
def red(r,g,b): return r>110 and r>1.4*g and r>1.4*b
fused=max(color_count('fuse-'+s,tnt,red) for s in 'ab')
assert fused>100 and color_count('blocks',tnt,red)<fused/4, fused
blocks=(.05,.51,.76,.79)
def gold(r,g,b): return r>150 and g>115 and r>1.75*b and g>1.5*b
before=color_count('blocks',blocks,gold)
after=color_count('cleared',blocks,gold)
assert before>150 and after<before/5, (before,after)
frames={s.stem:smoke_against_sky(s.stem) for s in path.glob('blast-*.png')}
assert max(frames.values())>3500, frames
print('Primed TNT red pixels:',fused,'Gold before/after:',(before,after),'Explosion frame differences:',frames)
PY
# Finally use the ordinary Minecraft interaction packets to ignite a block
# with a server-issued flint and steel. Spawn-by-command alone cannot test
# the wire item mapping or right-click route.
# The intersected front face must be strictly within survival's 4.5-block
# reach after combining horizontal and vertical distance.
send 'tp QuartzBlast -16.5 190 -15.5 0 18'
send 'replaceitem entity QuartzBlast slot.hotbar.0 minecraft:flint_and_steel 1 0'
send 'setblock -17 190 -12 minecraft:tnt'
sleep .7
snap ignite-aim
xdotool key 1 click 3
sleep .5
send 'testforblock -17 190 -12 minecraft:air'
expect "$out/server.log" 'Successfully found the block at -17,190,-12.'
