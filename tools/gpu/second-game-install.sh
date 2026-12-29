#!/bin/bash
# second-game-install.sh (gpu, 2026-12-27, queue row 220: the second game's first start through the App GLD, the owner at the
# console; every start is the owner's). Run ON the Xbox as the login user, after second-game-stage.sh has put the App GLD's
# renderer folder in /tmp/second-game/f-app:
#   ssh xbox 'bash -s' < second-game-install.sh            install (SG_WINDOW=1: the four window keys into the settings file, B3)
#   ssh xbox 'bash -s remove' < second-game-install.sh     the icon, /tmp/second-game and the conf removed (the settings stay as they are)
#   ssh xbox 'bash -s restore' < second-game-install.sh    the settings file and the plist put back byte for byte from the copies aside
# It installs, for this boot only:
#   /tmp/second-game/                      the renderer folder, the conf, the wrapper application, the start script, the console file
#   ~/Desktop/Second game (App GLD).command   the game's program with GL_RESOURCES=/tmp/second-game/f-app/ (only this start sees the
#                                    folder); the start writes /Library/OSX360/XenosGLDApp.conf (`accelerated 0x100` and
#                                    `enter 1000000` for the game's program only) and removes it when the game has ended
# Before anything, the game's settings (its folder in ~/Library/Preferences/ and its plist) and any
# saved-game folder at the two usual places are copied aside ON the Xbox with ditto into the folder SG_ASIDE
# (never over an existing copy); only names and md5s are printed. Nothing of the game is changed, read or copied off the Xbox;
# no prompt is answered. Nothing touches /System/Library/Extensions or the boot stick.
set -u
# The game's own names come from outside the repository (second-game-stage.sh reads them from its names file and passes
# them): SG_NAME (its folder, program and preference folder), SG_INI (its settings file), SG_PLIST (its preferences plist),
# SG_ASIDE (the folder of the copies aside, which exists on the Xbox since row 220).
for v in SG_NAME SG_INI SG_PLIST SG_ASIDE; do eval "[ -n \"\${$v:-}\" ]" || { echo "second-game-install: $v not set (the stage script passes it): nothing done"; exit 2; }; done
K=/tmp/second-game
APP_MD5=${SG_APP_MD5:-80cb5020a11d36e5e99c9c237bb8a0b9}
GAME="/Applications/$SG_NAME"
PROG="$GAME/$SG_NAME.app/Contents/MacOS/$SG_NAME"
PREF="$HOME/Library/Preferences/$SG_NAME"; PLIST="$HOME/Library/Preferences/$SG_PLIST"
ASIDE=$SG_ASIDE
CONF=/Library/OSX360/XenosGLDApp.conf
running() { ps -axo command | grep -F "/Contents/MacOS/$SG_NAME" | grep -vq grep; }
if [ "${1:-}" = remove ]; then
  running && { echo "the game runs: nothing removed"; exit 1; }
  rm -f "$HOME/Desktop/Second game (App GLD).command"; rm -rf "$K"; rmdir /tmp/second-game.lock 2>/dev/null; sudo rm -f "$CONF"
  echo "icon left: $(ls "$HOME/Desktop" | grep -c 'Second game (App GLD)')"; echo "folder gone: $([ -e "$K" ] && echo 0 || echo 1)"; echo "conf gone: $([ -e "$CONF" ] && echo 0 || echo 1)"
  exit 0
fi
if [ "${1:-}" = restore ]; then
  running && { echo "the game runs: nothing put back"; exit 1; }
  [ -f "$ASIDE/$SG_INI" ] && cp -p "$ASIDE/$SG_INI" "$PREF/$SG_INI"
  [ -f "$ASIDE/$SG_PLIST" ] && cp -p "$ASIDE/$SG_PLIST" "$PLIST"
  for f in $SG_INI; do cmp -s "$ASIDE/$f" "$PREF/$f" && echo "$f: equal to the copy" || echo "$f: DIFFERS from the copy"; done
  cmp -s "$ASIDE/$SG_PLIST" "$PLIST" && echo "plist: equal to the copy" || echo "plist: DIFFERS from the copy"
  exit 0
fi
running && { echo "the game runs: nothing installed"; exit 1; }
[ -x "$PROG" ] || { echo "the game's program is not where row 220 names it: nothing installed"; exit 1; }
[ "$(md5 -q $K/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp 2>/dev/null)" = "$APP_MD5" ] || { echo "the App GLD in $K/f-app is not $APP_MD5: nothing installed"; exit 1; }
# B1: the settings and saves aside, once
if [ ! -e "$ASIDE" ]; then
  mkdir -p "$ASIDE" || exit 1
  [ -f "$PREF/$SG_INI" ] && ditto "$PREF/$SG_INI" "$ASIDE/$SG_INI"
  [ -f "$PLIST" ] && ditto "$PLIST" "$ASIDE/$SG_PLIST"
  for s in "$GAME/saves" "$HOME/Library/Application Support/$SG_NAME"; do
    [ -d "$s" ] && ditto "$s" "$ASIDE/saves-$(basename "$s" | tr ' ' '_')"
  done
