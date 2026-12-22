#!/usr/bin/env bash
set -euo pipefail
# Requires Xvfb, xdotool, ImageMagick, Pillow, Java 8 and Mojang's 1.8.9 server JAR.
# QUARTZ_TEST_PORT=25579 xvfb-run -a bash tests/mob-model-multiplayer-ui.sh build opengl
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:-$root/build}")
backend=${2:-opengl}
out=$(realpath -m "${3:-$build/mob-model-multiplayer/$backend}")
server_jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
port=${QUARTZ_TEST_PORT:-25579}
mkdir -p "$out"
work=$(mktemp -d)
pid= server=
cleanup() {
    if [[ $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    if [[ $server ]]; then
        command_server stop 2>/dev/null || true
        for _ in {1..40}; do
            if ! kill -0 "$server" 2>/dev/null; then break; fi
            sleep .1
        done
        kill -KILL "$server" 2>/dev/null || true
        wait "$server" 2>/dev/null || true
    fi
    rm -rf "$work"
}
trap cleanup EXIT
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" QUARTZ_PROFILE_NAME=QuartzMobTest
export QUARTZ_PROFILE_ID=00000000000000000000000000000001
mkdir -p "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
printf '%s\n' 'eula=true' > "$work/eula.txt"
cat > "$work/server.properties" <<EOF
server-ip=127.0.0.1
server-port=$port
online-mode=false
level-type=FLAT
level-seed=231
generate-structures=false
gamemode=0
spawn-protection=0
view-distance=4
difficulty=2
allow-nether=false
EOF
mkfifo "$work/console"
exec 9<> "$work/console"
command_server() { printf '%s\n' "$*" >&9; }
log="$out/server.log"
(cd "$work"; exec "$java" -Xms256M -Xmx512M -jar "$server_jar" nogui <&9) >"$log" 2>&1 &
server=$!
expect() {
    for _ in {1..100}; do
        if grep -Fq -- "$1" "$log"; then return; fi
        if ! kill -0 "$server" 2>/dev/null || { [[ $pid ]] && ! kill -0 "$pid" 2>/dev/null; }; then break; fi
        sleep .15
    done
    tail -60 "$log" >&2
    echo "Missing server output: $1" >&2
    return 1
}
expect 'Starting minecraft server version 1.8.9'
expect 'Done ('
command_server gamerule doMobSpawning false
command_server gamerule doDaylightCycle false
command_server time set 15000
"$build/quartz" "--$backend" > "$out/quartz.log" 2>&1 &
pid=$!
win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
snap() { import -window "$win" "$out/$1.png"; }
sleep .65
click 427 282
click 427 397
xdotool key ctrl+a
xdotool type "127.0.0.1:$port"
xdotool key Return
expect 'QuartzMobTest joined the game'
for _ in {1..60}; do
    if grep -Fq 'Graphics backend:' "$out/quartz.log"; then break; fi
    sleep .15
done
grep -F 'Java 1.8.9 ready:' "$out/quartz.log"
grep -iF "Graphics backend: $backend" "$out/quartz.log"
snap world

# Keep these blocks high above the flat air so no terrain can cover the models.
command_server 'tp QuartzMobTest 0.5 8 0.5 0 0'
sleep 1
command_server 'fill -4 189 -4 4 189 8 minecraft:stone'
command_server 'replaceitem entity QuartzMobTest slot.hotbar.0 minecraft:diamond_sword'
command_server 'tp QuartzMobTest 0.5 190 0.5 0 27'
sleep .8
snap spider-empty
command_server 'summon Spider 0 190 2.65 {NoAI:1b,PersistenceRequired:1b,CustomName:"QuartzSpider",Rotation:[180.0f,0.0f]}'
sleep .8
snap spider
xdotool click --delay 5 1
sleep .18
snap spider-hurt
# Ray is offset .5 from the spider's center. The former .3 + .1
# fallback box missed it; wc's .7 + .1 box intersects it.
command_server 'testfor @e[name=QuartzSpider] {HealF:8.0f}'
expect 'Found QuartzSpider'
command_server 'kill @e[name=QuartzSpider]'
command_server 'tp QuartzMobTest 0.5 190 0.5 0 10'
sleep .8
snap skeleton-empty
command_server 'summon Skeleton 0.5 190 2.85 {NoAI:1b,PersistenceRequired:1b,CustomName:"QuartzSkeleton",Rotation:[180.0f,0.0f],Equipment:[{id:"minecraft:bow",Count:1b},{},{},{},{}]}'
sleep .8
snap skeleton-bow
command_server 'replaceitem entity @e[name=QuartzSkeleton] slot.weapon minecraft:air'
sleep .8
snap skeleton-unarmed
xdotool click 1
sleep .4
command_server 'testfor @e[name=QuartzSkeleton] {HealF:12.0f}'
expect 'Found QuartzSkeleton'
command_server 'kill @e[name=QuartzSkeleton]'
command_server 'summon Skeleton 0.5 190 2.85 {SkeletonType:1b,NoAI:1b,CustomName:"QuartzWither",Rotation:[180.0f,0.0f],Equipment:[{id:"minecraft:stone_sword",Count:1b},{},{},{},{}]}'
sleep .8
snap wither-skeleton
command_server 'kill @e[name=QuartzWither]'
command_server 'tp QuartzMobTest 0.5 190 0.5 0 31'
sleep .8
snap cave-empty
command_server 'summon CaveSpider 0.5 190 2.65 {NoAI:1b,CustomName:"QuartzCaveSpider",Rotation:[180.0f,0.0f]}'
sleep .8
snap cave-spider
xdotool click 1
sleep .4
command_server 'testfor @e[name=QuartzCaveSpider] {HealF:4.0f}'
expect 'Found QuartzCaveSpider'
command_server 'kill @e[name=QuartzCaveSpider]'

# Arrow motion and disappearance must be visible from the packets of a real
# 1.8.9 connection. Use a wall and no live mobs so the model is the only change.
command_server 'tp QuartzMobTest 0.5 190 0.5 0 9'
command_server 'setblock 1 191 3 minecraft:stone'
sleep 1.25
snap arrow-empty
command_server 'summon Arrow -1.0 191.62 3.4 {Motion:[1.25d,0.0d,0.0d],pickup:0b}'
command_server 'testfor @e[type=Arrow]'
expect 'Found Arrow'
sleep .75
snap arrow-embedded
command_server 'kill @e[type=Arrow]'
sleep .55
snap arrow-removed

# Use a real tile-entity update to change the miniature model in an existing
# cage. The vanilla server must still own the delay, births and removals.
command_server 'tp QuartzMobTest 0.5 190 0.5 0 26'
command_server 'setblock 0 190 3 minecraft:mob_spawner 0 replace {EntityId:"Skeleton",Delay:600s,MaxNearbyEntities:6s,RequiredPlayerRange:0s}'
sleep 1.1
snap cage-skeleton
command_server 'blockdata 0 190 3 {EntityId:"Spider"}'
sleep .6
snap cage-spider
command_server 'blockdata 0 190 3 {EntityId:"Zombie",MinSpawnDelay:1000s,MaxSpawnDelay:1000s,SpawnCount:1s,Delay:0s,RequiredPlayerRange:16s,SpawnData:{NoAI:1b,CustomName:"QuartzCageMob"}}'
sleep 1.6
command_server 'testfor @e[name=QuartzCageMob]'
expect 'Found QuartzCageMob'
snap cage-active
command_server 'setblock 0 190 3 minecraft:air'
command_server 'testforblock 0 190 3 minecraft:air'
expect 'Successfully found the block at 0,190,3'
command_server 'kill @e[name=QuartzCageMob]'
sleep 2.3
snap cage-removed

# ib/hc affects the local HUD only; the vanilla server owns health loss.
snap poison-before
command_server 'effect QuartzMobTest 19 7 0 true'
sleep .4
snap poison-on
command_server 'effect QuartzMobTest clear'
sleep .65
snap poison-off

python3 - "$out" <<'PY'
from PIL import Image, ImageChops
from pathlib import Path
from sys import argv
def frame(name):
    return Image.open(Path(argv[1]) / (name + ".png")).convert("RGB").crop((205, 28, 580, 345))
def differs(a,b,minimum):
    delta=ImageChops.difference(frame(a), frame(b)).convert("L").point(lambda x: 255 if x>3 else 0)
    changed=delta.histogram()[255]
    assert changed>=minimum,(a,b,changed)
differs("spider","spider-empty",1200)
differs("spider","spider-hurt",800)
differs("skeleton-unarmed","skeleton-empty",500)
differs("skeleton-bow","skeleton-unarmed",100)
differs("wither-skeleton","skeleton-unarmed",800)
differs("cave-spider","cave-empty",300)
differs("arrow-embedded","arrow-empty",12)
differs("arrow-embedded","arrow-removed",12)
differs("cage-skeleton","cage-spider",100)
differs("cage-active","cage-removed",1200)
rgb=frame("spider").tobytes()
red=sum(r>110 and r>2*g and r>2*b for r,g,b in zip(rgb[::3],rgb[1::3],rgb[2::3]))
assert red>=25,("Missing emissive eyes",red)
def poison_heart_pixels(name):
    hearts=Image.open(Path(argv[1])/(name+".png")).convert("RGB").crop((244,402,278,420))
    # Exact opaque pixels from the 1.8.9 icons.png poison sprite.
    palette={(148,120,24),(139,135,18),(104,83,8)}
    return sum(count for count,rgb in hearts.getcolors(hearts.width*hearts.height) if rgb in palette)
before,on,off=map(poison_heart_pixels,("poison-before","poison-on","poison-off"))
assert on>max(before,off)+30,("Poison didn't change the first two hearts",before,on,off)
PY
printf 'Verified Java 1.8.9 mobs, equipment, melee damage, arrow embed/removal, spawner changes and poison HUD (%s)\n' "$backend"
