#!/bin/bash
# q83-run.sh: queue 83 (the owner's frame of 19:00: no restart, no owner at the console): the Dock's genie by numbers on the
# running l2b start, scripted (genie.sh), twice on one boot: (a) GLD r16 (as in 80), (b) GLD r19 (the warp's 16 rows a chunk),
# the same line (80's LINEA). Level 2 is made active by its install and a GUI restart. Criteria in the queue row, written
# before the run. One phase per call, in this order, all under gpu's claim:
#   round PART      PART a or b (queue 83, LINEA), c (r16) or d (r19) with LINEA plus shear (queue 85): l2-install.sh remove (if installed) and install with that part's GLD and LINEA, a GUI restart,
#                   the GLD's lines awaited, the direct check, the marker loop, genie.sh 5 (times kept), the loop stopped, the
#                   display log copied to gpu-work/q83/PART
#   remove          l2-install.sh remove, verify, next-boot.sh, xbox-health.sh --no-gpu-suite
#   cut PART        (this computer only) dock-cut.py over the genie span and the batches of the slow updates
#   q83-run.sh [--dry] PHASE [PART]      --dry prints every step and touches neither the Xbox nor the G5
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
phase=${1:?usage: q83-run.sh [--dry] round|eye|eyestop|remove|cut [a|b|c|d|e|f]}
PART=${2:-}
case $phase in round|cut|eye|eyestop) case $PART in a|b|c|d|e|f) ;; *) echo "q83-run: $phase needs a or b"; exit 2;; esac;; esac
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; work=$top/gpu-work/${Q83_WORK:-q83/${PART:-none}}   # Q83_WORK (2026-12-13 22:00): another folder under gpu-work, so a later sitting keeps 87's
D=; [ $DRY = 1 ] && D=--dry
GLDA=osx360-build/gpu/r16-out/GLDriverXenos-direct; GLDAMD5=381e1642537298dca1f8b131daa5e240
GLDB=${Q83_GLDB:-osx360-build/gpu/r19-out/GLDriverXenos-direct};   # Q83_GLDB with Q83_GLDB_MD5: another build in r19's place
 GLDBMD5=${Q83_GLDB_MD5:-1e9279781fe8671fedc57450388c5e2f}   # r19, built 19:31 (d4546a9 + 45996dd), 34 PASS
PLUG=osx360-build/tools-out/null2d/XenosNull2D.plugin; PLUGMD5=9ebd189035ec3f384871720f9d1a2270
LINEA='direct 2147483647 2073600 9 paced cache lazy private pictures alphazero texlog reuse quick filter frac warp layers'
CONF=/Library/OSX360/XenosGLD.conf; OFF=/Library/OSX360/GPU-OFF
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
case $phase in cut) ;; round|eye|eyestop|remove)
  [ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "q83-run: the desk is not held by gpu; nothing done"; exit 1; } ;;
  *) echo "q83-run: unknown phase $phase"; exit 2;; esac
