#!/usr/bin/env bash
# QUARTZ_TEST_PORT=25645 xvfb-run -a bash tests/item-drops-multiplayer-ui.sh build opengl OUT
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(realpath "${1:?build directory}")
backend=${2:?opengl or vulkan}
out=$(realpath -m "${3:?output directory}")
port=${QUARTZ_TEST_PORT:-25645}
[[ $port != 25565 ]]
jar=$(realpath "${QUARTZ_TEST_SERVER_JAR:-$root/.local/multiplayer-1.8.9/server.jar}")
java=${QUARTZ_TEST_JAVA:-/usr/lib/jvm/temurin-8/bin/java}
work=$(mktemp -d)
mkdir -p "$out"
server= capture=
pids=()
send() { printf '%s\n' "$*" >&9; }
cleanup() {
    if [[ $capture ]]; then kill "$capture" 2>/dev/null || true; wait "$capture" 2>/dev/null || true; fi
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
difficulty=0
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
    local name=$1 id=$2
    mkdir -p "$work/$name/Quartz"
    printf '%s\n' '[General]' language=en_US guiScale=2 distance=2 bobbing=false particles=2 >"$work/$name/Quartz/Game.conf"
    XDG_CONFIG_HOME="$work/$name" XDG_DATA_HOME="$work/$name/data" QUARTZ_PROFILE_NAME="$name" \
        QUARTZ_PROFILE_ID="$id" "$build/quartz" "--$backend" >"$out/$name.log" 2>&1 &
    local pid=$!
    pids+=("$pid")
    win=$(timeout 20 xdotool search --sync --onlyvisible --pid "$pid" --name 'Minecraft 1.8.9' | head -1)
    xdotool windowraise "$win" windowfocus "$win"
    sleep .65
    xdotool mousemove --window "$win" 427 282 click 1
    sleep .4
    xdotool mousemove --window "$win" 427 397 click 1
    sleep .4
    xdotool key ctrl+a
    xdotool type "127.0.0.1:$port"
    xdotool key Return
    sleep .5
    import -window "$win" "$out/$name-connecting.png"
    expect "$out/server.log" "$name joined the game"
    expect "$out/$name.log" 'Java 1.8.9 ready:'
    grep -iF "Graphics backend: $backend" "$out/$name.log"
}
expect "$out/server.log" 'Done ('
send 'gamerule doMobSpawning false'
send 'gamerule doDaylightCycle false'
send 'time set 6000'
client QuartzWatcher 00000000000000000000000000000051
watch=$win
xdotool key Escape
sleep .4
client QuartzPicker 00000000000000000000000000000052
pick=$win
xdotool key Escape
sleep .4
send 'tp QuartzWatcher -17.5 9 -22.5 0 11'
send 'tp QuartzPicker -17.5 9 -17.5 0 11'
sleep 1.5
send 'fill -25 189 -26 -11 189 -10 minecraft:bedrock'
expect "$out/server.log" 'blocks filled'
send 'tp QuartzWatcher -17.5 190 -22.5 0 11'
send 'tp QuartzPicker -17.5 190 -17.5 0 11'
xdotool windowraise "$watch" windowfocus "$watch"
xdotool key Escape
sleep 1
send 'summon Item -16.5 190 -17.5 {Item:{id:"minecraft:diamond",Count:7b,Damage:0s},Motion:[0d,0d,0d],PickupDelay:100s}'
expect "$out/server.log" 'Object successfully summoned'
sleep .5
import -window "$watch" "$out/other-before.png"
ffmpeg -hide_banner -loglevel error -y -threads 1 -f x11grab -framerate 50 -window_id "$watch" \
    -i "$DISPLAY" -t 6 -c:v ffv1 -threads 1 "$out/other-pickup.mkv" >"$out/capture.log" 2>&1 &
capture=$!
wait "$capture"
capture=
python3 - "$out" <<'PY'
from pathlib import Path
import statistics, subprocess, sys
from PIL import Image

out = Path(sys.argv[1])
movie = str(out / "other-pickup.mkv")
# Look just to the left of the player model, below the sky and away from
# the HUD. Only the diamond has bright cyan pixels here.
w,h = 110,65
pixels = subprocess.Popen(
    ["ffmpeg","-v","error","-i",movie,"-vf",f"crop={w}:{h}:328:223","-pix_fmt","rgb24","-f","rawvideo","-"],
    stdout=subprocess.PIPE,
)
frames = []
while raw := pixels.stdout.read(w*h*3):
    image = Image.frombytes("RGB", (w,h), raw)
    pixels_in_frame = image.get_flattened_data() if hasattr(image,"get_flattened_data") else image.getdata()
    colored = [(i%w,i//w) for i,(r,g,b) in enumerate(pixels_in_frame)
               if g>145 and b>123 and g-r>45 and 100*g>=92*b]
    if len(colored)>6:
        frames.append((statistics.mean(x for x,y in colored),statistics.mean(y for x,y in colored)))
    else:
        frames.append(None)
assert pixels.wait()==0
visible = [i for i,p in enumerate(frames) if p is not None]
assert len(visible)>50, "The ground item was not visible long enough"
last = visible[-1]
assert last<len(frames)-20,"The ground item did not disappear after pickup"
baseline = [p for p in frames[last-28:last-10] if p is not None]
assert baseline, "No stable ground position"
x0 = statistics.median(p[0] for p in baseline)
y0 = statistics.median(p[1] for p in baseline)
flight = [i for i in range(last-9,last+1)
          if (p:=frames[i]) is not None and p[0]>x0+17 and p[1]<y0-6]
assert len(flight)>=2, "The item disappeared without visible travel toward the collector"
subprocess.run(["ffmpeg","-y","-v","error","-i",movie,"-vf",f"select=eq(n\\,{flight[0]})",
                "-frames:v","1",str(out / "other-during.png")],check=True)
print("Recorded the diamond traveling toward the other player before disappearing.")
PY
send 'testfor QuartzPicker {Inventory:[{Slot:0b,id:"minecraft:diamond",Count:7b}]}'
expect "$out/server.log" 'Found QuartzPicker'
import -window "$watch" "$out/other-after.png"
xdotool key Escape
xdotool windowraise "$pick" windowfocus "$pick"
xdotool key Escape e
sleep .5
import -window "$pick" "$out/other-inventory.png"
xdotool key Escape
xdotool key Escape
xdotool windowraise "$watch" windowfocus "$watch"
xdotool key Escape
send 'summon Item -17.5 190 -21.5 {Item:{id:"minecraft:apple",Count:5b,Damage:0s},Motion:[0d,0d,0d],PickupDelay:40s}'
sleep 3
send 'testfor QuartzWatcher {Inventory:[{Slot:0b,id:"minecraft:apple",Count:5b}]}'
expect "$out/server.log" 'Found QuartzWatcher'
xdotool key e
sleep .5
import -window "$watch" "$out/own-inventory.png"
echo 'The original server confirmed both Quartz inventories after its collect packets.'
