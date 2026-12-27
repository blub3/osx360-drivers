#!/bin/bash
# l3v-check.sh (platform, 2026-12-27): V1 and V3 of queue row 224 (S1, l3v's first start) on the running Xbox,
# under platform's claim. Reads only: the probe (l3v-probe.pl, run as root) reads sysctl, the registry, the logs,
# the crash reports and four words of the kernel through /dev/kmem; nothing is loaded, nothing on the stick.
#   l3v-check.sh v1 OUTDIR               V1 on the fresh l3v boot, then HEALTH; keeps the probe as V3's base
#   l3v-check.sh v3 OUTDIR LABEL [claimed]  V3 from V1's probe to now (claimed: after avmig, ColdClaimed must rise)
#   l3v-check.sh q1 OUTDIR               Q1 on the fresh l3q boot (the l3q row), then HEALTH; keeps the probe as V3's base.
#       Q1 is V1 with Q1c hw.vectorunit 0 (hidden by XenonPlatform 0.0.5d32), Q1e the four AltiVec keys Yes, and
#       Q1i the hidden answer (the OID's handler was sysctl_hw_generic's 0x0027aa88; pfAltivec in SPRG2; the stage
#       ticks on), Q1j what a program can ask equal to l3t's (hw.optional.altivec absent; the commpage word
#       0x00030812 without kHasAltivec, its AltiVec byte 0x00; Gestalt ppcf 0x00000141). On l3q, V3 adds V3i: the
#       hook's six parts add up to HookTicks within 0.1 %.
# Criteria (written before the run; the judge is l3v-judge.py, which names each one):
#   V1a this boot's kernel lines (dmesg, system.log): at most 1 "hook installed" in each, 0 "not installed", 0
#       "cold path off"; the line may be lost with the buffer's start (CLAUDE.md rule 12), then V1b decides
#   V1b registry: Enabled, Installed, ColdEnabled 1; HookAddress 0x003639cc; HookWord = HookFunction, not 0;
#       ActPerProc 0x200, ActCurctx 0x1B0; PerProcTable 0x00365000
#   V1c hw.vectorunit 1; hw.ncpu 3, hw.availcpu 3
#   V1d /dev/kmem (kernel MD5 def99c6e..., lowGlo 'Hagfish '): real_ncpus 3; per_proc 0 to 2 with cpu_number 0 to 2
#       and pfAltivec and pfValid in pf.Available; no fourth entry (K2 (a) and (b) shown)
#   V1e both AltiVec keys Yes; the SMP keys a3p's    V1f the GUI runs, no panic.log    V1g the counters start at 0
#   V1h HEALTH PASS (xbox-health.sh --no-gpu-suite: the GPU suite is gpu's test), and the boot kind (desk.sh state) recorded
#   V3a the 11 refusal and mismatch counters 0   V3b EmulatedUser rose   V3c (claimed) ColdClaimed rose
#   V3d no new EXC_BAD_INSTRUCTION in a crash report   V3e the GUI runs, no panic.log
#   V3f 0 "Illegal instruction" lines in this boot's system.log and dmesg
# Exit: 0 PASS, 1 FAIL, 2 a step could not run, 3 refused (platform does not hold the desk).
# Dry run: DESK, HEALTH, SSH and SCP may name stubs (l3v/dry/run-dry.sh does it); never against the Xbox
# without the claim.
set -u; export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
mode=${1:-}; out=${2:-}
case "$mode" in v1|q1) [ -n "$out" ] || mode=;; v3) [ -n "$out" ] && [ -n "${3:-}" ] || mode=;; *) mode=;; esac
[ -n "$mode" ] || { echo "usage: l3v-check.sh v1|q1 OUTDIR | l3v-check.sh v3 OUTDIR LABEL [claimed]"; exit 2; }
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
HEALTH=${HEALTH:-$here/../../../../drivers-lead/tools/host/xbox-health.sh}
SSH=${SSH:-ssh}; SCP=${SCP:-scp}; S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
R=osx360-platform/l3v-run
mkdir -p "$out"; L=$out/check.txt
say() { echo "$(date '+%F %T') $*" | tee -a "$L"; }
bash "$DESK" check platform > /dev/null 2>&1 || { echo "REFUSED: platform does not hold the desk"; exit 3; }
pm=$(md5sum < "$here/l3v-probe.pl" | cut -c1-32)
probe() {   # probe LABEL: copies the probe if it is not there by MD5, runs it, keeps OUTDIR/probe-LABEL.txt
  local f=$out/probe-$1.txt
  if [ "$(timeout 30 $SSH $S -n xbox "md5 -q $R/l3v-probe.pl 2>/dev/null")" != "$pm" ]; then
    timeout 30 $SSH $S -n xbox "mkdir -p $R" && timeout 60 $SCP -q -O $S "$here/l3v-probe.pl" "xbox:$R/" \
      || { say "STEP FAIL: the probe was not copied"; return 2; }
    [ "$(timeout 30 $SSH $S -n xbox "md5 -q $R/l3v-probe.pl")" = "$pm" ] || { say "STEP FAIL: the probe's MD5 on the Xbox"; return 2; }
  fi
  timeout 90 $SSH $S -n xbox "cd $R && sudo perl l3v-probe.pl" > "$f" 2>&1
  grep -q '^END$' "$f" || { say "STEP FAIL: the probe did not finish ($(tail -1 "$f" | cut -c1-120))"; return 2; }
  say "probe $1: $(wc -l < "$f") lines, $f"
}
if [ "$mode" = v1 ] || [ "$mode" = q1 ]; then
  T=$(echo "$mode" | tr vq VQ)
  [ -e "$out/base.txt" ] && { echo "FAIL: $out has a V1 or Q1 already (base.txt); use a new OUTDIR"; exit 2; }
  say "START l3v-check $mode (probe $pm)"
  bash "$DESK" state > "$out/state-v1.txt" 2>&1; say "boot kind: $(grep -i -m1 -e cache -e kind "$out/state-v1.txt" | cut -c1-160)"
  probe v1 || exit 2
  python3 -I "$here/l3v-judge.py" "$mode" "$out/probe-v1.txt" | tee -a "$L"; r=${PIPESTATUS[0]}
  cp "$out/probe-v1.txt" "$out/base.txt"
  "$HEALTH" --no-gpu-suite "$out/health-v1.txt" > /dev/null 2>&1; h=$(grep '^HEALTH' "$out/health-v1.txt" | tail -1)
  [ "$h" = "HEALTH PASS" ] && say "PASS ${T}h $h" || { say "FAIL ${T}h ${h:-no HEALTH line}"; r=1; }
  say "END l3v-check $mode: $([ "$r" = 0 ] && echo PASS || echo FAIL)"; exit "$r"
fi
lab=$3; cl=${4:-}
case "$cl" in ''|claimed) ;; *) echo "FAIL: the fourth word is 'claimed' or nothing, not '$cl'"; exit 2;; esac
[ -f "$out/base.txt" ] || { echo "FAIL: no V1 in $out (base.txt)"; exit 2; }
case "$lab" in *[!A-Za-z0-9_-]*|v1) echo "FAIL: label '$lab' (letters, digits, _ and - only; not v1)"; exit 2;; esac
[ -e "$out/probe-$lab.txt" ] && { echo "FAIL: $out has a probe $lab already"; exit 2; }
say "START l3v-check v3 $lab ${cl:+(claimed)}"
probe "$lab" || exit 2
python3 -I "$here/l3v-judge.py" v3 "$out/base.txt" "$out/probe-$lab.txt" ${cl:+--claimed} | tee -a "$L"; r=${PIPESTATUS[0]}
say "END l3v-check v3 $lab: $([ "$r" = 0 ] && echo PASS || echo FAIL)"; exit "$r"
