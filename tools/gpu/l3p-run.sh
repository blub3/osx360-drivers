#!/bin/bash
# l3p-run.sh: queue 103 without the owner (2026-12-14; the owner's words of 07:30:30, noted at the desk: "I won't be at home
# later. When the level 2 on three processors can be done without me, please do."). Level 2 r19 on the l3p start (three
# processors, PIR 0, 2, 4), played by program, watched by program:
#   1. the start check: gpu's claim, 3 processors, XenosGPU and XenosAccel loaded;
#   2. q83-run.sh eye e with ONE_CPU_OK=1 (cleared for this run only): r19 installed, GUI restart (a desk note, nobody to
#      announce to), the direct check at the start;
#   3. in place of the owner's 10 minutes: A-02's desktop scenes 02 to 09 (tools/gpu/scenes: menus, moves, resizes,
#      overlaps, the Dock, the genie, Exposé, Dashboard) played by desk-drive (G5 build 2afbc8c3) in passes until
#      L3P_DRIVE_MIN minutes (10) have passed;
#   4. the loop: genie.sh 45, L3P_BATCHES times (16: 720 cycles, about 65 minutes); the direct check requested before
#      batch 1, 5, 9 and 13 (the file /var/tmp/xenos-direct-check: the GLD checks the next update it draws) and once at
#      the end;
#   5. after every pass and batch the watch: WindowServer's pid unchanged, no give-up line, no direct check over 2, no
#      failure line from XenosGPU in system.log (GPU hang, lost, flip off by a failure);
#   6. the end (also on a failure): eyestop e, remove, GUI restart onto software, HEALTH, next-boot.sh. The desk stays
#      claimed: gpu reads the result and releases. No shutdown, no restart, nothing on the stick.
# A hang (the Xbox does not answer SSH for 30 s): nothing more is done to the Xbox or the stick; the desk note
# "l3p run HANG <time>"; exit 3; it waits for the owner's photo.
# Exit 0 all criteria met, 1 a criterion failed (the end steps done), 2 not started, 3 hang.
#   l3p-run.sh [--dry]      --dry prints every step and touches neither the Xbox nor the G5
# For the host test the tools can be replaced: L3P_DESK, L3P_Q83, L3P_GENIE, L3P_GUI, L3P_HEALTH, L3P_NEXT.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
top=$(cd "$(dirname "$0")/../../.." && pwd); here=$top/osx360-drivers
work=$top/gpu-work/${L3P_WORK:-l3p/r19}
DESK=${L3P_DESK:-$top/coordination/xbox/desk.sh}
Q83=${L3P_Q83:-$here/tools/gpu/q83-run.sh}
GENIE=${L3P_GENIE:-$here/tools/gpu/genie.sh}
GUI=${L3P_GUI:-$here/tools/host/xbox-gui.sh}
HEALTH=${L3P_HEALTH:-$here/tools/host/xbox-health.sh}
NEXT=${L3P_NEXT:-$top/coordination/xbox/next-boot.sh}
DRIVE=osx360-build/tools-out/b17gld/desk-drive; DRIVE_MD5=2afbc8c321fa5c5e6aa1a86a63e549d7
DRIVE_MIN=${L3P_DRIVE_MIN:-10}; BATCHES=${L3P_BATCHES:-16}; CYCLES=${L3P_CYCLES:-45}
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
R=/tmp/l3p

if [ $DRY = 1 ]; then work=$(mktemp -d); fi
mkdir -p "$work" || exit 2
out=$work/run.txt
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-200 >&2; else timeout "${T:-60}" ssh $S -n xbox "$1"; fi; }
say() { echo "$(date '+%H:%M:%S') $*" | tee -a "$out"; }
note() { say "$*"; [ $DRY = 1 ] || "$DESK" note gpu "$(date '+%H:%M:%S'): l3p run (queue 103): $*" > /dev/null; }
alive() { [ $DRY = 1 ] && return 0; for i in 1 2 3; do T=15 xbox true > /dev/null 2>&1 && return 0; sleep 10; done; return 1; }
hang() {
  local t; t=$(date '+%H:%M:%S')
  say "HANG at $t ($1)"
  [ $DRY = 1 ] || "$DESK" note gpu "l3p run HANG $t: $1; nothing is done to the Xbox or the stick; it waits for the owner's photo" > /dev/null
  exit 3
}
FAILED=""
fail() { FAILED="$FAILED; $1"; say "FAIL: $1"; }

