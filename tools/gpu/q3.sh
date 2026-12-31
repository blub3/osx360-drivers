#!/bin/bash
# q3.sh (2026-12-14, the owner's words of 15:38:38, the lead's order of 15:39): Quake 3 (Quake3.app, 1.32c, PowerPC) started
# windowed in the console session from a wrapper application in /tmp/q3, its console output kept. Settings, checked in the
# game's public GPL source (code/macosx/macosx_glimp.m, code/renderer/tr_init.c, code/macosx/Q3Controller.m):
#   r_fullscreen 0       windowed: no display capture, no fade, no display mode change, no gamma tables (deviceSupportsGamma 0)
#   r_allowSoftwareGL 1  no NSOpenGLPFAAccelerated in the pixel format, and the video-memory check (0 without an accelerated
#                        renderer) does not end the start
#   r_mode 3             640x480 (r_vidModes[3])
#   r_smp 0              no second render thread
# The game's fallback after a failed windowed start forces r_fullscreen 1 and r_mode 3 and switches the display mode before
# it looks for a pixel format: tools/gpu/q3-pfcheck.m checks first that the windowed format (double buffer, colour 32,
# depth 16, stencil 8, not accelerated) and its context exist. The command line overrides q3config.cfg (Com_StartupVariable
# after the config is run). No CD key is entered; the key file is never read. Ended by the game's own quit (an Apple Event to
# that application file), its pid killed only if it still runs 15 s later.
#   Q3_MODE=menu      start, Q3_SECONDS (default 40) to the menu, a screen picture, quit
#   Q3_MODE=timedemo  +set timedemo 1 +demo four (baseq3 pak8: demos/four.dm_68), Q3_SECONDS (default 240), the result line
#   Q3_APP / Q3_APP_MD5: an App GLD build on the G5 put in a renderer folder (GL_RESOURCES) beside Apple's bundles but
#     Q3_LEFT (default GLDriver.bundle, the generic renderer that windows get); with Q3_CONF its configuration
#     (/Library/OSX360/XenosGLDApp.conf, removed after; lines separated by ';'). Without Q3_APP: Apple's renderer alone.
#   Q3_MODE=play      (r46w, the lead's decision 61 (3)) for the owner to play: no demo; the script waits until the game has
#                     ended (the owner's quit in the game's menu), at most Q3_SECONDS (default 1800); 20 s after the start it
#                     reads which application is frontmost (System Events: keyboard and mouse go there)
#   q3.sh [--dry]     results in gpu-work/$Q3_OUT (default q3)
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); out=$top/gpu-work/${Q3_OUT:-q3}
MODE=${Q3_MODE:-menu}
case $MODE in menu) SEC=${Q3_SECONDS:-40}; GAME='';; timedemo) SEC=${Q3_SECONDS:-240}; GAME='+set timedemo 1 +demo four';;
  play) SEC=${Q3_SECONDS:-1800}; GAME='';; *) echo "q3: Q3_MODE menu, timedemo or play"; exit 2;; esac
