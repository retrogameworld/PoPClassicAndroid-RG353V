#!/bin/bash
# Prince of Persia Classic (Android) port: first-start setup (run by "Prince of Persia Classic Android.sh").
# 1. finds your APK and OBB in gamedata/ (any names; also inside an .xapk/.apkm/.zip), checks the game code is the
#    version this port is made for, moves them to game/ and takes the game's libraries out of the APK (findgame.py),
# 2. converts the game's 3 AAC sound clips to MPEG audio into audio/ (the port's player reads MP3/MP2),
# 3. converts the game's 6 cut-scenes (H.264) to MPEG-1 into video/ (the port's video player), 640x428.
# The converter is a small ffmpeg build (install/ffmpeg, LGPL: licenses/). Done when game/.setup holds this port's
# VERSION; a new port version runs it again (your saves in data/ stay).
G="$GAMEDIR"; I="$G/install"; VER=$(cat "$G/VERSION" 2>/dev/null)
LOG="$G/setup.log"
say() { echo "$*"; echo "$*" > /dev/tty1 2>/dev/null; }
fail() { say ""; say "Setup stopped: $*"; say ""; say "Details: ports/popclassicandroid/setup.log"; sleep 15; exit 1; }

[ -f "$G/game/.setup" ] && [ "$(cat "$G/game/.setup")" = "$VER" ] && [ -f "$G/game/base.apk" ] && exit 0

printf "\033c" > /dev/tty1 2>/dev/null
say "Prince of Persia Classic port $VER: setting up (first start)"
say ""
: > "$LOG"
command -v python3 > /dev/null || fail "python3 is missing (PortMaster needs it too: update PortMaster)."

say "1/3 Looking for your APK and OBB in gamedata/..."
if ! python3 "$I/findgame.py" "$G" >> "$LOG" 2>&1; then
  why=$(grep '^FAIL: ' "$LOG" | tail -1 | cut -c7-)
  fail "${why:-the APK or OBB could not be read.}"
fi

FF="$I/ffmpeg"; chmod +x "$FF" 2>/dev/null
"$FF" -version > /dev/null 2>&1 || fail "the converter (install/ffmpeg) does not run on this system."

say "2/3 Converting the music clips..."
rm -rf "$G/audio"
( cd "$I/tmp" && find Extra/Audio -type f ) | while read -r f; do
  out="$G/audio/${f%.*}.mp3"; mkdir -p "$(dirname "$out")"
  echo "audio: $f" >> "$LOG"
  "$FF" -nostdin -v error -y -i "$I/tmp/$f" -c:a mp2 -b:a 192k -ar 44100 -f mp2 "$out" >> "$LOG" 2>&1 || echo "FAILED $f" >> "$LOG"
done
grep -q "^FAILED" "$LOG" && fail "a sound clip could not be converted."

say "3/3 Converting the cut-scenes (only this once)..."
rm -rf "$G/video"; mkdir -p "$G/video/Extra/Video"
n=0; total=$(ls "$I/tmp/Extra/Video/Mid/"*.mp4 2>/dev/null | wc -l)
[ "$total" -gt 0 ] || fail "the APK has no cut-scenes in assets/Extra/Video/Mid/."
for f in "$I/tmp/Extra/Video/Mid/"*.mp4; do
  n=$((n + 1)); name=$(basename "$f" .mp4); say "    $n/$total $name"
  out="$G/video/Extra/Video/$name.mpg"
  "$FF" -nostdin -v error -y -i "$f" -vf scale=640:428 -c:v mpeg1video -q:v 3 -c:a mp2 -b:a 160k -ar 44100 \
    -f mpeg "$out.part" >> "$LOG" 2>&1 && mv "$out.part" "$out" || fail "the cut-scene $name could not be converted."
done

rm -rf "$I/tmp"
echo "$VER" > "$G/game/.setup"
echo "setup done" >> "$LOG"
say ""; say "Done. Starting the game..."; sleep 2
printf "\033c" > /dev/tty1 2>/dev/null
exit 0
