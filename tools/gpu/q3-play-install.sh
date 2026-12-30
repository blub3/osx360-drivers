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
#
# r49 (gpu, 2026-12-26, after the play start of 2026-12-15 failed; docs/gpu-driver-plan.md): both confs have `begin draw` and
# `depth part`, so the game's menu, loading screens and cinematics are GPU frames (the full screen attaches in the menu and
# comes back after a level or a demo; before, they were Apple's frames at 2.4 a second in the window). Q3_PLAY_ROOT=0 (the
# default since the lead's decision 91 of 2026-12-28; 0.0.6d6, ft4, and later: the login user may attach) starts the game as
# the login user, with the user's own folder; Q3_PLAY_ROOT=1 (only for XenosGPU 0.0.6d5, ft3, where only an administrator client
# may attach the full screen; never on an archive without the full-screen keys, where a root client's attach gets the screen
# surface's answer: gpusys's K10) starts it as root through sudo, with root's own settings folder
# /var/root/Library/Application Support/Quake3. The settings file of the folder the game
# uses is copied before and put back after. A lock makes a second start (both icons, or one twice) refuse at once. The line
# buffer (/tmp/q3/linebuf.dylib, if staged) keeps the console file whole up to a crash. A game that ends on its own full-screen
# setting (Setup > System > Fullscreen: no 640x480 mode on this screen, the game cannot start its renderer again) is told so in
# the Terminal window.
set -u
P=/tmp/q3play
APP_MD5=${Q3_PLAY_APP_MD5:-1c633d278b9fe755453df1e16af782b0}
ROOT=${Q3_PLAY_ROOT:-0}
case $ROOT in 0|1) ;; *) echo "Q3_PLAY_ROOT 0 or 1"; exit 2;; esac
# Q3_PLAY_STREAMS=1 (r50d, 2026-12-27): both confs get `streams shared` (row 214: pictures equal on the hardware)
STREAMS=${Q3_PLAY_STREAMS:-0}
case $STREAMS in 0) XTRA=;; 1) XTRA=";streams shared";; *) echo "Q3_PLAY_STREAMS 0 or 1"; exit 2;; esac
# Q3_PLAY_SPLIT=N (r50f, 2026-12-27): both confs get `split N` (row 222: the demo's pictures equal with bands split at 1,500)
SPLIT=${Q3_PLAY_SPLIT:-0}
case $SPLIT in 0) ;; [5-9][0-9][0-9]|[1-9][0-9][0-9][0-9]|[1-9][0-9][0-9][0-9][0-9]) XTRA="$XTRA;split $SPLIT";; *) echo "Q3_PLAY_SPLIT 0, or 500 to 99999"; exit 2;; esac
# Q3_PLAY_TIMES=1 (2026-12-28, the lead's play row of 19:36): both confs get `times on` (one never-thinned "app times" line a
# frame, so q3-frame-counts.py counts the frames made on a map as in the demo rounds)
TIMES=${Q3_PLAY_TIMES:-0}
case $TIMES in 0) ;; 1) XTRA="$XTRA;times on";; *) echo "Q3_PLAY_TIMES 0 or 1"; exit 2;; esac
# Q3_PLAY_QUEUE=same|full (2026-12-28): both confs get `queue same` or `queue full` (the q4f AppG's demo step, row 239 (3),
# passed with `queue same`)
QUEUE=${Q3_PLAY_QUEUE:-}
# Q3_PLAY_KEEP=1 (2026-12-28, the owner's "Yes, keep my progress", desk log about 20:21): the owner's own play keeps
# q3config.cfg as the game leaves it (the unlocked maps stay open); each start first saves the file as it stood beside it,
# as q3config.cfg.before-play-<date-time> (never copied off the Xbox), and puts nothing back. 0 (the default): put back
# byte for byte, as before. The scripted runs (q3-demo-run.sh, q3.sh) keep their own put-back either way.
KEEP=${Q3_PLAY_KEEP:-0}
# Q3_PLAY_ENTER (2026-12-29, decision 122 (b)): the confs' `enter N`, 1 or 2 (default 2, as before)
ENTER=${Q3_PLAY_ENTER:-2}
# Q3_PLAY_INFLIGHT=2 (2026-12-30, GLD r56 and later): both confs get `inflight 2`; 1 (the default): no word
case ${Q3_PLAY_INFLIGHT:-1} in 1) ;; 2) XTRA="$XTRA;inflight 2";; *) echo "Q3_PLAY_INFLIGHT 1 or 2"; exit 2;; esac
# Q3_PLAY_HIDE=cover (2026-12-31, row 327; GLD r58b and later): the play conf gets `hide cover`: the game's window out of sight
# (in sight it costs 17 ms a frame, row 326) with a window of the game's own in its place, so a click stays with the game
case ${Q3_PLAY_HIDE:-} in "") COVER=;; cover) COVER=";hide cover";; *) echo "Q3_PLAY_HIDE cover or unset"; exit 2;; esac
case $ENTER in 1|2) ;; *) echo "Q3_PLAY_ENTER 1 or 2"; exit 2;; esac
case $KEEP in 0|1) ;; *) echo "Q3_PLAY_KEEP 0 or 1"; exit 2;; esac
case $QUEUE in "") ;; same|full) XTRA="$XTRA;queue $QUEUE";; *) echo "Q3_PLAY_QUEUE same or full"; exit 2;; esac
# Q3_PLAY_FSDROP=1 (r53, 2026-12-28, the lead's play candidate of 22:5x): both confs get `fsdrop on` (dropped frames count
# toward the attach: the mirror start of Q3DM0 attaches; rows 253 to 255)
FSDROP=${Q3_PLAY_FSDROP:-0}
case $FSDROP in 0) ;; 1) XTRA="$XTRA;fsdrop on";; *) echo "Q3_PLAY_FSDROP 0 or 1"; exit 2;; esac
# Q3_PLAY_DEPTHFREE=1 (r53h, 2026-12-28): both confs get `depthfree on` (the menu and the key prompt drawn by the GPU; row 268,
# and picture 20 against the G5's GL reference). Off unless asked; on the lead's and the owner's word only.
DEPTHFREE=${Q3_PLAY_DEPTHFREE:-0}
case $DEPTHFREE in 0) ;; 1) XTRA="$XTRA;depthfree on";; *) echo "Q3_PLAY_DEPTHFREE 0 or 1"; exit 2;; esac
if [ "${1:-}" = remove ]; then
  rm -f "$HOME/Desktop/Quake 3 (Xenos GPU).command" "$HOME/Desktop/Quake 3 demo (fastest).command"
  rm -rf "$P"; rmdir /tmp/q3play.lock 2>/dev/null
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
COMMON="rows top;enter $ENTER;textures on;zscale 1073741824;homogeneous on;background last;mipmaps gpu;border gpu;programs shared;constants keep"
CUTS="uploads once;convert tile;copy block;cache 32;margin 8"
PLAY="depth gpu;$COMMON;$CUTS;copiers 3;submit kernel;count on;fullscreen 30;lod gpu;present thread;raster pair;begin draw;depth part$XTRA$COVER"
DEMO="depth gpu;$COMMON;$CUTS;copiers 3;submit kernel;count on;fullscreen 30;lod gpu;present thread;hide window;raster pair;begin draw;depth part$XTRA"
printf 'program "%s"\n%s\n' "$PROG" "$(printf '%s' "$PLAY" | tr ';' '\n')" > "$P/conf-play"
printf 'program "%s"\n%s\n' "$PROG" "$(printf '%s' "$DEMO" | tr ';' '\n')" > "$P/conf-demo"
ARGS="+set r_fullscreen 0 +set r_allowSoftwareGL 1 +set r_mode 3 +set r_smp 0"
LB=; [ -f /tmp/q3/linebuf.dylib ] && cp -p /tmp/q3/linebuf.dylib "$P/linebuf.dylib" && LB="DYLD_INSERT_LIBRARIES=$P/linebuf.dylib "
RUN='exec env'; [ $ROOT = 1 ] && RUN='exec sudo env HOME="$HOME"'
for w in play demo; do
  extra=; [ $w = demo ] && extra=" +set timedemo 1 +demo four +set nextdemo quit"
  mkdir -p "$P/Q3-$w.app/Contents/MacOS"
  printf '#!/bin/sh\n%s %sGL_RESOURCES=%s/f-app/ "%s" %s%s > %s/console-%s.txt 2>&1\n' \
    "$RUN" "$LB" "$P" "$PROG" "$ARGS" "$extra" "$P" "$w" > "$P/Q3-$w.app/Contents/MacOS/Q3-$w"
  chmod 755 "$P/Q3-$w.app/Contents/MacOS/Q3-$w"
  printf '<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Q3-%s</string><key>CFBundleIdentifier</key><string>org.osx360.q3-%s</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\n' \
    "$w" "$w" > "$P/Q3-$w.app/Contents/Info.plist"