# 1. the start check
say "l3p-run.sh, work $work"
if [ $DRY = 0 ]; then
  "$DESK" status | grep -q '^ *thread=gpu$' || { echo "l3p-run: the desk is not held by gpu; nothing done"; exit 2; }
fi
state=$(xbox 'echo $(sysctl -n hw.availcpu) $(kextstat | grep -c "XenosGPU ") $(kextstat | grep -c "XenosAccel ")') || { echo "l3p-run: no answer from the Xbox"; exit 2; }
[ $DRY = 1 ] && state="3 1 1"
[ "$state" = "3 1 1" ] || { say "not started: processors, XenosGPU, XenosAccel = $state (3 1 1 wanted)"; exit 2; }
say "start check: 3 processors, XenosGPU and XenosAccel loaded"
sysbase=$(xbox 'wc -l < /var/log/system.log' | tr -dc 0-9); [ -n "$sysbase" ] || sysbase=0

# staging before anything changes on the Xbox (b7de7d9 copied through ssh -n: nothing arrived; a level-2 start was spent)
xboxin() { timeout "${T:-60}" ssh $S xbox "$1"; }     # with standard input
if [ $DRY = 1 ]; then echo "DRY copy g5:$DRIVE ($DRIVE_MD5) and tools/gpu/scenes/0[2-9]-*.txt to xbox:$R" >&2; else
  (set -o pipefail; timeout 60 ssh $S g5 "cat $DRIVE" | xboxin "rm -rf $R && mkdir -p $R && cat > $R/desk-drive && chmod 700 $R/desk-drive && [ \$(md5 -q $R/desk-drive) = $DRIVE_MD5 ]") || { say "not started: copy or checksum of desk-drive"; exit 2; }
  for f in "$here"/tools/gpu/scenes/0[2-9]-*.txt; do
    xboxin "cat > $R/$(basename "$f") && [ \$(md5 -q $R/$(basename "$f")) = $(md5sum < "$f" | cut -c1-32) ]" < "$f" || { say "not started: copy of $(basename "$f")"; exit 2; }
  done
fi
say "staged: desk-drive and scenes 02 to 09 in $R, checksums equal"

# 2. level 2 r19 with the direct check
note "GUI restart onto level 2 r19 now (q83-run.sh eye e, ONE_CPU_OK=1 for this run; nobody at the console)"
D=; [ $DRY = 1 ] && D=--dry
ONE_CPU_OK=1 Q83_WORK=${L3P_WORK:-l3p/r19} "$Q83" $D eye e 2>&1 | tee "$work/eye.txt" | grep -v '^settings' | tail -12
if [ $DRY = 1 ]; then log=/var/tmp/xenos-display.PID.log; ws=PID; else
  grep -q '^direct check: PASS' "$work/eye.txt" || { say "not started: the direct check at the start did not pass (eye.txt)"; FAILED="; the start"; }
  log=$(sed -n 's/^display log \(\/var\/tmp\/xenos-display\.[0-9.]*log\)$/\1/p' "$work/eye.txt" | tail -1)
  ws=$(echo "$log" | sed -n 's/.*xenos-display\.\([0-9]*\)\..*/\1/p')
  [ -n "$ws" ] || { say "not started: no display log named in eye.txt"; FAILED="; the start"; }
fi
say "display log $log, WindowServer $ws"

