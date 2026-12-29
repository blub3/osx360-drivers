#!/bin/bash
# scenes-mrg.sh (gpu, 2026-12-27; row 231 criterion 3, decision 85): queue 51's desktop scene run with the branch tip's
# desktop GLD, on a boot whose XenosGPU and XenosAccel come from the boot archive (mf2). Queue 51/52 ran it through
# ws-g3.sh, which loads XenosAccel by hand and refuses when it is loaded, so this script installs level 2 the way the l2b
# and l3s sessions do (l2-install.sh, a GUI restart) and then plays what ws-g3.sh --scenes 3 played, in the same format:
# tools/gpu/scenes 01 to 09 three times each (a "# warm-up" scene once first, not counted), then window-bench moves once;
# scenes.txt with the display log's sizes before and after each run, so scene-split.py, stage-split.py and cap-split.py
# read it as they read queue 51's. The conf line is queue 51's, word for word. Differences from queue 51/52, said in row
# 231 before the run: the install path (l2-install.sh instead of ws-g3.sh), three processors (queue 51/52: one), the
# kernel drivers of the boot archive, no tiny scene against GL-off references (correctness by the GLD's direct checks:
# one asked before each scene from the second on, as ws-g3.sh asked them; 0 pixels over 2 each), no five minutes of
# desktop use before the scenes.
#   scenes-mrg.sh [--dry] run GLD_G5_PATH GLD_MD5    the run, then the way back (remove, GUI restart onto software,
#                                                     next-boot.sh, health) and the splits; records in gpu-work/scenes-mrg-MMDD-HHMM
#   scenes-mrg.sh [--dry] remove                     the way back alone
# MRG_OWNER='the owner's words, with their time': an attended run (logged). Without it the console must be idle (the screen
# saver running or no input for 600 s), as q3-demo-run.sh asks. --dry prints every step and touches neither machine.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
phase=${1:?usage: scenes-mrg.sh [--dry] run GLD_G5_PATH GLD_MD5 | remove}
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
PLUG=osx360-build/tools-out/null2d/XenosNull2D.plugin; PLUGMD5=9ebd189035ec3f384871720f9d1a2270
DRIVE=osx360-build/tools-out/b17gld/desk-drive; DRIVEMD5=2afbc8c321fa5c5e6aa1a86a63e549d7
WAKE=osx360-build/gpu/wake/saver-wake; WAKEMD5=310a660e6e441394530be4fbfd6ec07c
BENCHMD5=70e2d4b977cf72dd098325c917cd95cf
LINE='direct 2147483647 480000 1 paced cache lazy private pictures alphazero texlog stagetime reuse quick'   # queue 51's
DC=/var/tmp/xenos-direct-check
case $phase in
  run) GLD=${2:?run needs GLD_G5_PATH GLD_MD5}; GLDMD5=${3:?run needs GLD_G5_PATH GLD_MD5}
       case $GLDMD5 in [0-9a-f]*) [ ${#GLDMD5} = 32 ] || { echo "scenes-mrg: GLD_MD5 is not an md5"; exit 2; };; *) echo "scenes-mrg: GLD_MD5 is not an md5"; exit 2;; esac;;
  remove) ;;
  *) echo "scenes-mrg: unknown phase $phase"; exit 2;;
esac
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "scenes-mrg: the desk is not held by gpu; nothing done"; exit 1; }
out=$top/gpu-work/scenes-mrg-$(date +%m%d-%H%M); [ $DRY = 1 ] && out=$(mktemp -d)
[ -e "$out" ] && [ $DRY = 0 ] && { echo "scenes-mrg: $out exists"; exit 2; }
mkdir -p "$out"
log() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 120 ssh $S -n xbox "$1"; fi; }
tool() { if [ $DRY = 1 ]; then echo "DRY $*" | cut -c1-240; else "$@"; fi; }
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]"); }
back() {   # the way back: everything of level 2 away, software, the boot kind kept, health
  log "back) l2-install.sh remove, GUI restart onto software, next-boot.sh, health"
  tool "$here/tools/host/l2-install.sh" remove 2>&1 | tail -4 | tee -a "$out/steps.txt"
  XBOX_GUI_WAKE=/tmp/sw/saver-wake tool "$here/tools/host/xbox-gui.sh" restart 2>&1 | tee -a "$out/gui-back.txt" | tail -2
  xbox "sudo rm -f $DC; rm -rf /tmp/scenes-mrg; ls /System/Library/Extensions | grep -c GLDriverXenosLog | sed 's/^/GLDriverXenosLog bundles left: /'" | tee -a "$out/steps.txt"
  tool "$top/coordination/xbox/next-boot.sh" 2>&1 | tail -3 | tee -a "$out/steps.txt"
  if [ $DRY = 1 ]; then echo "DRY xbox-health.sh"; else "$here/tools/host/xbox-health.sh" "$out/health-after.txt" 2>&1 | tail -3 | tee -a "$out/steps.txt"; fi
  xbox "rm -rf /tmp/sw"
}
if [ $phase = remove ]; then back; log "done: $out"; exit 0; fi