case $SEC in [1-9]|[1-9][0-9]|[1-9][0-9][0-9]|[1-3][0-9][0-9][0-9]) ;; *) echo "q3: Q3_SECONDS 1 to 3999"; exit 2;; esac
APP=${Q3_APP:-}; APP_MD5=${Q3_APP_MD5:-}; LEFT=${Q3_LEFT:-GLDriver.bundle}
[ -n "$APP" ] && [ -z "$APP_MD5" ] && { echo "q3: Q3_APP needs Q3_APP_MD5"; exit 2; }
case $LEFT in GLRendererFloat.bundle|GLDriver.bundle) ;; *) echo "q3: Q3_LEFT is GLRendererFloat.bundle or GLDriver.bundle"; exit 2;; esac
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "q3: the desk is not held by gpu; nothing done"; exit 1; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
BUNDLE="/Applications/Quake 3/Quake3.app"; PROG="$BUNDLE/Contents/MacOS/Quake3"; CONF=/Library/OSX360/XenosGLDApp.conf
# Q3_EXTRA: more of the game's own settings (e.g. "+set com_speeds 1": a line per frame with its times, queue 127)
# Q3_AFTER (r50c, the lead's decision 72): seconds waited after the timedemo's result line before the picture and the quit
# (default 3); without +set nextdemo quit the game is at its menu then
AFTER=${Q3_AFTER:-3}; case $AFTER in [3-9]|[1-9][0-9]|1[0-9][0-9]|2[0-3][0-9]|240) ;; *) echo "q3: Q3_AFTER 3 to 240"; exit 2;; esac   # 240 since row 271 (the menu and a second demo)
EXTRA=${Q3_EXTRA:-}; case $EXTRA in *[!A-Za-z0-9_+./\ -]*) echo "q3: Q3_EXTRA: letters, digits, _ + . / - and spaces"; exit 2;; esac
ARGS="+set r_fullscreen 0 +set r_allowSoftwareGL 1 +set r_mode 3 +set r_smp 0 $EXTRA $GAME"
# q3-linebuf.c (built on the G5, LINEBUF and LINEBUF_MD5): stdout line-buffered, so the console lines survive the kill (the
# game did not end by its quit in queue 125)
LINEBUF=${Q3_LINEBUF:-osx360-build/gpu/q3/linebuf.dylib}; LINEBUF_MD5=${Q3_LINEBUF_MD5:-2f8d400dee582527097c21de51f02272}
# Q3_SWAP / Q3_SWAP_MD5 (queue 127): the swap helper (tools/gpu/swap-finish.c, no redraw timer), glFinish before each
# -[NSOpenGLContext flushBuffer], so the App GLD sees each frame's end
SWAP=${Q3_SWAP:-}; SWAP_MD5=${Q3_SWAP_MD5:-}; [ -n "$SWAP" ] && [ -z "$SWAP_MD5" ] && { echo "q3: Q3_SWAP needs Q3_SWAP_MD5"; exit 2; }
# Q3_FLUSH / Q3_FLUSH_MD5 (queue 131): q3-flush.c, a CGLFlushDrawable that makes the context current and calls glFinish first,
# loaded with DYLD_FORCE_FLAT_NAMESPACE=1
FLUSH=${Q3_FLUSH:-}; FLUSH_MD5=${Q3_FLUSH_MD5:-}; [ -n "$FLUSH" ] && [ -z "$FLUSH_MD5" ] && { echo "q3: Q3_FLUSH needs Q3_FLUSH_MD5"; exit 2; }
# Q3_NATIVE="cgame" or "cgame qagame" (2026-12-29, docs/gpu-q3-native-modules-plan.md): the native modules built by
# tools/gpu/q3-native-build.sh, copied from the G5 (Q3_NATIVE_DIR, default gpu's q3native/out; each checked by
# Q3_NATIVE_CGAME_MD5 / Q3_NATIVE_QAGAME_MD5) into /tmp/q3/native/<m>.bundle/Contents/MacOS/<m>, and the wrapper starts the
# game from that folder (cd), where the game's Sys_LoadDll looks first. Nothing in the game's folder changes; /tmp/q3/native
# is removed before every run and after the game. Every run (native or not) counts the game folder's files and the md5 of
# their listing (path, size, modification time, mode, file number) before and after. Not the change time: on 2026-12-31 it moved
# alone on small files all over the disk, every 30 s, and ended row 328 for nothing (probably Tiger's move of often-read files).
NATIVE=${Q3_NATIVE:-}; NATIVE_DIR=${Q3_NATIVE_DIR:-osx360-build/gpu/q3native/out}; CDL=
case $NATIVE in "") ;; cgame|"cgame qagame") CDL='cd /tmp/q3/native || exit 1\n';; *) echo "q3: Q3_NATIVE cgame or \"cgame qagame\""; exit 2;; esac
for m in $NATIVE; do
  eval "nm5=\${Q3_NATIVE_$(echo $m | tr a-z A-Z)_MD5:-}"
  case $nm5 in [0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]*) [ ${#nm5} = 32 ] || { echo "q3: Q3_NATIVE_$(echo $m | tr a-z A-Z)_MD5"; exit 2; };; *) echo "q3: Q3_NATIVE needs Q3_NATIVE_$(echo $m | tr a-z A-Z)_MD5"; exit 2;; esac
done
GAMEDIR="/Applications/Quake 3"
LIBS=/tmp/q3/linebuf.dylib; [ -n "$SWAP" ] && LIBS="$LIBS:/tmp/q3/swap-finish.dylib"; [ -n "$FLUSH" ] && LIBS="$LIBS:/tmp/q3/q3-flush.dylib"
ENV="DYLD_INSERT_LIBRARIES=$LIBS"; [ -n "$SWAP" ] && ENV="$ENV SWAP_FINISH_COUNT=/tmp/q3/swaps.txt SWAP_FINISH_REDRAW_MS=0 SWAP_FINISH_KEEP=${Q3_SWAP_KEEP:-0}"
[ -n "$FLUSH" ] && ENV="$ENV DYLD_FORCE_FLAT_NAMESPACE=1 Q3_FLUSH_COUNT=/tmp/q3/flushes.txt"
[ -n "$APP" ] && ENV="$ENV GL_RESOURCES=/tmp/q3/f-app/"
# Q3_ROOT=1 (r46v, the lead's 12-15 18:39: XenosGPU 0.0.6d5's full-screen attach is root-only): the game runs as root through
# sudo, with the login user's HOME (its own files the same); it must end itself (Q3_EXTRA "+set nextdemo quit": the game's own
# quit after the timedemo), as a quit by AppleScript could start a second copy as the user; the kill is by sudo
ROOT=${Q3_ROOT:-0}; case $ROOT in 0) PRE="$ENV exec"; KILL=kill; SUDO=;; 1) PRE='exec sudo env HOME=$HOME '"$ENV"; KILL="sudo kill"; SUDO=sudo;; *) echo "q3: Q3_ROOT 0 or 1"; exit 2;; esac
[ $ROOT = 1 ] && [ $MODE != play ] && case $EXTRA in *"+set nextdemo quit"*) ;; *) echo "q3: Q3_ROOT=1 needs +set nextdemo quit in Q3_EXTRA"; exit 2;; esac
# play: the frontmost application at 20 s, and the end of the wait when the game has ended
PLAYWAIT=; [ $MODE = play ] && PLAYWAIT=$(cat <<'PLAY'
[ $t = 20 ] && echo "frontmost at 20 s: $(osascript -e 'tell application "System Events" to get name of first process whose frontmost is true' 2>&1)"; [ $t -gt 15 ] && ! ps -axco command | grep -qx Quake3 && { echo 'the game has ended'; break; };
PLAY
)
# a login-user run (Q3_ROOT 0; the lead's decision 91 of 2026-12-28): the first round that sees the game says once whether it
# runs as root or as the login user (the account's name is never printed: the lead's word of 07:25); a Quake3 of root's
# stops the run at once (a kill of that pid by sudo: a root client's attach on an archive without the full-screen keys gets the
# screen surface's answer, gpusys's K10) and leaves the wait
USERWAIT=; [ $ROOT = 0 ] && USERWAIT=$(cat <<'USER'
u=$(ps -axco user,command | awk '$2 == "Quake3" {print $1; exit}'); [ -n "$u" ] && [ -z "$seen" ] && { seen=1; [ "$u" = root ] && echo "Quake3 runs as: root" || echo "Quake3 runs as: the login user (not root)"; }; [ "$u" = root ] && { echo 'Quake3 runs as root on a login-user run: killed, stopped'; sudo kill $(ps -axco pid,command | awk '$2 == "Quake3" {print $1}'); sleep 2; break; };
USER
)
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-260; else timeout $((SEC + 120)) ssh $S -n xbox "$1"; fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
[ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"
# The screen saver (the lead, 2026-12-14 17:06): never start under it; its state and vm_stat before the run
# (2026-12-28: with the pageins and pageouts since the boot, before and after: the slow runs' frames 47 to 53 against a cold file cache)
[ $DRY = 1 ] || { ss=$(timeout 60 ssh $S -n xbox 'ps -axco command | grep -c "^ScreenSaverEngine$"'); echo "screen saver before: ${ss:-no answer}" | tee -a "$out/steps.txt"; [ "${ss:-1}" = 0 ] || { echo "the screen saver runs (or no answer); nothing done"; exit 1; }; }
[ $DRY = 1 ] || timeout 60 ssh $S -n xbox "vm_stat" | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} /^Pageins/ {pi=$2} /^Pageouts/ {po=$2} END {printf "vm_stat free %s inactive %s wired %s (pages of 4 KiB) pageins %s pageouts %s\n", f, i, w, pi, po}' | tr -d . | sed "s/^/before: /" | tee -a "$out/steps.txt"
say "1) stage /tmp/q3 (wrapper$( [ -n "$APP" ] && echo ', renderer folder'))"
xbox "ps -axco command | grep -qx Quake3 && { echo 'Quake3 already runs'; exit 1; }; [ -x /tmp/q3/pfcheck ] && /tmp/q3/pfcheck | grep -q '^context made' || { echo 'pfcheck: the windowed pixel format or context is missing'; exit 1; }; cd /tmp/q3 && rm -rf Q3Run.app f-app native && mkdir -p Q3Run.app/Contents/MacOS && printf '#!/bin/sh\\n$CDL$PRE \"$PROG\" $ARGS > /tmp/q3/console.txt 2>&1\\n' > Q3Run.app/Contents/MacOS/Q3Run && chmod 755 Q3Run.app/Contents/MacOS/Q3Run && printf '<?xml version=\\\"1.0\\\" encoding=\\\"UTF-8\\\"?>\\n<plist version=\\\"1.0\\\"><dict><key>CFBundleExecutable</key><string>Q3Run</string><key>CFBundleIdentifier</key><string>org.osx360.q3run.$MODE</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\\n' > Q3Run.app/Contents/Info.plist && cat Q3Run.app/Contents/MacOS/Q3Run && echo staged" | tee -a "$out/steps.txt" | grep -q -e '^staged' -e '^DRY' || { echo "q3: staging"; exit 1; }
if [ $DRY = 1 ]; then echo "DRY copy g5:$LINEBUF to xbox:/tmp/q3/linebuf.dylib ($LINEBUF_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $LINEBUF" | timeout 60 ssh $S xbox "cat > /tmp/q3/linebuf.dylib && [ \$(md5 -q /tmp/q3/linebuf.dylib) = $LINEBUF_MD5 ]") || { echo "q3: linebuf copy"; exit 1; }
fi
for m in $NATIVE; do
  eval "nm5=\$Q3_NATIVE_$(echo $m | tr a-z A-Z)_MD5"; f=/tmp/q3/native/$m.bundle/Contents/MacOS/$m
  if [ $DRY = 1 ]; then echo "DRY copy g5:$NATIVE_DIR/$m.bundle/Contents/MacOS/$m to xbox:$f ($nm5)"; else
    (set -o pipefail; timeout 60 ssh $S -n g5 "cat $NATIVE_DIR/$m.bundle/Contents/MacOS/$m" | timeout 60 ssh $S xbox "mkdir -p /tmp/q3/native/$m.bundle/Contents/MacOS && cat > $f && [ \$(md5 -q $f) = $nm5 ]") || { echo "q3: native $m copy"; exit 1; }
    echo "native $m staged: $nm5" | tee -a "$out/steps.txt"
  fi
