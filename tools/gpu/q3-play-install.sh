#!/bin/bash
# q3-play-install.sh (gpu, 2026-12-15, the lead's decision 66 on the owner's words of 22:52: "Can you install the fast renderer
# that I can start it with a double click?"). Run ON the Xbox as the login user, after a q3.sh run has left the App GLD's
# renderer folder in /tmp/q3/f-app:   ssh xbox 'bash -s' < q3-play-install.sh   (or with "remove" as the first word:
# ssh xbox 'bash -s remove' < q3-play-install.sh).
#
# It installs, for this boot only:
#   /tmp/q3play/              the renderer folder (links to Apple's bundles and GLDriverXenosApp.bundle), the two confs, the
#                             two wrapper applications (a restart clears /tmp)
#   ~/Desktop/Quake 3 (Xenos GPU).command        the game to play, on the GPU (the play conf: no hide window)
#   ~/Desktop/Quake 3 demo (fastest).command     demo four once with the speed conf (hide window), then the game quits
# A start writes /Library/OSX360/XenosGLDApp.conf (the GLD reads it at the game's start) and removes it when the game has
# ended; q3config.cfg is copied before and put back byte for byte after (the evening's in-game setting changes are lost);
# files the game made as root under ~/Library/Application Support/Quake3 are given back to the user.
# Nothing touches /System/Library/Extensions or the boot stick.
set -u
P=/tmp/q3play
APP_MD5=${Q3_PLAY_APP_MD5:-3904faa0c91b27dfae78d2942e154fc4}
if [ "${1:-}" = remove ]; then
  rm -f "$HOME/Desktop/Quake 3 (Xenos GPU).command" "$HOME/Desktop/Quake 3 demo (fastest).command"
  rm -rf "$P"
  sudo rm -f /Library/OSX360/XenosGLDApp.conf
  ls "$HOME/Desktop" | grep -c 'Quake 3' | sed 's/^/icons left: /'; ls -d "$P" 2>&1 | grep -c 'No such' | sed 's/^/folder gone: /'
  exit 0
fi
ps -axco command | grep -qx Quake3 && { echo "Quake3 runs: nothing installed"; exit 1; }
[ "$(md5 -q /tmp/q3/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp 2>/dev/null)" = "$APP_MD5" ] || { echo "the App GLD in /tmp/q3/f-app is not $APP_MD5: nothing installed"; exit 1; }
rm -rf "$P" && mkdir -p "$P" || exit 1
cp -pR /tmp/q3/f-app "$P/f-app" || exit 1
[ -L "$P/f-app/GLEngine.bundle" ] || [ -L "$(ls -d "$P"/f-app/*.bundle | grep -v Xenos | head -1)" ] || { echo "the renderer folder's links were not kept"; exit 1; }
BUNDLE="/Applications/Quake 3/Quake3.app"; PROG="$BUNDLE/Contents/MacOS/Quake3"
COMMON="rows top;enter 2;textures on;zscale 1073741824;homogeneous on;background last;mipmaps gpu;border gpu;programs shared;constants keep"
CUTS="uploads once;convert tile;copy block;cache 32;margin 8"
PLAY="depth gpu;$COMMON;$CUTS;copiers 3;submit kernel;count on;fullscreen 30;lod gpu;present thread;raster pair"
DEMO="depth gpu;$COMMON;$CUTS;copiers 3;submit kernel;count on;fullscreen 30;lod gpu;present thread;hide window;raster pair"
printf 'program "%s"\n%s\n' "$PROG" "$(printf '%s' "$PLAY" | tr ';' '\n')" > "$P/conf-play"
printf 'program "%s"\n%s\n' "$PROG" "$(printf '%s' "$DEMO" | tr ';' '\n')" > "$P/conf-demo"
ARGS="+set r_fullscreen 0 +set r_allowSoftwareGL 1 +set r_mode 3 +set r_smp 0"
for w in play demo; do
  extra=; [ $w = demo ] && extra=" +set timedemo 1 +demo four +set nextdemo quit"
  mkdir -p "$P/Q3-$w.app/Contents/MacOS"
  printf '#!/bin/sh\nexec sudo env HOME="$HOME" GL_RESOURCES=%s/f-app/ "%s" %s%s > %s/console-%s.txt 2>&1\n' \
    "$P" "$PROG" "$ARGS" "$extra" "$P" "$w" > "$P/Q3-$w.app/Contents/MacOS/Q3-$w"
  chmod 755 "$P/Q3-$w.app/Contents/MacOS/Q3-$w"
  printf '<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Q3-%s</string><key>CFBundleIdentifier</key><string>org.osx360.q3-%s</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\n' \
    "$w" "$w" > "$P/Q3-$w.app/Contents/Info.plist"
done
# the start, one for both icons: $1 play or demo
cat > "$P/start.sh" <<'START'
#!/bin/sh
P=/tmp/q3play; W=$1
Q3DIR="$HOME/Library/Application Support/Quake3"; CFG="$Q3DIR/baseq3/q3config.cfg"
[ -d $P/f-app ] || { echo "The fast renderer is not installed (a restart removes it)."; exit 1; }
ps -axco command | grep -qx Quake3 && { echo "Quake 3 already runs."; exit 1; }
cp -p "$CFG" $P/q3config.before 2>/dev/null
sudo cp $P/conf-$W /Library/OSX360/XenosGLDApp.conf && sudo chown root:wheel /Library/OSX360/XenosGLDApp.conf && sudo chmod 644 /Library/OSX360/XenosGLDApp.conf || { echo "The renderer's settings could not be written."; exit 1; }
echo "Quake 3 starts on the Xenos GPU ($W). This window stays behind the game; it closes nothing by itself."
open $P/Q3-$W.app
t=0; while [ $t -lt 30 ] && ! ps -axco command | grep -qx Quake3; do sleep 1; t=$((t + 1)); done
while ps -axco command | grep -qx Quake3; do sleep 2; done
sudo rm -f /Library/OSX360/XenosGLDApp.conf
sudo find "$Q3DIR" -user root -exec chown "$(id -un):$(id -gn)" {} \; 2>/dev/null
[ -f $P/q3config.before ] && ! cmp -s "$CFG" $P/q3config.before && cp -p $P/q3config.before "$CFG"
grep -a 'frames, .* seconds' $P/console-$W.txt 2>/dev/null | tail -1
echo "Quake 3 has ended. You can close this window."
START
chmod 755 "$P/start.sh"
printf '#!/bin/sh\nexec /tmp/q3play/start.sh play\n' > "$HOME/Desktop/Quake 3 (Xenos GPU).command"
printf '#!/bin/sh\nexec /tmp/q3play/start.sh demo\n' > "$HOME/Desktop/Quake 3 demo (fastest).command"
chmod 755 "$HOME/Desktop/Quake 3 (Xenos GPU).command" "$HOME/Desktop/Quake 3 demo (fastest).command"
echo "installed: $P ($(ls "$P" | tr '\n' ' ')), App GLD $(md5 -q "$P/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp")"
ls -l "$HOME/Desktop" | grep 'Quake 3' | sed 's/^.* \(Quake\)/icon: \1/'
cat "$P/conf-play" | tr '\n' ';' | sed 's/^/play conf: /'; echo