log "1) the console, the boot, nothing of level 2 installed"
if [ -n "${MRG_OWNER:-}" ]; then log "attended: the owner's word: $MRG_OWNER"
else
  idle=$(xbox 'ss=$(ps -axco command | grep -c "^ScreenSaverEngine$"); i=$(ioreg -c IOHIDSystem | awk "/HIDIdleTime/ {print int(\$NF/1000000000); exit}"); echo "$ss $i"'); echo "screen saver, idle s: $idle" | tee -a "$out/steps.txt"
  if [ $DRY = 0 ]; then set -- $idle; [ "${1:-0}" -ge 1 ] || [ "${2:-0}" -ge 600 ] || { log "the console is in use: nothing done"; exit 1; }; fi
fi
xbox 'ioreg -p IODeviceTree -w0 -n chosen | grep -o "BootXCacheHits\" = <[0-9a-f]*>" | tr -d "\\\"" | sed "s/^/boot: /"; echo "processors $(sysctl -n hw.availcpu)"; kextstat | grep -E "XenosGPU |XenosAccel " | awk "{print \$6, \$7}"; ls -d /System/Library/Extensions/GLDriverXenosLog.bundle /Library/OSX360/XenosGLD.conf /Library/OSX360/GPU-OFF 2>/dev/null | sed "s/^/present: /"; [ "$(md5 -q ~/window-bench)" = '$BENCHMD5' ] && echo "window-bench '$BENCHMD5'"' | tee "$out/state-before.txt"
if [ $DRY = 0 ]; then
  grep -q 'XenosGPU' "$out/state-before.txt" && grep -q 'XenosAccel' "$out/state-before.txt" || { log "XenosGPU or XenosAccel not loaded: nothing done"; exit 1; }
  grep -q '^present: ' "$out/state-before.txt" && { log "a piece of level 2 or GPU-OFF is there: nothing done"; exit 1; }
  grep -q "^window-bench $BENCHMD5" "$out/state-before.txt" || { log "~/window-bench is not $BENCHMD5: nothing done"; exit 1; }
fi
log "2) helpers: saver-wake, desk-drive and the scenes in /tmp/scenes-mrg"
xbox "mkdir -p /tmp/sw /tmp/scenes-mrg"
copy $WAKE /tmp/sw/saver-wake $WAKEMD5 || { log "saver-wake copy failed: stopped"; exit 1; }
copy $DRIVE /tmp/scenes-mrg/desk-drive $DRIVEMD5 || { log "desk-drive copy failed: stopped"; xbox "rm -rf /tmp/sw /tmp/scenes-mrg"; exit 1; }
for f in "$here"/tools/gpu/scenes/[0-9][0-9]-*.txt; do
  if [ $DRY = 1 ]; then echo "DRY scene script $(basename "$f")"; else timeout 30 ssh $S xbox "cat > /tmp/scenes-mrg/$(basename "$f")" < "$f" || { log "scene copy failed: stopped"; xbox "rm -rf /tmp/sw /tmp/scenes-mrg"; exit 1; }; fi
done
echo "desk-drive $DRIVEMD5, scenes $(cat "$here"/tools/gpu/scenes/[0-9][0-9]-*.txt | md5sum | cut -c1-32), 3 runs each, window-bench $BENCHMD5, GLD $GLDMD5" | tee -a "$out/steps.txt"
log "3) l2-install.sh install (the tip's GLD $GLDMD5, queue 51's line), GUI restart onto level 2"
tool "$here/tools/host/l2-install.sh" install "$GLD" "$GLDMD5" "$PLUG" "$PLUGMD5" "$LINE" 2>&1 | tee -a "$out/install.txt" | tail -3
if [ $DRY = 0 ]; then tail -3 "$out/install.txt" | grep -q -i 'fail\|refus' && { log "the install failed: the way back"; back; exit 1; }; fi
XBOX_GUI_WAKE=/tmp/sw/saver-wake tool "$here/tools/host/xbox-gui.sh" restart 2>&1 | tee -a "$out/gui-on.txt" | tail -2
server=PID
# row 231's first try (19:20 on 12-27): the path match found a second process (1215) besides WindowServer 1042; the
# name match of the per-scene check (below) is the one that is right: every candidate is logged, the first is taken
[ $DRY = 1 ] || { xbox 'ps -axco pid,command | awk "\$2 == \"WindowServer\" {print \$1}"' | tr '\n' ' ' | sed 's/^/WindowServer candidates: /' | tee -a "$out/steps.txt"; echo | tee -a "$out/steps.txt"
  server=$(xbox 'ps -axco pid,command | awk "\$2 == \"WindowServer\" {print \$1}" | head -1'); }