# the watch: WindowServer, give-ups, direct checks, XenosGPU's failure lines. Sets FAILED; a silent Xbox is a hang.
checks=0
watch() {
  local r; [ $DRY = 1 ] && { echo "DRY watch after $1" >&2; return 0; }
  r=$(xbox "sudo kill -0 $ws 2>/dev/null && echo 1 || echo 0; grep -ci 'give up\|gave up' $log; grep -c 'direct check: [0-9]* pixels differ\|direct check (stale' $log; w=\$(grep 'pixels differ' $log | sed -n 's/.* pixels differ, \([0-9]*\) by more than 2.*/\1/p' | sort -n | tail -1); echo \${w:-0}; sudo tail -n +$((sysbase + 1)) /var/log/system.log | grep 'kernel\[0\]' | grep 'XenosGPU' | grep -ci 'hang\|lost\|did not take\|no flip for\|failed)'; exit 0" 2>/dev/null) || { alive || hang "no answer after $1"; fail "the watch after $1 got no answer once (the Xbox answers again)"; return 0; }
  r=$(echo "$r" | tr '\n' ' ')
  local what="$1"; set -- $r
  local wsn=${1:-0} give=${2:-0} nchk=${3:-0} worst=${4:-0} gpuf=${5:-0}
  say "watch after $what: WindowServer $wsn, give-ups $give, direct checks $nchk (worst over 2: $worst), XenosGPU failure lines $gpuf"
  checks=$nchk
  [ "$wsn" = 1 ] || fail "WindowServer $ws is gone after $what"
  [ "$give" = 0 ] || fail "$give give-up lines after $what"
  [ "$worst" = 0 ] || fail "a direct check with $worst pixels over 2 after $what"
  [ "$gpuf" = 0 ] || fail "$gpuf XenosGPU failure lines in system.log after $what"
}
request_check() { xbox "sudo touch /var/tmp/xenos-direct-check && sudo chown windowserver:windowserver /var/tmp/xenos-direct-check" || { alive || hang "no answer at a check request"; }; say "direct check requested"; }

if [ -z "$FAILED" ]; then
  watch "the start"
  # 3. the desktop by program in place of the owner's 10 minutes
  end=$(( $(date +%s) + DRIVE_MIN * 60 )); pass=0
  while [ -z "$FAILED" ] && [ $(date +%s) -lt $end ]; do
    pass=$((pass + 1))
    for n in 02-menu 03-move 04-resize 05-overlap 06-dock 07-genie 08-expose 09-dashboard; do
      if [ $DRY = 1 ]; then echo "DRY xbox: cd $R && ./desk-drive < $n.txt" >&2; else
        T=180 xbox "cd $R && ./desk-drive < $n.txt > $n.$pass.log 2>&1" || { alive || hang "no answer in scene $n, pass $pass"; say "scene $n pass $pass: desk-drive not 0"; }
      fi
    done
    watch "scene pass $pass"
    [ $DRY = 1 ] && break
  done
  say "desktop by program: $pass passes of scenes 02 to 09"
fi

# 4. the loop
b=0; ends=0
while [ -z "$FAILED" ] && [ $b -lt $BATCHES ]; do
  b=$((b + 1))
  case $b in 1|5|9|13) request_check;; esac
  g=$("$GENIE" $D $CYCLES 2>&1); echo "$g" > "$work/genie-$b.txt"
  if [ $DRY = 1 ] || echo "$g" | grep -q ' end$'; then ends=$((ends + 1)); else
    alive || hang "no answer in genie batch $b"
    say "genie batch $b did not end: $(echo "$g" | tail -1)"
  fi
  watch "genie batch $b"
done
say "loop: $b batches of $CYCLES cycles, $ends ended"
if [ -z "$FAILED" ]; then
  before=$checks; request_check; "$GENIE" $D 2 > "$work/genie-last.txt" 2>&1; [ $DRY = 1 ] || sleep 5; watch "the last check"
  [ $DRY = 1 ] || [ "$checks" -gt "$before" ] || fail "the last direct check made no line"
  [ $b = $BATCHES ] && [ $ends = $BATCHES ] || fail "only $ends of $BATCHES genie batches ended"
fi

# 6. the end
alive || hang "no answer before the end steps"
note "the end steps: eyestop, remove, GUI restart onto software (nobody at the console)"
Q83_WORK=${L3P_WORK:-l3p/r19} "$Q83" $D eyestop e 2>&1 | tail -3 | tee -a "$out"
"$Q83" $D remove 2>&1 | tail -3 | tee -a "$out"
if [ $DRY = 1 ]; then echo "DRY $GUI restart; $HEALTH --no-gpu-suite $work/health-end.txt; $NEXT" >&2; else
  "$GUI" restart 2>&1 | tail -2 | tee -a "$out"
  alive || hang "no answer after the GUI restart onto software"
  "$HEALTH" --no-gpu-suite "$work/health-end.txt" 2>&1 | tail -1 | tee -a "$out"
  "$NEXT" 2>&1 | tail -1 | tee -a "$out"
fi
if [ -n "$FAILED" ]; then note "ended: FAIL${FAILED}"; exit 1; fi
note "ended: all criteria met; the desk stays claimed until gpu releases"
exit 0
