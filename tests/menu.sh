#!/bin/bash
set -eu
export QT_QPA_PLATFORM=xcb
export XDG_CONFIG_HOME="$PWD/test-config"
./quartz-launcher &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
window() {
    timeout 6 xdotool search --onlyvisible --sync --name "$1" | head -1
}
launcher=$(window 'Quartz Launcher')
sleep .4
import -window "$launcher" launcher.png
xdotool mousemove --window "$launcher" 775 502 click 1
game=$(window 'Minecraft 1.8.9')
sleep .5
import -window "$game" menu.png
xdotool mousemove --window "$game" 320 397 click 1
sleep .2
import -window "$game" options.png
xdotool key --window "$game" Escape
sleep .2
xdotool mousemove --window "$game" 530 397 click 1
sleep .4
test "$(window 'Quartz Launcher')" = "$launcher"