dlog=/var/tmp/xenos-display.$server.log; echo "display log $dlog" | tee -a "$out/steps.txt"
if [ $DRY = 0 ]; then
  xbox "for i in \$(jot 30); do grep -m1 'display: reuse (decision 21)' $dlog && grep -m1 'display: texlog' $dlog && exit 0; sleep 1; done; exit 1" | tee -a "$out/steps.txt" ||
    { log "the GLD did not take the line in 30 s: the way back"; back; exit 1; }
fi
scene_run() {   # as ws-g3.sh's: "NAME RUN SECONDS WS_CPU_SECONDS WINDOWS_BEFORE WINDOWS_AFTER EXIT LOG_BYTES_BEFORE LOG_BYTES_AFTER"
  local name=$1 run=$2 play
  if [ "$name" = window-bench ]; then play="./window-bench moves > /tmp/scenes-mrg/window-bench.$run.txt 2>&1"
  else play="/tmp/scenes-mrg/desk-drive < /tmp/scenes-mrg/$name.txt > /tmp/scenes-mrg/$name.$run.log 2>&1"; fi
  if [ $DRY = 1 ]; then echo "DRY scene $name run $run: $play"; return 0; fi
  timeout 300 ssh $S xbox "cd; log=$dlog
    if ps -axco command | grep -qx ScreenSaverEngine; then /tmp/sw/saver-wake; sleep 2; fi
    cpu() { ps -axwwo time,command | awk '\$2 ~ /WindowServer\$/ {print \$1}' | tail -1 | awk -F: '{ if (NF == 3) print \$1 * 3600 + \$2 * 60 + \$3; else print \$1 * 60 + \$2 }'; }
    windows() { osascript -e 'tell application \"Finder\" to count Finder windows'; }
    b0=\$(stat -f %z \$log); w0=\$(windows); c0=\$(cpu); t0=\$(perl -MTime::HiRes=time -e 'printf \"%.2f\", time')
    $play; status=\$?
    t1=\$(perl -MTime::HiRes=time -e 'printf \"%.2f\", time'); c1=\$(cpu); w1=\$(windows); b1=\$(stat -f %z \$log)
    echo \"$name $run \$(echo \"\$t1 - \$t0\" | bc) \$(echo \"\$c1 - \$c0\" | bc) \$w0 \$w1 \$status \$b0 \$b1\"" < /dev/null
}
log "4) the scenes, 3 runs each, then window-bench moves"
table=$out/scenes.txt; [ $DRY = 1 ] && table=/dev/null
echo "name run seconds ws_cpu_seconds finder_windows_before after exit log_bytes_before after" > "$table"
failed=0
for f in "$here"/tools/gpu/scenes/[0-9][0-9]-*.txt; do
  name=$(basename "$f" .txt); number=$((10#${name%%-*}))
  [ $number = 1 ] || xbox "sudo touch $DC && sudo chown windowserver:windowserver $DC"
  if grep -qx '# warm-up' "$f"; then line=$(scene_run "$name" 0) || true; echo "$line (warm-up, not counted)" | tee -a "$out/scenes-warm-up.txt"; fi
  for run in 1 2 3; do
    line=$(scene_run "$name" $run) || line="$name $run ssh-failed"
    echo "$line" | tee -a "$table"; set -- $line
    if [ $DRY = 0 ] && { [ "${7:-1}" != 0 ] || [ "${5:-x}" != "${6:-y}" ]; }; then failed=$((failed + 1)); fi
  done
  if [ $DRY = 0 ]; then ws=$(xbox 'ps -axco pid,command | awk "\$2 == \"WindowServer\" {print \$1}"'); [ "$ws" = "$server" ] || { log "WindowServer is $ws, not $server: the way back"; back; exit 1; }; fi
done
line=$(scene_run window-bench 1) || line="window-bench 1 ssh-failed"; echo "$line" | tee -a "$table"
[ $DRY = 1 ] || xbox "cat /tmp/scenes-mrg/window-bench.1.txt" > "$out/window-bench.txt"
[ $DRY = 1 ] || xbox "cd /tmp/scenes-mrg && tar cf - *.log" > "$out/scene-drive-logs.tar"
echo "RESULT scenes: $failed runs failed (desk-drive not 0, or Finder windows left open)" | tee -a "$out/steps.txt"
log "5) the display log copied"
[ $DRY = 1 ] || xbox "sudo cat $dlog" > "$out/xenos-display.$server.log"
xbox "grep -c '^display: given up' $dlog | sed 's/^/given up lines: /'; grep '^display: direct check' $dlog | tail -12" | tee -a "$out/steps.txt"
back
log "6) the splits"
if [ $DRY = 0 ]; then
  { python3 -I "$here/tools/gpu/scene-split.py" "$out"; python3 -I "$here/tools/gpu/stage-split.py" "$out"; python3 -I "$here/tools/gpu/cap-split.py" "$out"/xenos-display.*.log; } > "$out/scene-split.txt" 2>&1
  grep -E '^RESULT (all|fully|window-bench)' "$out/scene-split.txt"
fi
log "done: $out"
