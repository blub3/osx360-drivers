#!/bin/bash
# winbuf.sh: where does Apple's renderer keep a GL window's colour buffer (2026-12-14, round (b) of the unattended OpenGL
# session)? gl-winbuf (tools/gpu/gl-winbuf.c) started in the console session by `open` on a wrapper application in /tmp/wb
# (one per run), Apple's renderers only (no GL_RESOURCES, no conf), as swaps.sh does. No GUI restart, no GLD start, nothing in
# /System. Needs gpu's claim. Results in gpu-work/$WB_OUT (default winbuf).
# gl-winbuf is built alone on the G5 in ~/osx360-build/gpu/winbuf: gcc -isysroot /Developer/SDKs/MacOSX10.4u.sdk
# -mmacosx-version-min=10.4 -arch ppc -std=gnu99 -Wall -Wextra -O2 -framework GLUT -framework OpenGL -o gl-winbuf gl-winbuf.c
#   winbuf.sh [--dry] [NAME 'ARGUMENTS']...     (default: three runs, d320 '320 double depth', d200 '200 double depth',
#                                                s320 '320 single depth')
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); out=$top/gpu-work/${WB_OUT:-winbuf}
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "winbuf: the desk is not held by gpu; nothing done"; exit 1; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
B=osx360-build/gpu/winbuf; WB_MD5=${WB_MD5:-c53c336ff3ca2f3933c31baabdeecd77}
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-220; else timeout 120 ssh $S -n xbox "$1"; fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
[ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"
say "1) stage /tmp/wb"
xbox "ps -axco command | grep -qx gl-winbuf && { echo 'gl-winbuf already runs'; exit 1; }; rm -rf /tmp/wb && mkdir -p /tmp/wb && echo staged" || exit 1
if [ $DRY = 1 ]; then echo "DRY copy g5:$B/gl-winbuf to xbox:/tmp/wb/gl-winbuf ($WB_MD5)"
else (set -o pipefail; timeout 60 ssh $S -n g5 "cat $B/gl-winbuf" | timeout 60 ssh $S xbox "cat > /tmp/wb/gl-winbuf && chmod 755 /tmp/wb/gl-winbuf && [ \$(md5 -q /tmp/wb/gl-winbuf) = $WB_MD5 ]") || { echo "winbuf: copy"; exit 1; }
fi
run() {   # NAME 'ARGUMENTS'
  say "2) $1: gl-winbuf $2"
  xbox "cd /tmp/wb && mkdir -p W-$1.app/Contents/MacOS && printf '#!/bin/sh\\ncd /tmp/wb\\n./gl-winbuf $2 > /tmp/wb/$1.out 2>&1\\necho exit \$? >> /tmp/wb/$1.out\\n' > W-$1.app/Contents/MacOS/W-$1 && chmod 755 W-$1.app/Contents/MacOS/W-$1 && printf '<?xml version=\\\"1.0\\\" encoding=\\\"UTF-8\\\"?>\\n<plist version=\\\"1.0\\\"><dict><key>CFBundleExecutable</key><string>W-$1</string><key>CFBundleIdentifier</key><string>org.osx360.winbuf.$1</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\\n' > W-$1.app/Contents/Info.plist && open /tmp/wb/W-$1.app; for i in \$(jot 120); do sleep 1; grep -q '^exit' /tmp/wb/$1.out 2>/dev/null && break; done; ps -axco pid,command | awk '\$2 == \"gl-winbuf\" {print \$1}' | xargs kill 2>/dev/null; cat /tmp/wb/$1.out" | tee -a "$out/steps.txt" > "$out/$1.out"
  grep -E 'buffers|result|^exit' "$out/$1.out" 2>/dev/null | sed "s/^/  $1 /"
}
if [ $# = 0 ]; then set -- d320 '320 double depth' d200 '200 double depth' s320 '320 single depth'; fi
while [ $# -ge 2 ]; do
  case $2 in *[!0-9a-z\ ]*) echo "winbuf: arguments are words and numbers"; exit 2;; esac
  run "$1" "$2"; shift 2
done
say "3) after: gl-winbuf gone"
xbox "ps -axco command | grep -cx gl-winbuf | sed 's/^/gl-winbuf running: /'"
