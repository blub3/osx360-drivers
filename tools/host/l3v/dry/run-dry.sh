#!/bin/bash
# run-dry.sh OUTDIR (platform, 2026-12-27): the dry run of l3v-check.sh behind the fakes of this folder. OUTDIR must be
# outside the repository (the cases hold a 27 MB sparse kmem file each). Each case says what it plants and which
# criteria must fail; a case passes when the script's RESULT lines name exactly those, and its exit code is right.
set -u; export LC_ALL=C
D=$(cd "$(dirname "$0")" && pwd); L3V=$(cd "$D/.." && pwd); O=${1:?usage: run-dry.sh OUTDIR}
case $(cd "$O" 2>/dev/null && pwd || echo "$O") in "$(cd "$L3V/../../.." && pwd)"*) echo "OUTDIR inside the repository"; exit 2;; esac
mkdir -p "$O"; P=$O/summary.txt; : > "$P"; bad=0
export SSH=$D/bin/ssh SCP=$D/bin/scp DESK=$D/desk.sh HEALTH=$D/health.sh
mk() { python3 -I "$D/make-case.py" "$@"; }
# run NAME WANT_EXIT WANT_FAILED CMD...: the failed tags of the last RESULT line must equal WANT_FAILED ('-' for none)
run() {
  local n=$1 we=$2 wf=$3; shift 3
  "$@" > "$C/out-$n.txt" 2>&1; local e=$?
  local got; got=$(grep '^.*RESULT' "$C/out-$n.txt" | tail -1 | sed -n 's/.*failed: //p' | tr -d ')' | tr -d ' ')
  [ -z "$got" ] && got=-
  if [ "$e" = "$we" ] && [ "$got" = "$wf" ]; then r=ok; else r=WRONG; bad=$((bad+1)); fi
  printf '%-6s %-22s exit %s (want %s), failed %s (want %s)\n' "$r" "$cname/$n" "$e" "$we" "$got" "$wf" | tee -a "$P"
}
newcase() { cname=$1; C=$O/$1; rm -rf "$C"; mkdir -p "$C"; export DRYCASE=$C; mk "$C" "${@:2}"; }
# 1. no claim: refused before any contact
newcase noclaim; DRY_CLAIM=0 run v1 3 - "$L3V/l3v-check.sh" v1 "$C/run"
[ ! -s "$C/ssh.log" ] && echo "ok     noclaim: no ssh or scp call" | tee -a "$P" || { echo "WRONG  noclaim: calls made" | tee -a "$P"; bad=$((bad+1)); }
export DRY_CLAIM=1
# 2. the passing sitting: V1, then V3 after V2 (claimed), then V3 after the desktop
newcase pass; run v1 0 - "$L3V/l3v-check.sh" v1 "$C/run"
mk "$C" step v2; run v3-v2 0 - "$L3V/l3v-check.sh" v3 "$C/run" v2 claimed
mk "$C" step desktop; run v3-desktop 0 - "$L3V/l3v-check.sh" v3 "$C/run" desktop
run v3-again 2 - "$L3V/l3v-check.sh" v3 "$C/run" desktop          # a label twice: refused
run v1-again 2 - "$L3V/l3v-check.sh" v1 "$C/run"                  # V1 twice into one OUTDIR: refused
# 2b. the same with kern.boottime as a bare number
newcase pass-btnum btnum; run v1 0 - "$L3V/l3v-check.sh" v1 "$C/run"
mk "$C" step v2; run v3-v2 0 - "$L3V/l3v-check.sh" v3 "$C/run" v2 claimed
# 3. V1 faults, one planted each
for f in nofeat2:V1d ncpus2:V1d kernel:V1d fourth:V1d wronghook:V1b notinst:V1a vec0:V1c keys:V1e gui:V1f panic:V1f lockbusy:V1g; do
  newcase "v1-${f%%:*}" "${f%%:*}"; run v1 1 "${f#*:}" "$L3V/l3v-check.sh" v1 "$C/run"; done
newcase v1-health; DRY_HEALTH=fail run v1 1 - "$L3V/l3v-check.sh" v1 "$C/run"
grep -q 'FAIL V1h' "$C/run/check.txt" && echo "ok     v1-health: V1h FAIL in check.txt" | tee -a "$P" || { echo "WRONG  v1-health" | tee -a "$P"; bad=$((bad+1)); }
# 4. V3 faults after a passing V1
for f in noclaim:V3c norise:V3b badinstr:V3d boot:V3.0 lockbusy:V3a mismatch:V3a gui:V3e illegal:V3f; do
  newcase "v3-${f%%:*}"; run v1 0 - "$L3V/l3v-check.sh" v1 "$C/run"; mk "$C" add "${f%%:*}"; mk "$C" step v2
  w=${f#*:}; [ "${f%%:*}" = norise ] && w=V3b
  run v3 1 "$w" "$L3V/l3v-check.sh" v3 "$C/run" v2 claimed; done
# 5. l3q (XenonPlatform 0.0.5d32 on L3Q.ELF): Q1, then V3 with V3i; Q1's faults; Q1 on l3v and V1 on l3q
newcase q-pass l3q; run q1 0 - "$L3V/l3v-check.sh" q1 "$C/run"
mk "$C" step v2; run v3-v2 0 - "$L3V/l3v-check.sh" v3 "$C/run" v2 claimed
grep -q 'PASS V3i' "$C/out-v3-v2.txt" && grep -q 'REC forms emulated since the base: vmsumshs +250000' "$C/out-v3-v2.txt" \
  && echo "ok     q-pass: V3i judged, the forms recorded" | tee -a "$P" || { echo "WRONG  q-pass: V3i or the forms" | tee -a "$P"; bad=$((bad+1)); }
for f in qhide:Q1c,Q1i qunit:Q1i qopt:Q1j qcomm:Q1j qgest:Q1j qkeys:Q1e qoid:Q1c,Q1i vec0:- nofeat2:Q1d lockbusy:Q1g; do
  newcase "q1-${f%%:*}" l3q "${f%%:*}"; w=${f#*:}; [ "$w" = - ] && e=0 || e=1; run q1 $e "$w" "$L3V/l3v-check.sh" q1 "$C/run"; done
newcase q1-onl3v; run q1 1 Q1c,Q1e,Q1i,Q1j "$L3V/l3v-check.sh" q1 "$C/run"
newcase v1-onl3q l3q; run v1 1 V1c "$L3V/l3v-check.sh" v1 "$C/run"
newcase v3-qstage l3q; run q1 0 - "$L3V/l3v-check.sh" q1 "$C/run"; mk "$C" add qstage; mk "$C" step v2
run v3 1 V3i "$L3V/l3v-check.sh" v3 "$C/run" v2 claimed
echo "hosts: $(cat "$O"/*/ssh.log 2>/dev/null | awk '{for(i=2;i<=NF;i++) if($i ~ /^(xbox|g5)(:|$)/) {sub(/:.*/,"",$i); print $i}}' | sort | uniq -c | tr -s ' ' | tr '\n' ' ')" | tee -a "$P"
echo "DRY RUN $([ $bad = 0 ] && echo PASS || echo "FAIL: $bad wrong")" | tee -a "$P"; [ $bad = 0 ]
