#!/bin/bash
# chess.sh: a real OpenGL application with a window through the App GLD (2026-12-13, queue 92, the lead's idea): Chess.app,
# started in the console session by `open` on a wrapper application in /tmp/ch whose script sets GL_RESOURCES (A1's renderer
# folder: GLDriverXenosApp wrapping GLRendererFloat) and execs Chess. Two runs of CH_SECONDS (default 30) each:
#   control  the program named with "enter 1000000": every frame Apple's
#   app      as queue 89: "textures on, enter 1, backoff 1, nearest 64, depth shadow"
# A window drawable takes no GPU frame (only off-screen drawables do, xenos_gld_app_gpu_attach), so both runs say which
# calls and attaches a windowed program makes, and at what rate it draws. The desktop on software (GPU-OFF) during; conf and
# GPU-OFF removed after, a GUI restart. Needs gpu's claim. Results in gpu-work/$CH_OUT (default chess).
#   chess.sh [--dry]
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; out=$top/gpu-work/${CH_OUT:-chess}
SECONDS_RUN=${CH_SECONDS:-30}
case $SECONDS_RUN in [1-9]|[1-9][0-9]) ;; *) echo "chess: CH_SECONDS 1 to 99"; exit 2;; esac
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "chess: the desk is not held by gpu; nothing done"; exit 1; }
[ $DRY = 1 ] || "$(dirname "$0")/one-cpu.sh" || exit 1
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
APP=${CH_APP:-osx360-build/gpu/r21-out/GLDriverXenosApp}; APP_MD5=${CH_APP_MD5:-41247d69d3f1b98c108b0897df4ebad3}
# CH_PROG, CH_NAME, CH_DOC (2026-12-14, round (d)): another program than Chess (its executable, its process name, a document
# it opens: copied to /tmp/ch/doc first and named on its command line, as Cocoa programs take it)
PROG=${CH_PROG:-/Applications/Chess.app/Contents/MacOS/Chess}; NAME=${CH_NAME:-Chess}; DOC=${CH_DOC:-}
case $NAME in *[!A-Za-z0-9]*|'') echo "chess: CH_NAME is letters and digits"; exit 2;; esac
DOCARG=; [ -n "$DOC" ] && DOCARG=/tmp/ch/doc.${DOC##*.}
# CH_LEFT (r23, 2026-12-14): the Apple bundle the folder leaves out, the one CH_APP wraps (GLDriver.bundle for a
# GLDriverXenosAppG build, which wraps the generic renderer that windows get; default GLRendererFloat.bundle)
LEFT=${CH_LEFT:-GLRendererFloat.bundle}
case $LEFT in GLRendererFloat.bundle|GLDriver.bundle) ;; *) echo "chess: CH_LEFT is GLRendererFloat.bundle or GLDriver.bundle"; exit 2;; esac
# CH_EXTRA (r25, 2026-12-14): conf lines added to the app run, ';' between them ("zscale 1073741824" for GLDriverXenosAppG);
# each run ends with a screen picture, shot-NAME.png, taken just before Chess is stopped
EXTRA=$(printf '%s' "${CH_EXTRA:-}" | sed 's/;/\\n/g'); [ -n "$EXTRA" ] && EXTRA="$EXTRA\\n"
# CH_QUIT=1 (2026-12-14): Chess is asked to quit by an Apple Event (then gldDestroyContext and gldTerminateLibrary write the
# slot counts, which a kill loses); killed if it still runs 3 s later
QUIT=${CH_QUIT:-0}; case $QUIT in 0|1) ;; *) echo "chess: CH_QUIT is 0 or 1"; exit 2;; esac
# CH_SWAP and CH_SWAP_MD5 (2026-12-14, queue 117): the swap helper (tools/gpu/swap-finish.c) on the G5; the wrapper then puts it
# into Chess (both runs) by DYLD_INSERT_LIBRARIES: glFinish before each CGLFlushDrawable, so the App GLD sees each frame's end
# CH_REDRAW_MS (queue 118): the helper's redraw timer, each visible window redrawn every N ms (0: none)
SWAP=${CH_SWAP:-}; SWAP_MD5=${CH_SWAP_MD5:-}; SWAP_ENV=; REDRAW=${CH_REDRAW_MS:-0}
case $REDRAW in 0|[2-9][0-9]|[1-9][0-9][0-9]|[1-9][0-9][0-9][0-9]) ;; *) echo "chess: CH_REDRAW_MS 0 or 20 to 9999"; exit 2;; esac
[ -n "$SWAP" ] && { [ -n "$SWAP_MD5" ] || { echo "chess: CH_SWAP needs CH_SWAP_MD5"; exit 2; }; SWAP_ENV="DYLD_INSERT_LIBRARIES=/tmp/ch/swap-finish.dylib SWAP_FINISH_COUNT=/tmp/ch/swaps.txt SWAP_FINISH_REDRAW_MS=$REDRAW"; }
CONF=/Library/OSX360/XenosGLDApp.conf; OFF=/Library/OSX360/GPU-OFF
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-220; else timeout 180 ssh $S -n xbox "$1"; fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
[ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"
# The screen saver (the lead, 2026-12-14 17:06): never start under it; its state and vm_stat before the run
[ $DRY = 1 ] || { ss=$(timeout 60 ssh $S -n xbox 'ps -axco command | grep -c "^ScreenSaverEngine$"'); echo "screen saver before: ${ss:-no answer}" | tee -a "$out/steps.txt"; [ "${ss:-1}" = 0 ] || { echo "the screen saver runs (or no answer); nothing done"; exit 1; }; }
[ $DRY = 1 ] || timeout 60 ssh $S -n xbox "vm_stat" | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} END {printf "vm_stat free %s inactive %s wired %s (pages of 4 KiB)\n", f, i, w}' | tr -d . | sed "s/^/before: /" | tee -a "$out/steps.txt"
say "1) stage /tmp/ch (renderer folder and wrapper)"
xbox "ps -axco command | grep -qx $NAME && { echo '$NAME already runs'; exit 1; }; rm -rf /tmp/ch && mkdir -p /tmp/ch/f-app && cd /tmp/ch && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in $LEFT|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" f-app/\$n;; esac; done && mkdir f-app/GLDriverXenosApp.bundle && mkdir -p ChessRun.app/Contents/MacOS && printf '#!/bin/sh\\n$SWAP_ENV GL_RESOURCES=/tmp/ch/f-app/ exec $PROG $DOCARG > /tmp/ch/run.out 2>&1\\n' > ChessRun.app/Contents/MacOS/ChessRun && chmod 755 ChessRun.app/Contents/MacOS/ChessRun && printf '<?xml version=\\\"1.0\\\" encoding=\\\"UTF-8\\\"?>\\n<plist version=\\\"1.0\\\"><dict><key>CFBundleExecutable</key><string>ChessRun</string><key>CFBundleIdentifier</key><string>org.osx360.chessrun</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\\n' > ChessRun.app/Contents/Info.plist && echo staged" || exit 1
if [ $DRY = 1 ]; then echo "DRY copy g5:$APP to xbox:/tmp/ch/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp ($APP_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $APP" | timeout 60 ssh $S xbox "cat > /tmp/ch/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp && [ \$(md5 -q /tmp/ch/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp) = $APP_MD5 ]") || { echo "chess: App GLD copy"; exit 1; }
fi
if [ -n "$SWAP" ]; then if [ $DRY = 1 ]; then echo "DRY copy g5:$SWAP to xbox:/tmp/ch/swap-finish.dylib ($SWAP_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $SWAP" | timeout 60 ssh $S xbox "cat > /tmp/ch/swap-finish.dylib && [ \$(md5 -q /tmp/ch/swap-finish.dylib) = $SWAP_MD5 ]") || { echo "chess: swap helper copy"; exit 1; }
fi; fi
[ -n "$DOC" ] && { xbox "cp \"$DOC\" $DOCARG && ls $DOCARG | wc -l" || exit 1; }
say "2) GPU-OFF + GUI restart (the desktop on software)"
xbox "sudo touch $OFF" || exit 1
[ $DRY = 1 ] || "$here/tools/host/xbox-gui.sh" restart 2>&1 | tee -a "$out/steps.txt" | tail -1
run() {   # NAME 'CONF EXTRA LINES' (each run its own wrapper copy: in queue 86 a second `open` of the same wrapper started nothing)
  say "3) $1: the configuration, then $NAME for $SECONDS_RUN s"
  xbox "printf 'program $PROG\nrows top\ndepth off\n$2' > /tmp/ch/conf && sudo cp /tmp/ch/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" | tee -a "$out/steps.txt"
  xbox "cd /tmp/ch && cp -R ChessRun.app ChessRun-$1.app && sed -i '' s/org.osx360.chessrun/org.osx360.chessrun.$1/ ChessRun-$1.app/Contents/Info.plist && ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/ch/before-$1.txt; open /tmp/ch/ChessRun-$1.app; sleep $SECONDS_RUN; screencapture -x /tmp/ch/shot-$1.png; ps -axco pid,command | awk '\$2 == \"$NAME\" {print \$1}' > /tmp/ch/pid-$1; echo \"pid \$(cat /tmp/ch/pid-$1)\"; [ -s /tmp/ch/pid-$1 ] && { if [ $QUIT = 1 ]; then osascript -e 'tell application \"$NAME\" to quit' >/dev/null 2>&1; sleep 3; ps -axco command | grep -qx $NAME && kill \$(cat /tmp/ch/pid-$1); else kill \$(cat /tmp/ch/pid-$1); fi; }; sleep 2; ps -axco command | grep -cx $NAME | sed 's/^/still running: /'; [ -f /tmp/ch/swaps.txt ] && { echo \"swap helper: \$(cat /tmp/ch/swaps.txt)\"; mv /tmp/ch/swaps.txt /tmp/ch/swaps-$1.txt; }; ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/ch/before-$1.txt - > /tmp/ch/logs-$1.txt; cat /tmp/ch/logs-$1.txt" | tee -a "$out/steps.txt"
  [ $DRY = 1 ] || timeout 60 ssh $S -n xbox "cat /tmp/ch/shot-$1.png" > "$out/shot-$1.png"
  [ $DRY = 1 ] || timeout 60 ssh $S -n xbox 'for f in `cat /tmp/ch/logs-'$1'.txt`; do cat "$f"; done' > "$out/gld-$1.log"
}
run control 'enter 1000000\n'
run app "textures on\nenter 1\nbackoff 1\nnearest 64\ndepth shadow\n$EXTRA"
say "4) the way back: conf and GPU-OFF removed, GUI restart"
xbox "ps -axco command | grep -qx $NAME && echo '$NAME still runs' ; sudo rm -f $CONF $OFF; ls $CONF $OFF 2>&1 | grep -c 'No such' | sed 's/^/absent: /'"
[ $DRY = 1 ] || "$here/tools/host/xbox-gui.sh" restart 2>&1 | tee -a "$out/steps.txt" | tail -1
say "5) counts"
[ $DRY = 1 ] || timeout 60 ssh $S -n xbox "vm_stat" | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} END {printf "vm_stat free %s inactive %s wired %s (pages of 4 KiB)\n", f, i, w}' | tr -d . | tee -a "$out/steps.txt"; [ $DRY = 1 ] || timeout 60 ssh $S -n xbox 'ps -axco command | grep -c "^ScreenSaverEngine$"' | sed "s/^/screen saver after: /" | tee -a "$out/steps.txt"
for n in control app; do
  f="$out/gld-$n.log"; [ -s "$f" ] || { echo "$n: no GLD log" | tee -a "$out/steps.txt"; continue; }
  printf '%s: %s lines; app on %s; attach %s (%s); flush %s, finish %s; GPU frames %s, Apple frames %s, shadows %s; failures %s; first and last call at %s and %s us\n' $n \
    "$(wc -l < "$f" | tr -d ' ')" "$(grep -c ' app on ' "$f")" "$(grep -c ' gldAttachDrawable ' "$f")" "$(grep -a ' app drawable ' "$f" | head -2 | awk '{print $6, $7}' | tr '\n' ' ')" \
    "$(grep -c '^C .* gldFlush ' "$f")" "$(grep -c '^C .* gldFinish ' "$f")" "$(grep -c ' app frame ' "$f")" "$(grep -c ' app apple frame ' "$f")" \
    "$(grep -c ' app shadow ' "$f")" "$(grep -c 'failed' "$f")" "$(grep '^C ' "$f" | head -1 | cut -d' ' -f3)" "$(grep '^C ' "$f" | tail -1 | cut -d' ' -f3)" | tee -a "$out/steps.txt"
  awk '$1 == "C" {print $5}' "$f" | sort | uniq -c | sort -rn | head -14 | sed "s/^/  $n /" | tee -a "$out/steps.txt"
done
