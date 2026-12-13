#!/bin/bash
# swaps.sh: does every swap of a windowed GL context reach the screen on the software desktop? (2026-12-13, after queue 93 and
# the owner's Chess look). gl-swaps (6 steps, 700 ms apart: a colour per step, swapped, then counted in Tiger's framebuffer)
# with cgs-spy.dylib inserted (the window server calls of libGLSystem logged with their results), started in the console
# session by `open` on a wrapper application in /tmp/sw (one per run), Apple's renderers only (no GL_RESOURCES). Two runs:
# double-buffered (swap) and single-buffered (glFlush). No conf, nothing in /System, no GUI restart, no GLD start.
# Needs gpu's claim. Results in gpu-work/$SW_OUT (default swaps).
#   swaps.sh [--dry]
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); out=$top/gpu-work/${SW_OUT:-swaps}
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "swaps: the desk is not held by gpu; nothing done"; exit 1; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
B=osx360-build/gpu/swaps
SW_MD5=${SW_MD5:-e4a6360dc655f5734d2fd80f277df1f3}; SPY_MD5=${SPY_MD5:-db2340fd284b8b7494598491fbe1636b}
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-220; else timeout 120 ssh $S -n xbox "$1"; fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
[ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"
say "1) stage /tmp/sw"
xbox "ps -axco command | grep -qx gl-swaps && { echo 'gl-swaps already runs'; exit 1; }; rm -rf /tmp/sw && mkdir -p /tmp/sw && echo staged" || exit 1
for f in gl-swaps:$SW_MD5 cgs-spy.dylib:$SPY_MD5; do
  n=${f%%:*}; m=${f#*:}
  if [ $DRY = 1 ]; then echo "DRY copy g5:$B/$n to xbox:/tmp/sw/$n ($m)"; continue; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $B/$n" | timeout 60 ssh $S xbox "cat > /tmp/sw/$n && chmod 755 /tmp/sw/$n && [ \$(md5 -q /tmp/sw/$n) = $m ]") || { echo "swaps: copy $n"; exit 1; }
done
run() {   # NAME 'ARGUMENTS'
  say "2) $1: gl-swaps $2 with cgs-spy"
  xbox "cd /tmp/sw && mkdir -p W-$1.app/Contents/MacOS && printf '#!/bin/sh\\ncd /tmp/sw\\nDYLD_INSERT_LIBRARIES=/tmp/sw/cgs-spy.dylib ./gl-swaps $2 > /tmp/sw/$1.out 2>&1\\necho exit \$? >> /tmp/sw/$1.out\\n' > W-$1.app/Contents/MacOS/W-$1 && chmod 755 W-$1.app/Contents/MacOS/W-$1 && printf '<?xml version=\\\"1.0\\\" encoding=\\\"UTF-8\\\"?>\\n<plist version=\\\"1.0\\\"><dict><key>CFBundleExecutable</key><string>W-$1</string><key>CFBundleIdentifier</key><string>org.osx360.swaps.$1</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\\n' > W-$1.app/Contents/Info.plist && ls /var/tmp/cgs-spy.*.log 2>/dev/null | sort > before-$1.txt; open /tmp/sw/W-$1.app; for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do sleep 1; grep -q '^exit' /tmp/sw/$1.out 2>/dev/null && break; done; ps -axco pid,command | awk '\$2 == \"gl-swaps\" {print \$1}' | xargs kill 2>/dev/null; cat /tmp/sw/$1.out; ls /var/tmp/cgs-spy.*.log 2>/dev/null | sort | comm -13 before-$1.txt - > spy-$1.txt; cat spy-$1.txt" | tee -a "$out/steps.txt"
  [ $DRY = 1 ] || timeout 60 ssh $S -n xbox 'for f in `cat /tmp/sw/spy-'$1'.txt`; do cat "$f"; done' > "$out/spy-$1.log"
  [ -s "$out/spy-$1.log" ] && awk '{print $2}' "$out/spy-$1.log" | sort | uniq -c | sed "s/^/  $1 /" | tee -a "$out/steps.txt"
}
run double '6 700'
run single '6 700 single'
say "3) after: gl-swaps gone"
xbox "ps -axco command | grep -cx gl-swaps | sed 's/^/gl-swaps running: /'"
