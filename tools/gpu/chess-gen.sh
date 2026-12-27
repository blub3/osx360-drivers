#!/bin/bash
# chess-gen.sh: Chess.app's calls on Apple's generic renderer (0x20200, GLDriver.bundle), logged (2026-12-13, queue 93, after
# queue 92: Chess most likely draws there). A renderer folder /tmp/cg/f-gen with every bundle of OpenGL's Resources except
# GLDriver.bundle and our GLDriver* bundles, plus GLDriverXenosLog.bundle: the logging GLD, which wraps GLDriver.bundle by its
# absolute path and passes every call on. Chess started in the console session by `open` on a wrapper whose script sets
# GL_RESOURCES and execs Chess; CG_SECONDS (default 30) seconds, then quit. No conf, no GPU-OFF, no GUI restart, nothing
# in /System; the GLD's log goes to /var/tmp/xenos-gld.PID.*.log. Needs gpu's claim. Results in gpu-work/$CG_OUT.
#   chess-gen.sh [--dry]
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); out=$top/gpu-work/${CG_OUT:-chess-gen}
SECONDS_RUN=${CG_SECONDS:-30}
case $SECONDS_RUN in [1-9]|[1-9][0-9]) ;; *) echo "chess-gen: CG_SECONDS 1 to 99"; exit 2;; esac
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "chess-gen: the desk is not held by gpu; nothing done"; exit 1; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
LOGB=${CG_LOG:-osx360-build/gpu/r21-out/GLDriverXenosLog.bundle}; LOG_MD5=${CG_LOG_MD5:-81590257d55ac12f0b5edbcfd46707c9}
# CG_EXE: another wrapping GLD executable on the G5 (as GLDriverXenosSlots, which also logs the slot calls); CG_NAME its name
EXE=${CG_EXE:-$LOGB/Contents/MacOS/GLDriverXenosLog}; NAME=${CG_NAME:-GLDriverXenosLog}
PROG=/Applications/Chess.app/Contents/MacOS/Chess
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-220; else timeout 180 ssh $S -n xbox "$1"; fi; }
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
[ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"
say "1) stage /tmp/cg (renderer folder and wrapper)"
xbox "ps -axco command | grep -qx Chess && { echo 'Chess already runs'; exit 1; }; rm -rf /tmp/cg && mkdir -p /tmp/cg/f-gen && cd /tmp/cg && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" f-gen/\$n;; esac; done && mkdir -p ChessGen.app/Contents/MacOS && printf '#!/bin/sh\\nGL_RESOURCES=/tmp/cg/f-gen/ exec $PROG > /tmp/cg/run.out 2>&1\\n' > ChessGen.app/Contents/MacOS/ChessGen && chmod 755 ChessGen.app/Contents/MacOS/ChessGen && printf '<?xml version=\\\"1.0\\\" encoding=\\\"UTF-8\\\"?>\\n<plist version=\\\"1.0\\\"><dict><key>CFBundleExecutable</key><string>ChessGen</string><key>CFBundleIdentifier</key><string>org.osx360.chessgen</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>\\n' > ChessGen.app/Contents/Info.plist && ls f-gen | tr '\\n' ' '" || exit 1
if [ $DRY = 1 ]; then echo "DRY copy g5:$EXE to xbox:/tmp/cg/f-gen/$NAME.bundle/$NAME ($LOG_MD5)"; else
  # a flat bundle, the executable alone (queue 93: in a GL_RESOURCES folder the Contents form was not loaded, the flat one was)
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $EXE" | timeout 60 ssh $S xbox "mkdir -p /tmp/cg/f-gen/$NAME.bundle && cat > /tmp/cg/f-gen/$NAME.bundle/$NAME && [ \$(md5 -q /tmp/cg/f-gen/$NAME.bundle/$NAME) = $LOG_MD5 ]") || { echo "chess-gen: copy"; exit 1; }
fi
say "2) Chess for $SECONDS_RUN s"
xbox "cd /tmp/cg && ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort > before.txt; open /tmp/cg/ChessGen.app; sleep $SECONDS_RUN; ps -axco pid,command | awk '\$2 == \"Chess\" {print \$1}' > pid; echo \"pid \$(cat pid)\"; [ -s pid ] && kill \$(cat pid); sleep 2; ps -axco command | grep -cx Chess | sed 's/^/still running: /'; ls /var/tmp/xenos-gld.*.log 2>/dev/null | sort | comm -13 before.txt - > logs.txt; cat logs.txt" | tee -a "$out/steps.txt"
[ $DRY = 1 ] || timeout 60 ssh $S -n xbox 'for f in `cat /tmp/cg/logs.txt`; do cat "$f"; done' > "$out/gld.log"
say "3) counts"
f="$out/gld.log"
if [ -s "$f" ]; then
  printf 'lines %s; attach %s; flush %s; finish %s; first and last call at %s and %s us\n' "$(wc -l < "$f" | tr -d ' ')" \
    "$(grep -c ' gldAttachDrawable ' "$f")" "$(grep -c '^C .* gldFlush ' "$f")" "$(grep -c '^C .* gldFinish ' "$f")" \
    "$(grep '^C ' "$f" | head -1 | cut -d' ' -f3)" "$(grep '^C ' "$f" | tail -1 | cut -d' ' -f3)" | tee -a "$out/steps.txt"
  awk '$1 == "C" {print $5}' "$f" | sort | uniq -c | sort -rn | head -20 | tee -a "$out/steps.txt"
else echo "no GLD log" | tee -a "$out/steps.txt"; fi
