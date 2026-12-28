#!/bin/bash
# flurry.sh: a real OpenGL program already on the Xbox's disk through the App GLD (2026-12-13, the owner's frame of 19:00):
# Flurry.saver in ScreenSaverEngine, 20 s twice, on a boot with XenosGPU loaded and the desktop on software (GPU-OFF), as A1:
#   control  the program named with "enter 1000000": every frame Apple's, each counted by an "app apple frame" line
#   app      "textures on, enter 1, backoff 1, nearest 64": frames on the GPU where G-03 takes them
# The renderer folder is A1's f-app (GLDriverXenosApp wrapping GLRendererFloat, plus Apple's other bundles), by GL_RESOURCES
# for this process only; nothing in /System changes. Afterwards: the conf and GPU-OFF removed, a GUI restart. Needs gpu's
# claim. Results in gpu-work/$FL_OUT (default flurry).
#   flurry.sh [--dry]
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; out=$top/gpu-work/${FL_OUT:-flurry}
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "flurry: the desk is not held by gpu; nothing done"; exit 1; }
[ $DRY = 1 ] || "$(dirname "$0")/one-cpu.sh" || exit 1
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
APP=osx360-build/gpu/r18-out/GLDriverXenosApp; APP_MD5=bcf42b5ce99a4c55d11eb97d967eeb94
# the path as realpath gives it (the GLD names its program so; 84's first try named the Resources link: 'app off 5')
ENGINE=/System/Library/Frameworks/ScreenSaver.framework/Versions/A/Resources/ScreenSaverEngine.app/Contents/MacOS/ScreenSaverEngine
CONF=/Library/OSX360/XenosGLDApp.conf; OFF=/Library/OSX360/GPU-OFF
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | head -3; else timeout 180 ssh $S -n xbox "$1"; fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
[ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"
say "1) stage /tmp/fl"
xbox "rm -rf /tmp/fl && mkdir -p /tmp/fl/f-app && cd /tmp/fl && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in GLRendererFloat.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" f-app/\$n;; esac; done && mkdir f-app/GLDriverXenosApp.bundle && echo staged"
if [ $DRY = 1 ]; then echo "DRY copy g5:$APP to xbox:/tmp/fl/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp ($APP_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $APP" | timeout 60 ssh $S xbox "cat > /tmp/fl/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp && [ \$(md5 -q /tmp/fl/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp) = $APP_MD5 ]") || { echo "flurry: App GLD copy"; exit 1; }
fi
# FL_OPEN=1 (queue 86): ScreenSaverEngine started in the console session by `open` on a wrapper application in /tmp/fl, whose
# script sets GL_RESOURCES and execs it (84: started from SSH it got no drawable). Otherwise from SSH, as 84.
if [ "${FL_OPEN:-0}" = 1 ]; then
  xbox "mkdir -p /tmp/fl/FlurryRun.app/Contents/MacOS && printf '#!/bin/sh\nGL_RESOURCES=/tmp/fl/f-app/ exec $ENGINE -module Flurry > /tmp/fl/open.out 2>&1\n' > /tmp/fl/FlurryRun.app/Contents/MacOS/FlurryRun && chmod 755 /tmp/fl/FlurryRun.app/Contents/MacOS/FlurryRun && printf '<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple Computer//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\"><dict><key>CFBundleExecutable</key><string>FlurryRun</string><key>CFBundleIdentifier</key><string>org.osx360.flurryrun</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\n' > /tmp/fl/FlurryRun.app/Contents/Info.plist && echo wrapper"
fi
say "2) GPU-OFF + GUI restart (the desktop on software)"
xbox "sudo touch $OFF" || exit 1
[ $DRY = 1 ] || "$here/tools/host/xbox-gui.sh" restart 2>&1 | tee -a "$out/steps.txt" | tail -1
run() {   # NAME 'CONF EXTRA LINES': 20 s of Flurry
  if [ "${FL_OPEN:-0}" = 1 ]; then START='open /tmp/fl/FlurryRun.app'; else START="(GL_RESOURCES=/tmp/fl/f-app/ $ENGINE -module Flurry > /tmp/fl/$1.out 2>&1 &)"; fi
  say "3) $1: the configuration, then Flurry for 20 s"
  xbox "printf 'program $ENGINE\nrows top\ndepth off\n$2' > /tmp/fl/conf && sudo mkdir -p /Library/OSX360 && sudo cp /tmp/fl/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" | tee -a "$out/steps.txt"
  xbox "ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/fl/before-$1.txt; $START; sleep 20; killall ScreenSaverEngine; sleep 2; ps -ax | grep -c '[S]creenSaverEngine' | sed 's/^/still running: /'; ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/fl/before-$1.txt - > /tmp/fl/logs-$1.txt; for f in \`cat /tmp/fl/logs-$1.txt\`; do echo \"== \$f\"; head -1 \"\$f\"; grep -a ' app ' \"\$f\"; done > /tmp/fl/lines-$1.txt; wc -l < /tmp/fl/lines-$1.txt | sed 's/^/lines: /'; cat /tmp/fl/$1.out | head -5" | tee -a "$out/steps.txt"
  [ $DRY = 1 ] || timeout 60 ssh $S -n xbox "cat /tmp/fl/lines-$1.txt" > "$out/lines-$1.txt"
  [ $DRY = 1 ] || timeout 60 ssh $S -n xbox 'for f in `cat /tmp/fl/logs-'$1'.txt`; do cat "$f"; done' > "$out/gld-$1.log"
}
run control 'enter 1000000\n'
run app 'textures on\nenter 1\nbackoff 1\nnearest 64\n'
say "4) the way back: conf and GPU-OFF removed, GUI restart"
xbox "sudo rm -f $CONF $OFF; ls $CONF $OFF 2>&1 | grep -c 'No such' | sed 's/^/absent: /'"
[ $DRY = 1 ] || "$here/tools/host/xbox-gui.sh" restart 2>&1 | tee -a "$out/steps.txt" | tail -1
say "5) counts"
for n in control app; do
  [ -f "$out/lines-$n.txt" ] || continue
  printf '%s: on %s, frames GPU %s, Apple %s, failures %s\n' $n "$(grep -c 'app on' "$out/lines-$n.txt")" "$(grep -c 'app frame ' "$out/lines-$n.txt")" \
    "$(grep -c 'app apple frame' "$out/lines-$n.txt")" "$(grep -c 'failed' "$out/lines-$n.txt")" | tee -a "$out/steps.txt"
done
for n in control app; do   # window drawables take no GPU frame: the frames from the GLD's own call lines
  [ -f "$out/gld-$n.log" ] || continue
  printf '%s: attach %s, drawable %s, flush %s, swap %s, finish %s, last call at %s us\n' $n "$(grep -c ' gldAttachDrawable ' "$out/gld-$n.log")" \
    "$(grep -a 'app drawable' "$out/gld-$n.log" | head -1 | cut -d' ' -f4-)" "$(grep -c '^C .* gldFlush ' "$out/gld-$n.log")" \
    "$(grep -c '^C .* gldSwapBuffers ' "$out/gld-$n.log")" "$(grep -c '^C .* gldFinish ' "$out/gld-$n.log")" "$(tail -1 "$out/gld-$n.log" | cut -d' ' -f3)" | tee -a "$out/steps.txt"
done