done
# the start, one for both icons: $1 play or demo
printf '%s\n' "$ROOT" > "$P/root"
printf '%s\n' "$KEEP" > "$P/keep"
cat > "$P/start.sh" <<'START'
#!/bin/sh
# r49: one start at a time (the lock), the settings file of the folder the game uses kept, a failure told
P=/tmp/q3play; W=$1; L=/tmp/q3play.lock
[ -d $P/f-app ] || { echo "The fast renderer is not installed (a restart removes it)."; exit 1; }
mkdir $L 2>/dev/null || { echo "Quake 3 is already starting or running: this start does nothing."; exit 1; }
trap 'rmdir $L 2>/dev/null' EXIT
ps -axco command | grep -qx Quake3 && { echo "Quake 3 already runs: this start does nothing."; exit 1; }
if [ "$(cat $P/root)" = 1 ]; then S=sudo; Q3DIR="/var/root/Library/Application Support/Quake3"; else S=; Q3DIR="$HOME/Library/Application Support/Quake3"; fi
CFG="$Q3DIR/baseq3/q3config.cfg"
rm -f $P/q3config.before
if [ "$(cat $P/keep)" = 1 ]; then
  [ -f "$CFG" ] && { $S cp -p "$CFG" "$CFG.before-play-$(date +%Y%m%d-%H%M%S)" || { echo "The settings file could not be saved: nothing started."; exit 1; }; }