done
gamelist() { xbox "cd \"$GAMEDIR\" && echo \"game folder $1: \$(find . -type f | wc -l | tr -d ' ') files, listing \$(find . -type f -print0 | xargs -0 stat -f '%N %z %m %p %i' | sort | md5)\""; }
gamelist before | tee -a "$out/steps.txt"
if [ -n "$SWAP" ]; then if [ $DRY = 1 ]; then echo "DRY copy g5:$SWAP to xbox:/tmp/q3/swap-finish.dylib ($SWAP_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $SWAP" | timeout 60 ssh $S xbox "rm -f /tmp/q3/swaps.txt; cat > /tmp/q3/swap-finish.dylib && [ \$(md5 -q /tmp/q3/swap-finish.dylib) = $SWAP_MD5 ]") || { echo "q3: swap helper copy"; exit 1; }
fi; fi
if [ -n "$FLUSH" ]; then if [ $DRY = 1 ]; then echo "DRY copy g5:$FLUSH to xbox:/tmp/q3/q3-flush.dylib ($FLUSH_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $FLUSH" | timeout 60 ssh $S xbox "rm -f /tmp/q3/flushes.txt; cat > /tmp/q3/q3-flush.dylib && [ \$(md5 -q /tmp/q3/q3-flush.dylib) = $FLUSH_MD5 ]") || { echo "q3: flush helper copy"; exit 1; }
fi; fi
if [ -n "$APP" ]; then
  xbox "mkdir -p /tmp/q3/f-app && cd /tmp/q3 && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in $LEFT|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" f-app/\$n;; esac; done && mkdir f-app/GLDriverXenosApp.bundle && echo folder" || exit 1
  if [ $DRY = 1 ]; then echo "DRY copy g5:$APP to xbox:/tmp/q3/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp ($APP_MD5)"; else
    (set -o pipefail; timeout 60 ssh $S -n g5 "cat $APP" | timeout 60 ssh $S xbox "cat > /tmp/q3/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp && [ \$(md5 -q /tmp/q3/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp) = $APP_MD5 ]") || { echo "q3: App GLD copy"; exit 1; }
  fi
  LINES=$(printf '%s' "${Q3_CONF:-rows top;enter 1000000}" | sed 's/;/\\n/g')
  xbox "printf 'program \"$PROG\"\\n$LINES\\n' > /tmp/q3/conf && sudo cp /tmp/q3/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" | tee -a "$out/steps.txt"
