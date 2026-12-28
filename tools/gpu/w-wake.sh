#!/bin/bash
# w-wake.sh (2026-12-14, queue row W): saver-wake (tools/gpu/saver-wake.c) and xbox-gui.sh's screen-saver guard on the Xbox.
# The saver is started as a person's hot corner does it, by `open` on ScreenSaverEngine.app in the console session.
#   1) the guard: saver on, `xbox-gui.sh restart` without XBOX_GUI_WAKE must refuse and leave the GUI's pids as they were
#   2) saver-wake alone: ScreenSaverEngine gone within 10 s; a second call reports the same pointer position
#   3) saver on, `XBOX_GUI_WAKE=/tmp/sw/saver-wake xbox-gui.sh restart`: "screen saver ended by WAKE", "desktop after N s"
#   4) health with vm_stat; /tmp/sw removed
# A step with no answer: the run stops (desk note HANG by hand, nothing more sent).
#   w-wake.sh [--dry]    results in gpu-work/${W_OUT:-w-wake}
set -u
DRY=0; [ "${1:-}" = --dry ] && DRY=1
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers; out=$top/gpu-work/${W_OUT:-w-wake}
WAKE_BIN=osx360-build/gpu/wake/saver-wake; WAKE_MD5=310a660e6e441394530be4fbfd6ec07c
ENGINE_APP=/System/Library/Frameworks/ScreenSaver.framework/Versions/A/Resources/ScreenSaverEngine.app
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "w-wake: the desk is not held by gpu; nothing done"; exit 1; }
mkdir -p "$out"
say() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/steps.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-200; else timeout 60 ssh $S -n xbox "$1"; fi; }
stop() { say "STOPPED: $*"; exit 1; }
saver() { xbox 'ps -axco command | grep -c "^ScreenSaverEngine$"'; }
gui() { if [ $DRY = 1 ]; then echo "DRY XBOX_GUI_WAKE='${XBOX_GUI_WAKE:-}' xbox-gui.sh $1"; else "$here/tools/host/xbox-gui.sh" "$1" 2>&1; fi; }
# start the saver and wait until it runs (15 s at most); prints the count
saver_on() { xbox "open $ENGINE_APP; i=0; while [ \$i -lt 15 ] && ! ps -axco command | grep -qx ScreenSaverEngine; do sleep 1; i=\$((i+1)); done; ps -axco command | grep -c '^ScreenSaverEngine$'"; }
# wait until the saver is gone (10 s at most); prints the count
saver_gone() { xbox "i=0; while [ \$i -lt 20 ] && ps -axco command | grep -qx ScreenSaverEngine; do perl -e 'select(undef,undef,undef,0.5)'; i=\$((i+1)); done; ps -axco command | grep -c '^ScreenSaverEngine$'"; }
vm() { xbox vm_stat | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} END {printf "vm_stat free %s inactive %s wired %s (pages of 4 KiB)\n", f, i, w}' | tr -d .; }

say "0) state: saver $(saver), $(vm), stage /tmp/sw/saver-wake ($WAKE_MD5)"
[ $DRY = 1 ] || [ "$(saver)" = 0 ] || stop "the screen saver already runs"
if [ $DRY = 1 ]; then echo "DRY copy g5:$WAKE_BIN to xbox:/tmp/sw/saver-wake"; else
  (set -o pipefail; timeout 60 ssh $S g5 "cat $WAKE_BIN" | timeout 60 ssh $S xbox "mkdir -p /tmp/sw && cat > /tmp/sw/saver-wake && chmod 755 /tmp/sw/saver-wake && [ \"\$(md5 -q /tmp/sw/saver-wake)\" = $WAKE_MD5 ]") ||
    stop "copy or checksum of saver-wake"
fi

say "1) the guard: saver on, restart without XBOX_GUI_WAKE"
n=$(saver_on); echo "saver running: ${n:-no answer}" | tee -a "$out/steps.txt"; [ $DRY = 1 ] || [ "$n" = 1 ] || stop "the saver did not start"
before=$(gui status); echo "before: $before" | tee -a "$out/steps.txt"
XBOX_GUI_WAKE='' gui restart | tee -a "$out/steps.txt"; echo "restart exit ${PIPESTATUS[0]}" | tee -a "$out/steps.txt"
after=$(gui status); echo "after: $after" | tee -a "$out/steps.txt"
[ "$before" = "$after" ] && echo "pids unchanged" | tee -a "$out/steps.txt" || echo "PIDS CHANGED" | tee -a "$out/steps.txt"

say "2) saver-wake alone"
xbox '/tmp/sw/saver-wake; echo "exit $?"' | tee -a "$out/steps.txt"
echo "saver after 10 s at most: $(saver_gone)" | tee -a "$out/steps.txt"
xbox '/tmp/sw/saver-wake; echo "exit $?"' | tee -a "$out/steps.txt"

say "3) saver on, restart with XBOX_GUI_WAKE"
n=$(saver_on); echo "saver running: ${n:-no answer}" | tee -a "$out/steps.txt"; [ $DRY = 1 ] || [ "$n" = 1 ] || stop "the saver did not start again"
XBOX_GUI_WAKE=/tmp/sw/saver-wake gui restart | tee -a "$out/steps.txt"; echo "restart exit ${PIPESTATUS[0]}" | tee -a "$out/steps.txt"

say "4) health, vm_stat, /tmp/sw removed"
echo "saver: $(saver), $(vm)" | tee -a "$out/steps.txt"
xbox 'rm -rf /tmp/sw; ls -d /tmp/sw 2>/dev/null | wc -l' | sed 's/^/tmp\/sw left: /' | tee -a "$out/steps.txt"
[ $DRY = 1 ] || "$here/tools/host/xbox-health.sh" --no-gpu-suite "$out/health.txt" 2>&1 | tail -1 | tee -a "$out/steps.txt"
say "end"
