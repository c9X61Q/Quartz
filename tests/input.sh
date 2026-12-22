#!/bin/bash
set -eu
export QT_QPA_PLATFORM=xcb
export XDG_CONFIG_HOME=$(mktemp -d)
./quartz &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
win=$(timeout 6 xdotool search --sync --onlyvisible --name 'Minecraft 1.8.9' | head -1)
xdotool windowfocus "$win"
sleep .35
click() { xdotool mousemove --window "$win" "$1" "$2" click 1; sleep .2; }
snap() { sleep .25; import -window "$win" "$1.png"; }
click 320 397
click 570 280
click 600 69
snap controls
xdotool key Escape key Escape
sleep .2
click 420 235
click 565 398
click 270 443
sleep .4
xdotool key 6 mousedown 3
sleep .65
xdotool mouseup 3
snap held
xdotool key F1
snap hidden
# Exceed half the window width to exercise capture and recentering.
xdotool mousemove_relative -- 580 30
snap turned
if compare -metric AE hidden.png held.png null:; then exit 1; fi
if compare -metric AE turned.png hidden.png null:; then exit 1; fi
cat "$XDG_CONFIG_HOME/Quartz/Game.conf"
