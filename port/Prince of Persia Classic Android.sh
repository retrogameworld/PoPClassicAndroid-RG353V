#!/bin/bash
# Prince of Persia Classic (Android 2.1, Ubisoft 2012) for the RG353V (https://github.com/retrogameworld/PoPClassicAndroid-RG353V)
# The game's own 32-bit ARM code from your APK, run by pophost (a small loader with the game's Java side written in
# C), drawn with OpenGL ES 1.1, the pad as an Xperia Play's keys. Your APK and OBB go in popclassicandroid/gamedata/:
# the first start sets them up (popclassicandroid/install/setup.sh).

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi
source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/popclassicandroid"
cd "$GAMEDIR" || exit 1
mkdir -p "$GAMEDIR/logs" "$GAMEDIR/data"
LOG=/tmp/popclassicandroid-log.txt
> $LOG
exec > >(tee $LOG) 2>&1
echo "Prince of Persia Classic: $CFW_NAME on $DEVICE_NAME, ${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

# First start (and after a port update): finds your APK and OBB in gamedata/, checks them, converts the cut-scenes
# and the sound clips. Stops here with a message on screen if something is missing.
GAMEDIR="$GAMEDIR" bash "$GAMEDIR/install/setup.sh" || { pm_finish; exit 1; }

# 32-bit userland
export LD_LIBRARY_PATH="$GAMEDIR/libs:/usr/lib/arm-linux-gnueabihf:/lib/arm-linux-gnueabihf:/usr/lib32:/lib32"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export AUDIODEV="${AUDIODEV:-default}"
[ -f "$GAMEDIR/port.env" ] && source "$GAMEDIR/port.env"

# clocks for the game (put back when it ends)
CPU_GOV=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)
GPU=/sys/devices/platform/fde60000.gpu/devfreq/fde60000.gpu/governor; GPU_GOV=$(cat $GPU 2>/dev/null)
putback() {
  [ -n "$CPU_GOV" ] && echo "$CPU_GOV" | $ESUDO tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor >/dev/null
  [ -n "$GPU_GOV" ] && echo "$GPU_GOV" | $ESUDO tee $GPU >/dev/null
  printf '\033[?25h' > /dev/tty1 2>/dev/null
  cp $LOG "$GAMEDIR/log.txt" 2>/dev/null; cp $LOG "$GAMEDIR/logs/log-$(date +%Y%m%d-%H%M%S).txt" 2>/dev/null
  ls -1t "$GAMEDIR/logs"/log-*.txt 2>/dev/null | tail -n +11 | xargs -r rm -f
  pm_finish
}
trap putback EXIT
if [ "${POP_PERF:-0}" = 1 ]; then   # ondemand holds 59-60 fps (2026-12-17); POP_PERF=1 in port.env for performance clocks
  echo performance | $ESUDO tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor >/dev/null
  echo performance | $ESUDO tee $GPU >/dev/null
fi

printf '\033[?25l\033c Loading...' > /dev/tty1 2>/dev/null
./pophost
echo "pophost exit $?"