fi
say "2) Quake 3 ($MODE) for $SEC s"
xbox "ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/q3/before.txt; open /tmp/q3/Q3Run.app; t=0; while [ \$t -lt $SEC ]; do sleep 5; t=\$((t + 5)); grep -q 'frames, .* seconds' /tmp/q3/console.txt 2>/dev/null && { sleep $AFTER; break; }; $USERWAIT $PLAYWAIT done; echo \"waited \$t s\"; screencapture -x /tmp/q3/shot-$MODE.png; ps -axco pid,command | awk '\$2 == \"Quake3\" {print \$1}' > /tmp/q3/pid; echo \"pid \$(cat /tmp/q3/pid)\"; if [ -s /tmp/q3/pid ]; then [ $ROOT = 1 ] || osascript -e 'tell application \"$BUNDLE\" to quit' >/dev/null 2>&1; for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do ps -p \$(cat /tmp/q3/pid) >/dev/null || break; sleep 1; done; ps -p \$(cat /tmp/q3/pid) >/dev/null && { echo 'quit did not end it: kill'; $KILL \$(cat /tmp/q3/pid); sleep 2; }; fi; ps -axco command | grep -cx Quake3 | sed 's/^/still running: /'; [ -f /tmp/q3/swaps.txt ] && echo \"swap helper: \$(cat /tmp/q3/swaps.txt)\"; [ -f /tmp/q3/flushes.txt ] && echo \"flush helper: \$(cat /tmp/q3/flushes.txt)\"; ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/q3/before.txt - > /tmp/q3/logs.txt; cat /tmp/q3/logs.txt" | tee -a "$out/steps.txt"
gamelist after | tee -a "$out/steps.txt"
xbox "rm -rf /tmp/q3/native; ls -d /tmp/q3/native 2>&1 | grep -c 'No such' | sed 's/^/native folder absent: /'" | tee -a "$out/steps.txt"
[ -n "$APP" ] && xbox "sudo rm -f $CONF; ls $CONF 2>&1 | grep -c 'No such' | sed 's/^/conf absent: /'" | tee -a "$out/steps.txt"
if [ $DRY = 0 ]; then
  timeout 60 ssh $S -n xbox "cat /tmp/q3/shot-$MODE.png" > "$out/shot-$MODE.png"
  timeout 60 ssh $S -n xbox "cat /tmp/q3/console.txt" > "$out/console-$MODE.txt"
  timeout 60 ssh $S -n xbox "for f in \`cat /tmp/q3/logs.txt\`; do $SUDO cat \"\$f\"; done" > "$out/gld-$MODE.log"
  say "3) results"
  timeout 60 ssh $S -n xbox "vm_stat" | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} /^Pageins/ {pi=$2} /^Pageouts/ {po=$2} END {printf "vm_stat free %s inactive %s wired %s (pages of 4 KiB) pageins %s pageouts %s\n", f, i, w, pi, po}' | tr -d . | tee -a "$out/steps.txt"; [ $DRY = 1 ] || timeout 60 ssh $S -n xbox 'ps -axco command | grep -c "^ScreenSaverEngine$"' | sed "s/^/screen saver after: /" | tee -a "$out/steps.txt"
  [ -n "$APP" ] && { grep -a -m1 -E ' app (on|off) ' "$out/gld-$MODE.log"; echo "app apple frames $(grep -a -c ' app apple frame ' "$out/gld-$MODE.log"), GPU frames $(grep -a -c ' app frame ' "$out/gld-$MODE.log")"; } | tee -a "$out/steps.txt"
  { grep -a -E 'Loading dll file|Loading .*\.bundle|Error loading dll|Failed to load dll|Loading vm file|Q3 1\.|GL_RENDERER|GL_VENDOR|PIXELFORMAT|pixel format|Could not|Error|frames, .* seconds' "$out/console-$MODE.txt" | head -30; } | tee -a "$out/steps.txt"
fi