case $phase in round|eye) [ $DRY = 1 ] || "$(dirname "$0")/one-cpu.sh" || exit 1;; esac   # eyestop and remove must always work
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1"; else timeout 120 ssh $S -n xbox "$1"; fi; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*"; else "$@"; fi; }
stop() { echo "q83-run $phase: FAIL $*"; exit 1; }
setline() {   # the conf line as l2-install.sh writes it (root:wheel 644), then checked
  case "$1" in direct\ *) ;; *) stop "not a direct line";; esac
  [ ${#1} -le 125 ] || stop "the line is too long"
  xbox "echo '$1' > /tmp/q83-conf && sudo cp /tmp/q83-conf $CONF && rm /tmp/q83-conf && sudo chown root:wheel $CONF && sudo chmod 644 $CONF && cat $CONF" || stop "conf"
  [ $DRY = 1 ] || [ "$(xbox "cat $CONF")" = "$1" ] || stop "the conf line did not take"
}
server_log() { [ $DRY = 1 ] && { echo /var/tmp/xenos-display.PID.log; return; }; xbox 'ps -axwwo pid,command | awk "\$2 ~ /\/CoreGraphics.framework\/Resources\/WindowServer\$/ {print \$1}" | tail -1' | { read p; xbox "ls -t /var/tmp/xenos-display.$p.log /var/tmp/xenos-display.$p.[0-9]*.log 2>/dev/null | head -1"; }; }   # 79: the newest log of that PID (a taken name gets .1)
date
[ $DRY = 1 ] || mkdir -p "$work"
case $phase in
eyestop)
  if [ $DRY = 1 ]; then echo "DRY kill the markers; copy the display log to $work"; else
    [ -f "$work/markers.pid" ] && kill "$(cat "$work/markers.pid")" 2>/dev/null; rm -f "$work/markers.pid"
    log=$(cat "$work/display-log-name")
    xbox "sudo cat $log" > "$work/$(basename "$log")" || echo "the display log could not be copied"
    xbox "grep -c '^display: given up' $log" | sed 's/^/given up lines: /' | tee "$work/given-up.txt"
  fi ;;