fi
echo "aside in $ASIDE:"; (cd "$ASIDE" && find . -type f | sort | while read f; do echo "  $(md5 -q "$f")  $f"; done)
# B3 (the owner's word): the game in a window (the key names from the program's strings, their values a guess)
if [ "${SG_WINDOW:-0}" = 1 ]; then
  [ -f "$PREF/$SG_INI" ] || { echo "no $SG_INI: the window keys not written"; exit 1; }
  cr=0; grep -q "$(printf '\r')" "$ASIDE/$SG_INI" && cr=1      # the file's own line ends kept
  tr -d '\r' < "$ASIDE/$SG_INI" | awk 'BEGIN { s = 0 }
       /^\[/ { if (s) { print "FullScreen=0"; print "AllowWindowedMode=1"; print "Width=800"; print "Height=600" } s = ($0 ~ /^\[Graphics Options\]/); print; next }
       s && /^(FullScreen|AllowWindowedMode|Width|Height)=/ { next }
       { print }
       END { if (s) { print "FullScreen=0"; print "AllowWindowedMode=1"; print "Width=800"; print "Height=600" } }' > "$K/settings.ini.new"
  if [ $cr = 1 ]; then sed "s/\$/$(printf '\r')/" "$K/settings.ini.new" > "$K/settings.ini.cr" && mv "$K/settings.ini.cr" "$K/settings.ini.new"; fi
  grep -c '^FullScreen=0' "$K/settings.ini.new" | grep -qx 1 || { echo "the window keys did not land in [Graphics Options] once: $SG_INI not changed"; exit 1; }
  cp "$K/settings.ini.new" "$PREF/$SG_INI" && echo "$SG_INI [Graphics Options] now:" && awk '/^\[/ { s = ($0 ~ /Graphics Options/) } s' "$PREF/$SG_INI" | tr -d '\r' | sed 's/^/  /'
fi
FSF=; [ "${SG_FS:-0}" = 1 ] && FSF='fsformat 0x2\n'   # r50k (row 227): the full-screen format and drawable
printf "program \"%s\"\nrows top\nenter 1000000\naccelerated 0x100\n$FSF" "$PROG" > "$K/conf"
mkdir -p "$K/SecondGame-App.app/Contents/MacOS"
printf '#!/bin/sh\nexec env GL_RESOURCES=%s/f-app/ "%s" > %s/console.txt 2>&1\n' "$K" "$PROG" "$K" > "$K/SecondGame-App.app/Contents/MacOS/SecondGame-App"
chmod 755 "$K/SecondGame-App.app/Contents/MacOS/SecondGame-App"
printf '<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict><key>CFBundleExecutable</key><string>SecondGame-App</string><key>CFBundleIdentifier</key><string>org.osx360.second-game-app</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\n' > "$K/SecondGame-App.app/Contents/Info.plist"
printf "#!/bin/sh\nN='%s'\n" "$SG_NAME" > "$K/start.sh"
cat >> "$K/start.sh" <<'START'
# row 220: one start at a time; the conf only while the game runs; nothing answered for the owner
K=/tmp/second-game; L=/tmp/second-game.lock; CONF=/Library/OSX360/XenosGLDApp.conf
[ -d $K/f-app ] || { echo "The App GLD is not installed (a restart removes it)."; exit 1; }
mkdir $L 2>/dev/null || { echo "The game is already starting or running: this start does nothing."; exit 1; }
trap 'rmdir $L 2>/dev/null' EXIT
running() { ps -axo command | grep -F "/Contents/MacOS/$N" | grep -vq grep; }
running && { echo "The game already runs: this start does nothing."; exit 1; }
sudo cp $K/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF || { echo "The renderer's settings could not be written."; exit 1; }
date "+started %H:%M:%S" > $K/times.txt
echo "$N starts through the App GLD (Apple's renderer draws; expect it slow). This window stays behind."
open $K/SecondGame-App.app
t=0; while [ $t -lt 60 ] && ! running; do sleep 1; t=$((t + 1)); done
while running; do sleep 2; done
date "+ended %H:%M:%S" >> $K/times.txt
sudo rm -f $CONF
echo "The game has ended. You can close this window."
START
chmod 755 "$K/start.sh"
printf '#!/bin/sh\nexec /tmp/second-game/start.sh\n' > "$HOME/Desktop/Second game (App GLD).command"
chmod 755 "$HOME/Desktop/Second game (App GLD).command"
echo "installed: $K ($(ls "$K" | tr '\n' ' ')), App GLD $(md5 -q "$K/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp")"
echo "icon: $(ls "$HOME/Desktop" | grep 'Second game (App GLD)')"
tr '\n' ';' < "$K/conf" | sed 's/^/conf: /'; echo
