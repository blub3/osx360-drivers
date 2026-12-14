#!/bin/bash
# mf.sh (2026-12-14, decision 41 condition 4; r42): a test program (mip-floor or clamp-edge) on the Xbox through an App GLD, its frames read
# back, and its analysis (mip-floor.py: the level per pixel against GL's rule; clamp-edge.py: GL_CLAMP's edges). As q3.sh: a wrapper
# application in /tmp/mf started in the console session, a renderer folder (GL_RESOURCES) with Apple's bundles but
# GLDriver.bundle, the App GLD wrapping Apple's generic renderer, its configuration in /Library/OSX360/XenosGLDApp.conf for
# the run only.
#   MF_APP / MF_APP_MD5   the App GLD build on the G5 (GLDriverXenosAppG)
#   MF_NAME               mip-floor (twelve frames, mip-floor.py), clamp-edge (r42: six frames, clamp-edge.py) or
#                         switch-scene (r45: six frames, switch-scene.py; two runs compared with switch-scene.py --pair)
#   MF_BIN / MF_BIN_MD5   that program built on the G5
#   MF_CONF               configuration lines after the program line, ';' between them
#   mf.sh [--dry]         results in gpu-work/${MF_OUT:-mf}; --dry prints the steps and touches neither the Xbox nor the G5
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); out=$top/gpu-work/${MF_OUT:-mf}; here=$(cd "$(dirname "$0")" && pwd)
NAME=${MF_NAME:-mip-floor}
case $NAME in mip-floor) FRAMES="1 2 3 4 5 6 7 8 9 10 11 12";; clamp-edge|switch-scene) FRAMES="1 2 3 4 5 6";; *) echo "mf: MF_NAME mip-floor, clamp-edge or switch-scene"; exit 2;; esac
APP=${MF_APP:-}; APP_MD5=${MF_APP_MD5:-}; BIN=${MF_BIN:-}; BIN_MD5=${MF_BIN_MD5:-}
[ -n "$APP" ] && [ -n "$APP_MD5" ] && [ -n "$BIN" ] && [ -n "$BIN_MD5" ] || { echo "mf: MF_APP, MF_APP_MD5, MF_BIN and MF_BIN_MD5 are needed"; exit 2; }
CONF_LINES=${MF_CONF:-rows top;depth shadow;enter 3;textures on;zscale 1073741824;homogeneous on;background on;mipmaps gpu;times on}
case $CONF_LINES in *[!A-Za-z0-9\ \;-]*) echo "mf: MF_CONF: letters, digits, spaces, '-' and ';'"; exit 2;; esac
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "mf: the desk is not held by gpu; nothing done"; exit 1; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
PROG=/private/tmp/mf/$NAME; CONF=/Library/OSX360/XenosGLDApp.conf
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-260; else timeout 180 ssh $S -n xbox "$1"; fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
copy() {   # g5 path, xbox path, md5
  if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; else
    (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]") || { echo "mf: copy of $1"; exit 1; }
  fi
}
[ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"
[ $DRY = 1 ] || { ss=$(timeout 60 ssh $S -n xbox 'ps -axco command | grep -c "^ScreenSaverEngine$"'); echo "screen saver before: ${ss:-no answer}" | tee -a "$out/steps.txt"; [ "${ss:-1}" = 0 ] || { echo "the screen saver runs (or no answer); nothing done"; exit 1; }; }
[ $DRY = 1 ] || timeout 60 ssh $S -n xbox "vm_stat" | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} END {printf "vm_stat free %s inactive %s wired %s (pages of 4 KiB)\n", f, i, w}' | tr -d . | sed "s/^/before: /" | tee -a "$out/steps.txt"
say "1) stage /tmp/mf (wrapper, renderer folder, $NAME, App GLD)"
xbox "ps -axco command | grep -qx $NAME && { echo '$NAME already runs'; exit 1; }; rm -rf /tmp/mf && mkdir -p /tmp/mf/r /tmp/mf/MFRun.app/Contents/MacOS /tmp/mf/f-app && cd /tmp/mf && printf '#!/bin/sh\\nGL_RESOURCES=/tmp/mf/f-app/ $PROG /tmp/mf/r > /tmp/mf/r/out.txt 2>&1\\necho \$? > /tmp/mf/r/status\\n' > MFRun.app/Contents/MacOS/MFRun && chmod 755 MFRun.app/Contents/MacOS/MFRun && printf '<?xml version=\\\"1.0\\\" encoding=\\\"UTF-8\\\"?>\\n<plist version=\\\"1.0\\\"><dict><key>CFBundleExecutable</key><string>MFRun</string><key>CFBundleIdentifier</key><string>org.osx360.mfrun</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\\n' > MFRun.app/Contents/Info.plist && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" f-app/\$n;; esac; done && mkdir f-app/GLDriverXenosApp.bundle && cat MFRun.app/Contents/MacOS/MFRun && echo staged" | tee -a "$out/steps.txt" | grep -q -e '^staged' -e '^DRY' || { echo "mf: staging"; exit 1; }
copy "$BIN" "$PROG" "$BIN_MD5"
copy "$APP" /tmp/mf/f-app/GLDriverXenosApp.bundle/GLDriverXenosApp "$APP_MD5"
LINES=$(printf '%s' "$CONF_LINES" | sed 's/;/\\n/g')
xbox "printf 'program \"$PROG\"\\n$LINES\\n' > /tmp/mf/conf && sudo cp /tmp/mf/conf $CONF && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" | tee -a "$out/steps.txt"
say "2) $NAME (frames $FRAMES, 60 s at most)"
xbox "ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > /tmp/mf/before.txt; open /tmp/mf/MFRun.app; t=0; while [ \$t -lt 60 ] && [ ! -s /tmp/mf/r/status ]; do sleep 2; t=\$((t + 2)); done; echo \"waited \$t s, status \$(cat /tmp/mf/r/status 2>/dev/null)\"; p=\$(ps -axco pid,command | awk '\$2 == \"$NAME\" {print \$1}'); [ -n \"\$p\" ] && { echo \"still running: kill \$p\"; kill \$p; sleep 2; }; ps -axco command | grep -cx $NAME | sed 's/^/still running: /'; ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 /tmp/mf/before.txt - > /tmp/mf/logs.txt; cat /tmp/mf/logs.txt" | tee -a "$out/steps.txt"
xbox "sudo rm -f $CONF; ls $CONF 2>&1 | grep -c 'No such' | sed 's/^/conf absent: /'" | tee -a "$out/steps.txt"
if [ $DRY = 0 ]; then
  timeout 60 ssh $S -n xbox "cat /tmp/mf/r/out.txt" > "$out/out.txt"
  for n in $FRAMES; do timeout 60 ssh $S -n xbox "cat /tmp/mf/r/frame-$n.raw" > "$out/frame-$n.raw"; done
  timeout 60 ssh $S -n xbox 'for f in `cat /tmp/mf/logs.txt`; do cat "$f"; done' > "$out/gld.log"
  say "3) results"
  timeout 60 ssh $S -n xbox "vm_stat" | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} END {printf "vm_stat free %s inactive %s wired %s (pages of 4 KiB)\n", f, i, w}' | tr -d . | tee -a "$out/steps.txt"
  { cat "$out/out.txt"; grep -a -m1 -E ' app (on|off) ' "$out/gld.log"; echo "app apple frames $(grep -a -c ' app apple frame ' "$out/gld.log"), GPU frames $(grep -a -c ' app frame ' "$out/gld.log"), failure lines $(grep -a -c -i fail "$out/gld.log")"; } | tee -a "$out/steps.txt"
  python3 -I "$here/$NAME.py" "$out/analysis.txt" "$out" | tee -a "$out/steps.txt"
fi
