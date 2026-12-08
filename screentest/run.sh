#!/bin/bash
# Screen test, one scene: opens the stand-in store, which opens the console app with a game, and takes a picture of
# the screen about three times a second while writing down which app is in front and which windows are on the screen.
#
# run.sh <scene name> <open|direct> <outer: plain|element> <inner: plain|element>
set -u
SCENE="$1"; HOW="$2"; OUTER="$3"; INNER="$4"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$HERE/work"
OUT="$HERE/out/$SCENE"
rm -rf "$OUT"; mkdir -p "$OUT"

# A fresh copy of the console app for this scene, with the settings the scene asks for.
rm -rf "$WORK/scene"; mkdir -p "$WORK/scene"
cp -R "$WORK/DS.app" "$WORK/scene/DS.app"
APP="$WORK/scene/DS.app"
element() {   # no Dock icon, no menu bar of its own; Dock and menu bar stay away
  /usr/bin/plutil -replace LSUIElement -bool true "$1"
  /usr/bin/plutil -replace LSUIPresentationMode -integer 4 "$1"
}
[ "$OUTER" = element ] && element "$APP/Contents/Info.plist"
[ "$INNER" = element ] && element "$APP/Contents/Resources/melonDS.app/Contents/Info.plist"
/usr/bin/codesign --force --deep -s - "$APP" > "$OUT/sign.txt" 2>&1
/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f "$APP" > /dev/null 2>&1

head -c 4096 /dev/zero > "$WORK/game.nds"
LOG="$OUT/store.log"; : > "$LOG"
echo "scene=$SCENE how=$HOW outer=$OUTER inner=$INNER" > "$OUT/front.log"

open -n "$WORK/Store.app" --args "$HOW" "$APP" "$WORK/game.nds" "$LOG"

T0=$(date +%s)
N=0
while :; do
  NOW=$(( $(date +%s) - T0 ))
  [ "$NOW" -ge 40 ] && break
  F=$(printf '%03d' "$N")
  /usr/sbin/screencapture -x -t jpg "$OUT/$F.jpg" 2>> "$OUT/capture-errors.txt"
  FRONT="$(lsappinfo info -only name "$(lsappinfo front)" 2>/dev/null | tr -d '\n')"
  echo "$F t=${NOW}s front: $FRONT" >> "$OUT/front.log"
  echo "$F $("$WORK/windows")" >> "$OUT/windows.log"
  N=$((N + 1))
  # the scene is over once the store has gone again (after it was seen)
  if [ "$NOW" -ge 8 ] && ! pgrep -qf "Store.app/Contents/MacOS/store"; then break; fi
done
pkill -f "Store.app/Contents/MacOS/store" 2>/dev/null
pkill -f "melonDS.app/Contents/MacOS/melonDS" 2>/dev/null
sleep 2
cp "$HOME/Library/Application Support/DS/logs/"*.log "$OUT/" 2>/dev/null
for f in "$OUT"/*.jpg; do /usr/bin/sips -Z 1100 "$f" > /dev/null 2>&1; done
echo "scene $SCENE: $(ls "$OUT"/*.jpg 2>/dev/null | wc -l | tr -d ' ') pictures"
cat "$LOG"