round|eye)
  case $PART in a|c|f) G=$GLDA; GM=$GLDAMD5;; *) G=$GLDB; GM=$GLDBMD5;; esac   # queue 87, the owner's Dock with shear: e r19, f r16
  # queue 85: 80b's line, where the warps are, without texlog (it only logs): 113 characters, l2-install takes under 120
  LINE=$LINEA; SH=0; case $PART in c|d) LINE="${LINEA/ texlog/} shear"; SH=1;; e|f) LINE="${LINEA/ texlog/} shear"; SH=1;; esac
  if [ -n "${Q83_LINE:-}" ]; then LINE=$Q83_LINE; case " $LINE " in *" shear "*) SH=1;; *) SH=0;; esac; fi   # Q83_LINE: another conf line
  [ "$GM" = unknown ] && stop "the r19 md5 is not set (Q83_GLDB_MD5)"
  installed=$(xbox "[ -e /System/Library/Extensions/GLDriverXenosLog.bundle ] && echo yes || echo no")
  [ "$installed" = yes ] && { "$here/tools/host/l2-install.sh" $D remove || stop "remove before install"; }
  "$here/tools/host/l2-install.sh" $D install "$G" $GM "$PLUG" $PLUGMD5 "$LINE" || stop "install"
  xbox "ls $OFF 2>&1 | grep -q 'No such' && echo 'GPU-OFF absent'" || stop "GPU-OFF is there"
  tool "$here/tools/host/xbox-gui.sh" restart || stop "GUI restart"
  log=$(server_log); echo "display log $log"
  [ $DRY = 1 ] || xbox "for i in \$(jot 30); do grep -m1 'display: layers (r14)' $log && { [ $SH = 1 ] || grep -m1 'display: texlog' $log; } && { [ $SH = 0 ] || grep -m1 'display: shear (r16)' $log; } && exit 0; sleep 1; done; exit 1" ||
    stop "the GLD did not take the line (no r14 or texlog lines in 30 s)"
  # the direct check, as q80's
  DC=/var/tmp/xenos-direct-check
  before=0; [ $DRY = 1 ] || before=$(xbox "grep -c '^display: direct check' $log")
  if [ $DRY = 1 ]; then echo "DRY copy osx360-build/gpu/r7-out/ws-scene (6afc5680...) to /tmp/l2-ws-scene unless there"; else
    xbox "[ \$(md5 -q /tmp/l2-ws-scene 2>/dev/null) = 6afc56807484b62dd057cccc3a2615b1 ]" ||
      (set -o pipefail; timeout 60 ssh $S -n g5 "cat osx360-build/gpu/r7-out/ws-scene" |
        timeout 60 ssh $S xbox "cat > /tmp/l2-ws-scene && chmod 700 /tmp/l2-ws-scene && [ \$(md5 -q /tmp/l2-ws-scene) = 6afc56807484b62dd057cccc3a2615b1 ]") ||
      stop "ws-scene copy"
  fi
  xbox "sudo touch $DC && sudo chown windowserver:windowserver $DC"
  dir=$(xbox 'mktemp -d /tmp/l2-scene.XXXXXX'); [ $DRY = 1 ] && dir=TEMP
  xbox "/tmp/l2-ws-scene --tiny-settle-wide '$dir' $log" | tail -2
  xbox "rm -f '$dir'/step[0-4]; rmdir '$dir'"
  xbox "for i in 1 2 3 4 5 6 7 8 9 10; do [ -e $DC ] || exit 0; sleep 1; done; exit 1" || stop "no update took the direct check"
  if [ $DRY = 0 ]; then
    xbox "for i in \$(jot 20); do [ \$(grep -c '^display: direct check' $log) -ge $((before + 2)) ] && exit 0; sleep 1; done; exit 0"
    xbox "grep '^display: direct check' $log" | tail -n +$((before + 1)) | tee "$work/direct-check.txt"
    grep -q "0 pixels differ\|, 0 by more than 2" "$work/direct-check.txt" && echo "direct check: PASS (0 over 2)" || echo "direct check: NOT EXACT (recorded)"
  fi
  if [ $phase = eye ]; then   # the owner's Dock: the markers run in the background until eyestop
    if [ $DRY = 1 ]; then echo "DRY use-markers.sh $log in the background (pid into $work/markers.pid)"; else
      [ -e "$work/markers.txt" ] && stop "$work/markers.txt exists"
      echo "$log" > "$work/display-log-name"
      nohup "$here/tools/gpu/use-markers.sh" "$log" "$work/markers.txt" > "$work/markers.out" 2>&1 & echo $! > "$work/markers.pid"
      sleep 6; tail -1 "$work/markers.txt" || stop "no marker line"
    fi
    date; exit 0
  fi
  # markers, the genie, stop
  if [ $DRY = 1 ]; then echo "DRY use-markers.sh $log; genie.sh 5; kill; copy $log"; else
    [ -e "$work/markers.txt" ] && stop "$work/markers.txt exists"
    nohup "$here/tools/gpu/use-markers.sh" "$log" "$work/markers.txt" > "$work/markers.out" 2>&1 & echo $! > "$work/markers.pid"
    sleep 6
    date +%H:%M:%S | sed 's/$/ genie start (this computer)/' | tee "$work/genie.txt"
    "$here/tools/gpu/genie.sh" 5 | tee -a "$work/genie.txt"
    date +%H:%M:%S | sed 's/$/ genie end (this computer)/' | tee -a "$work/genie.txt"
    sleep 4; kill "$(cat "$work/markers.pid")" 2>/dev/null; rm -f "$work/markers.pid"
    xbox "sudo cat $log" > "$work/$(basename "$log")" || echo "the display log could not be copied"
    xbox "grep -c '^display: given up' $log" | sed 's/^/given up lines: /' | tee "$work/given-up.txt"
  fi ;;
remove)
  "$here/tools/host/l2-install.sh" $D remove || stop "remove"
  tool "$here/tools/host/l2-install.sh" verify
  tool "$top/coordination/xbox/next-boot.sh"
  tool "$here/tools/host/xbox-health.sh" --no-gpu-suite "$top/gpu-work/q83/health.txt" | tail -1 ;;
cut)
  L=$(ls "$work"/xenos-display.*.log | head -1); t0=$(awk '/genie start \(this/ {print $1}' "$work/genie.txt"); t1=$(awk '/genie end \(this/ {print $1}' "$work/genie.txt")
  python3 -I "$here/tools/gpu/dock-cut.py" "$L" "$work/markers.txt" "$PART=$t0" "end=$t1" ;;
esac
date
