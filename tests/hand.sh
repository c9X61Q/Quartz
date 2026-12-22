#!/bin/bash
set -eu
export QT_QPA_PLATFORM=xcb
backend=$1
export XDG_CONFIG_HOME="$PWD/test-$backend"
./quartz "--$backend" >"$backend.log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
win=$(timeout 7 xdotool search --sync --onlyvisible --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
snap() { import -window "$win" "$backend-$1.png"; }
sleep .7
snap menu
xdotool mousemove --window "$win" 427 235 click 1
sleep .25
xdotool mousemove --window "$win" 565 398 click 1
sleep .25
xdotool mousemove --window "$win" 270 443 click 1
sleep .8
xdotool mousemove_relative -- 0 18
sleep .35
snap start
xdotool mousedown 1
sleep .69
snap grass
sleep .32
snap burst
xdotool mouseup 1
sleep 2.1
snap hole
xdotool mousemove_relative -- 0 65
sleep .35
xdotool click 3
sleep .45
xdotool key 6
sleep .6
snap brick
xdotool click 3
sleep .45
snap placed
xdotool key ctrl+q
sleep .65
snap arm
xdotool mousedown 1
sleep .13
snap swing
sleep 5.3
snap crack
xdotool mouseup 1
sleep .45
snap stop
xdotool mousemove_relative -- 110 25
sleep .35
snap turn
xdotool mousemove_relative -- -110 -25
sleep .35
xdotool key 9
sleep .5
snap sword
xdotool mousedown 3
sleep .2
snap guard
xdotool mouseup 3 key 7
sleep .55
snap pick
xdotool mousedown 1
sleep .42
snap mined
xdotool mouseup 1
xdotool key Escape
sleep .3
snap pause
cat "$backend.log"
grep -qi "Graphics backend: $backend" "$backend.log"
for pair in 'sword guard' 'pick mined' 'start brick' 'arm swing' 'arm crack' 'stop turn' 'grass hole'; do
    read -r a b <<< "$pair"
    diff=$(compare -metric AE "$backend-$a.png" "$backend-$b.png" null: 2>&1 || test $? = 1)
    echo "$pair diff $diff"
    test "$diff" -gt 100
done
