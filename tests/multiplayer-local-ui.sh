#!/usr/bin/env bash
set -euo pipefail
# A dedicated, disposable, loopback-only vanilla Java 1.8.9 test instance
# with spawn protection disabled. The script writes a fixture at y=190.
# xvfb-run -a bash tests/multiplayer-local-ui.sh build .local/multiplayer-1.8.9 opengl
root=$(cd "$(dirname "$0")/.." && pwd)
source "$root/tests/world-frame.sh"
build=$(realpath "${1:-$root/build}")
server=$(realpath "${2:-$root/.local/multiplayer-1.8.9}")
backend=${3:-opengl}
out=$(realpath -m "${4:-$build/multiplayer-check/$backend}")
port=${QUARTZ_TEST_PORT:-25565}
player="QuartzTest${RANDOM}"
export LC_ALL=C.UTF-8 QT_QPA_PLATFORM=xcb QUARTZ_SERVER_LIST_TRACE=1 QUARTZ_CHUNK_TRACE=1
if [[ $backend == vulkan ]]; then export MESA_VK_WSI_DEBUG=${MESA_VK_WSI_DEBUG:-sw}; fi
export QUARTZ_PROFILE_NAME="$player" QUARTZ_PROFILE_ID=00000000000000000000000000000001
export XDG_CONFIG_HOME=$(mktemp -d) XDG_DATA_HOME
XDG_DATA_HOME="$XDG_CONFIG_HOME/data"
pid=
fixture=
cleanup() {
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    if [[ -n $fixture ]]; then command "$fixture" || true; fi
    rm -rf "$XDG_CONFIG_HOME"
}
trap cleanup EXIT
[[ -p $server/console.in && -f $server/console.log ]]
grep -Eq '^server-ip=127[.]0[.]0[.]1$' "$server/server.properties"
grep -Eq '^online-mode=false$' "$server/server.properties"
kill -0 "$(cat "$server/server.pid")"
mkdir -p "$out" "$XDG_CONFIG_HOME/Quartz"
printf '%s\n' '[General]' 'language=en_US' 'guiScale=2' 'distance=3' 'bobbing=false' > "$XDG_CONFIG_HOME/Quartz/Game.conf"
log="$server/console.log"
start=$(wc -c < "$log")
command() { timeout 3 bash -c 'printf "%s\n" "$1" > "$2"' _ "$1" "$server/console.in"; }
since() { tail -c "+$((start+1))" "$log"; }
expect() {
    for _ in {1..100}; do
        if since | grep -Fq -- "$1"; then return; fi
        if ! kill -0 "$pid" 2>/dev/null; then break; fi
        sleep .12
    done
    since >&2
    cat "$out/quartz.log" >&2
    echo "Expected on the server: $1" >&2
    exit 1
}
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .35; }
chat() { xdotool key t; sleep .25; xdotool type "$1"; xdotool key Return; }
clientExpect() {
    for _ in {1..60}; do
        if grep -Eq -- "$1" "$out/quartz.log"; then return; fi
        sleep .12
    done
    cat "$out/quartz.log" >&2
    echo "Expected in Quartz: $1" >&2
    return 1
}
direct() {
    click 427 397
    xdotool key ctrl+a
    xdotool type "127.0.0.1:$port"
    xdotool key Return
    expect "$player joined the game"
    waitWorldFrame "$win" "$1"
}