else $S cp -p "$CFG" $P/q3config.before 2>/dev/null; fi
sudo cp $P/conf-$W /Library/OSX360/XenosGLDApp.conf && sudo chown root:wheel /Library/OSX360/XenosGLDApp.conf && sudo chmod 644 /Library/OSX360/XenosGLDApp.conf || { echo "The renderer's settings could not be written."; exit 1; }
echo "Quake 3 starts on the Xenos GPU ($W). The picture comes on the whole screen by itself: leave the game's own"
echo "Setup > System > Fullscreen off (this screen has no 640x480 mode; the game would stop). This window stays behind the game."
open $P/Q3-$W.app
t=0; while [ $t -lt 30 ] && ! ps -axco command | grep -qx Quake3; do sleep 1; t=$((t + 1)); done
while ps -axco command | grep -qx Quake3; do sleep 2; done
sudo rm -f /Library/OSX360/XenosGLDApp.conf
[ "$S" = sudo ] && sudo find "$HOME/Library/Application Support/Quake3" -user root -exec chown "$(id -un):$(id -gn)" {} \; 2>/dev/null
[ -f $P/q3config.before ] && ! $S cmp -s "$CFG" $P/q3config.before && $S cp -p $P/q3config.before "$CFG"
grep -a 'frames, .* seconds' $P/console-$W.txt 2>/dev/null | tail -1
if grep -a -q 'Could not initialize OpenGL' $P/console-$W.txt 2>/dev/null; then
  echo "Quake 3 stopped because its own full-screen setting (Setup > System > Fullscreen) does not work on this screen."
  echo "Start it again with the icon: it always starts in a window, and the Xenos GPU puts the picture on the whole screen."
elif grep -a -q 'Sys_Error' $P/console-$W.txt 2>/dev/null; then
  echo "Quake 3 stopped with an error: $(grep -a 'Sys_Error' $P/console-$W.txt | tail -1 | sed 's/^.*Sys_Error: //')"
fi
echo "Quake 3 has ended. You can close this window."
START
chmod 755 "$P/start.sh"
printf '#!/bin/sh\nexec /tmp/q3play/start.sh play\n' > "$HOME/Desktop/Quake 3 (Xenos GPU).command"
printf '#!/bin/sh\nexec /tmp/q3play/start.sh demo\n' > "$HOME/Desktop/Quake 3 demo (fastest).command"
chmod 755 "$HOME/Desktop/Quake 3 (Xenos GPU).command" "$HOME/Desktop/Quake 3 demo (fastest).command"
echo "installed: $P ($(ls "$P" | tr '\n' ' ')), App GLD $(md5 -q "$P/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp")"
ls -l "$HOME/Desktop" | grep 'Quake 3' | sed 's/^.* \(Quake\)/icon: \1/'
cat "$P/conf-play" | tr '\n' ';' | sed 's/^/play conf: /'; echo
echo "game as: $([ $ROOT = 1 ] && echo root || echo the login user); line buffer: $([ -n "$LB" ] && echo on || echo off)"