"$build/quartz" "--$backend" > "$out/quartz.log" 2>&1 &
pid=$!
win=$(timeout 18 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .65
click 427 282
import -window "$win" "$out/server-list-empty.png"
click 620 397 # Add Server
xdotool key ctrl+a
xdotool type "Quartz local"
click 427 230
xdotool type "127.0.0.1:$port"
click 427 365
clientExpect "Server status:.*:$port.*47"
import -window "$win" "$out/server-list.png"
direct "$out/world.png"
grep -F 'Java 1.8.9 ready:' "$out/quartz.log"
grep -iF "Graphics backend: $backend" "$out/quartz.log"
chat "quartz-$backend-ready-$player"
expect "<$player> quartz-$backend-ready-$player"

command "tellraw $player {\"text\":\"$(printf 'Quartz wrap test %.0s' {1..9})\",\"color\":\"yellow\"}"
sleep .5
xdotool key t
sleep .35
import -window "$win" "$out/chat.png"
python3 - "$out/chat.png" <<'PY2'
from PIL import Image
import sys
p=Image.open(sys.argv[1]).convert("RGB").crop((0, 225, 640, 424))
ys=[y for y in range(p.height) if any(p.getpixel((x,y))==(255,255,85) for x in range(p.width))]
assert len(ys)>9 and max(ys)-min(ys)>=21, "Server-colored message did not render across multiple lines"
PY2
xdotool type 'Quartz draft'
xdotool key Up Down Return
expect "<$player> Quartz draft"
xdotool key t
sleep .25
xdotool type "Tab check ${player:0:9}"
xdotool key Tab
sleep .35
xdotool key Return
expect "<$player> Tab check $player"

command 'tellraw '"$player"' {"text":"Hover and shift click here","insertion":"Inserted by chat","hoverEvent":{"action":"show_text","value":{"text":"Original hover text","color":"aqua"}}}'
sleep .35
xdotool key t
sleep .35
height=$(xdotool getwindowgeometry --shell "$win" | sed -n 's/^HEIGHT=//p')
xdotool mousemove --window "$win" 24 "$((height-65))"
sleep .35
import -window "$win" "$out/chat-hover.png"
python3 - "$out/chat-hover.png" <<'PY'
from PIL import Image
import sys
p=Image.open(sys.argv[1]).convert("RGB")
region=p.crop((24,p.height-130,420,p.height-60))
assert any(color==(85,255,255) for _,color in region.getcolors(region.width*region.height)), "Chat did not render the server's cyan tooltip"
PY
xdotool keydown Shift_L
sleep .15
xdotool click 1
sleep .15
xdotool keyup Shift_L
import -window "$win" "$out/chat-insert.png"
xdotool key Return
expect "<$player> Inserted by chat"

read -r x z < <(since | python3 -c '
import math, re, sys
for line in sys.stdin:
    m=re.search(r"\b"+sys.argv[1]+r"\[.*logged in with entity id \d+ at \(([^,]+), [^,]+, ([^)]+)\)",line)
    if m:
        print(*(math.floor(float(p)) for p in m.groups()))
        break
' "$player")
# Keep the floor and target near the 256-block camera origin boundary.
z=253
stage_z=$((z+3))
# 1.8.9's console cannot place blocks in unloaded chunks. Stage the
# player at ground level first, including on a fresh disposable server.
command "tp $player $x 8 $z 0 0"
sleep 1.4
command "fill $((x-2)) 189 $((z-2)) $((x+4)) 189 $((z+15)) minecraft:stone"
fixture="fill $((x-2)) 189 $((z-2)) $((x+4)) 192 $((z+15)) minecraft:air"
command "fill $((x-2)) 190 $((z-2)) $((x+4)) 192 $((z+15)) minecraft:air"
command "setblock $x 191 $((z+4)) minecraft:stone"
command "gamemode creative $player"
command "tp $player $x 190 $z 0 0"
command "give $player minecraft:glass 8"
sleep 1.3
import -window "$win" "$out/fixture.png"
xdotool click 3
sleep .6
command "testforblock $x 191 $stage_z minecraft:glass"
expect "Successfully found the block at $x,191,$stage_z"
import -window "$win" "$out/placed.png"

xdotool click 1
sleep .6
start=$(wc -c < "$log")
command "testforblock $x 191 $stage_z minecraft:air"
expect "Successfully found the block at $x,191,$stage_z"
import -window "$win" "$out/broken.png"
python3 - "$out/placed.png" "$out/broken.png" <<'PY'
from PIL import Image, ImageChops
import sys
a, b=(Image.open(p).convert("RGB") for p in sys.argv[1:])
center=(a.width//2-80,a.height//2-80,a.width//2+80,a.height//2+80)
assert ImageChops.difference(a.crop(center),b.crop(center)).getbbox(), "No drawn block change"
PY

xdotool keydown w
sleep .9
xdotool keyup w
sleep .3
command "testfor @a[name=$player,x=$x,y=190,z=$((z+1)),dx=1,dy=1,dz=10]"
expect "Found $player"
clientExpect 'Camera origin changed; retained chunk meshes: [1-9][0-9]*'

# The server, not Quartz's local recipe logic, must record the crafted stack.
start=$(wc -c < "$log")
command "gamemode survival $player"
command "tp $player $x 190 $z 0 0"
command "replaceitem entity $player slot.hotbar.1 minecraft:log 1 0"
command "setblock $x 191 $((z+4)) minecraft:chest 2 replace"
sleep .9
xdotool key e
sleep .4
click 320 374 # log in hotbar slot 2
click 442 142 # top left of the 2 x 2 crafting grid
click 554 162 # result
click 320 374
import -window "$win" "$out/crafted.png"
xdotool key e
sleep .4
command "testfor $player {Inventory:[{Slot:1b,id:\"minecraft:planks\",Count:4b}]}"
expect "Found $player"

# Reopen the same stack through the server's container and store it in a chest.
start=$(wc -c < "$log")
xdotool click 3
sleep .6
click 320 374
click 283 124
import -window "$win" "$out/chest.png"
xdotool key e
sleep .4
command "testforblock $x 191 $((z+4)) minecraft:chest -1 {Items:[{Slot:0b,id:\"minecraft:planks\",Count:4b}]}"
expect "Successfully found the block at $x,191,$((z+4))"

xdotool key Escape
sleep .45
click 427 297
expect "$player left the game"

# A new connection must reopen the saved container and return the same stack.
start=$(wc -c < "$log")
click 427 90
click 218 397
expect "$player joined the game"
waitWorldFrame "$win" "$out/rejoin.png"
xdotool click 3
sleep .6
click 283 124
click 320 374
xdotool key e
sleep .4
command "testfor $player {Inventory:[{Slot:1b,id:\"minecraft:planks\",Count:4b}]}"
expect "Found $player"

# With a full inventory except two spaces in one arrow stack, vanilla takes
# the partial batch and consumes one set of inputs. The next result looks
# identical, but its previous click still has to reach the server.
command "setblock $x 191 $((z+4)) minecraft:crafting_table 0 replace"
for i in {0..8}; do command "replaceitem entity $player slot.hotbar.$i minecraft:stone 64"; done
for i in {0..26}; do command "replaceitem entity $player slot.inventory.$i minecraft:stone 64"; done
command "replaceitem entity $player slot.hotbar.2 minecraft:flint 64"
command "replaceitem entity $player slot.hotbar.3 minecraft:stick 64"
command "replaceitem entity $player slot.hotbar.4 minecraft:feather 64"
command "replaceitem entity $player slot.hotbar.8 minecraft:arrow 62"
sleep .7
xdotool click 3
sleep .65
for input in '356 124' '392 160' '428 196'; do
    read -r col row <<< "$input"
    click "$col" 374
    xdotool mousemove --window "$win" 326 "$row" click --repeat 2 --delay 330 3
    sleep .32
    click "$col" 374
done
import -window "$win" "$out/arrows-preview.png"
xdotool keydown Shift_L
click 514 160
xdotool keyup Shift_L
start=$(wc -c < "$log")
command "testfor $player {Inventory:[{Slot:8b,id:\"minecraft:arrow\",Count:64b}]}"
expect "Found $player"
start=$(wc -c < "$log")
xdotool mousemove --window "$win" 514 160 key q
sleep .4
command 'testfor @e[type=Item] {Item:{id:"minecraft:arrow",Count:4b}}'
expect 'Found item.item.arrow'
import -window "$win" "$out/arrows-taken.png"
xdotool key e
sleep .4

# Check the actual Use Entity packet by reading the pig's health server-side.
start=$(wc -c < "$log")
tag="QuartzMob$player"
command "tp $player $x 190 $z 0 18"
command "replaceitem entity $player slot.hotbar.0 minecraft:diamond_sword 1 0"
command "summon Pig $x 190 $((z+2)) {NoAI:1b,CustomName:\"$tag\"}"
sleep 1.0
xdotool click 1
sleep .4
command "testfor @e[name=$tag] {HealF:2.0f}"
expect "Found $tag"
command "kill @e[name=$tag]"

# A server-initiated disconnect must preserve the reason sent before EOF.
start=$(wc -c < "$log")
reason="Quartz end-to-end disconnect $player"
command "kick $player $reason"
expect "$player left the game"
for _ in {1..50}; do
    if grep -Fq "Java 1.8.9 disconnected: \"$reason\"" "$out/quartz.log"; then break; fi
    sleep .12
done
grep -F "Java 1.8.9 disconnected: \"$reason\"" "$out/quartz.log"
if grep -Fq 'QIODevice::read (QAbstractSocket): device not open' "$out/quartz.log"; then
    echo "Client tried to read a closed socket" >&2
    exit 1
fi
if [[ -d "$XDG_DATA_HOME/Quartz/Game/saves" ]] &&
   [[ -n $(find "$XDG_DATA_HOME/Quartz/Game/saves" -name world.json -print -quit) ]]; then
    echo "Multiplayer wrote a local world save" >&2
    exit 1
fi
echo "Verified server list, chat, movement across a camera origin, placement, breaking, crafting, chest inventory, rejoin, animal attack and disconnect ($backend, $player)"
