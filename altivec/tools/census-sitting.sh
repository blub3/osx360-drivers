#!/bin/bash
# AV-3 census on the Xbox, run from the PC (from altivec/). One load per group
# of out/census/run/loads.txt, so that a stop names its group (the lead,
# 2026-12-06 12:59; criteria in LOG.md, "The census in groups" and "The
# sitting's terms of 2026-12-07").
#
#   tools/census-sitting.sh stage        copy the bundles to the Xbox, check them, Tiger's
#                                        no-load link check (kextload -n only). Needs no claim;
#                                        stops while another thread's claim says quiet=yes
#   tools/census-sitting.sh linkcheck [g12 ...]   the link check again without the copy (default: all)
#   tools/census-sitting.sh pre          on the fresh boot, inside the claim, before G00: P1 to P3
#                                        (one processor, no vector unit, the copies equal to the
#                                        build, no AVCensus), P4 (the link check on this boot) and
#                                        the health check before (T5, T6). Writes sitting/pre.txt
#   tools/census-sitting.sh run G05      one load: logger and sync on the Xbox and a desk note
#                                        first; kextload; dmesg, ioreg into files on the PC; the
#                                        record checked (T1); only then kextunload; system.log;
#                                        C1 to C5 into sitting/G05.result; a desk note. Needs the
#                                        claim and pre's pass on this boot; G01 and later only
#                                        after G00 passed (T2); G12 (phase B) only after G01 to G11
#   tools/census-sitting.sh health       the health check after the last load (C6)
#   tools/census-sitting.sh merge        merge the loads, compare with the G5 twin
#
# Everything on the Xbox is in ~/osx360-altivec/census-r/. Nothing is loaded at
# boot. Output on the PC: out/census/sitting/.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
root=$here
while [ "$root" != / ] && [ ! -x "$root/coordination/xbox/desk.sh" ]; do root=$(dirname "$root"); done
DESK=$root/coordination/xbox/desk.sh
HOLDER=$root/coordination/xbox/HOLDER
HEALTH=$root/osx360-drivers/tools/host/xbox-health.sh
[ -x "$DESK" ] || { echo "census-sitting: desk.sh not found above $here"; exit 2; }
# CENSUS_OUT: the build to use (default out/census; the chain census of step A:
# the altivec/census-chain worktree's out/census-chain/on). CENSUS_RDIR: its
# folder on the Xbox under ~ (default osx360-altivec/census-r, the census of
# 09:21; the chain census: osx360-altivec/chain-r).
OUT=${CENSUS_OUT:-$here/out/census}
SIT=$OUT/sitting
RDIR=${CENSUS_RDIR:-osx360-altivec/census-r}
case "$RDIR" in osx360-altivec/*) ;; *) echo "census-sitting: CENSUS_RDIR must be under osx360-altivec/"; exit 2 ;; esac
ID=fish.goldfish64.osx360.AVCensus
DECODE="python3 -I $here/tools/census-decode.py"
X() { timeout "$1" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 xbox "${@:2}"; }
die() { echo "census-sitting: $*"; exit 1; }

# The 11:33 terms of the link check: not while a claim of another thread says quiet=yes.
gate_look() {
  if [ -f "$HOLDER" ] && grep -qx 'quiet=yes' "$HOLDER" && ! grep -qx 'thread=altivec' "$HOLDER"; then
    echo "census-sitting: stop: $(sed -n 's/^thread=//p' "$HOLDER") holds the Xbox with quiet=yes"
    exit 3
  fi
}

load_line() { awk -v g="$1" '$1 == g' "$OUT/run/loads.txt"; }
# The group number the kext logs: G05 -> 5, G05a -> 501, G05b -> 502, G00 -> 0.
gnum() { local n; n=$(echo "$1" | sed -e 's/^G0*//' -e 's/a$/01/' -e 's/b$/02/'); echo "${n:-0}"; }
boottime() { X 20 "sysctl -n kern.boottime"; }
# The lines from the last logger line of the sitting that contains $1 on.
since_marker() { awk -v m="$1" '{ l[NR] = $0 } index($0, "AVCensus-sitting") && index($0, m) { n = NR } END { if (n) for (i = n; i <= NR; i++) print l[i] }'; }

case "${1:-}" in
stage|linkcheck)
  [ -f "$OUT/run/loads.txt" ] || die "no build: run tools/g5-census.sh first"
  gate_look
  X 20 true || die "the Xbox does not answer"
  cmd=$1
  if [ "$cmd" = stage ]; then
    # Tiger loads a kext only if it belongs to root:wheel; kextload -n -t does
    # not check that (the sitting of 2026-12-07, G00's first attempt).
    (cd "$OUT/run" && tar cf - loads.txt g*) | X 60 "sudo rm -rf $RDIR && mkdir -p $RDIR && cd $RDIR && tar xf - && sudo chown -R root:wheel g*/AVCensus.kext && echo copied, bundles root:wheel" || die "copy failed"
    list=$(cd "$OUT/run" && ls -d g*)
  else
    shift
    list=${*:-$(cd "$OUT/run" && ls -d g*)}
  fi
  {
    echo "--- $(date '+%Y-%m-%d %H:%M:%S') link check of: $(echo $list)"
    (cd "$OUT/run" && md5sum g*/AVCensus.kext/Contents/MacOS/AVCensus g*/AVCensus.kext/Contents/Info.plist | awk '{ print $2, $1 }' | sort) > "$SIT.md5.pc"
    X 30 "cd $RDIR && for f in g*/AVCensus.kext/Contents/MacOS/AVCensus g*/AVCensus.kext/Contents/Info.plist; do echo \$f \$(md5 -q \$f); done | sort" > "$SIT.md5.xbox"
    if cmp -s "$SIT.md5.pc" "$SIT.md5.xbox"; then echo "copy: $(wc -l < "$SIT.md5.pc") files, MD5 equal to the G5 build"; else echo "copy: MD5 DIFFERS"; diff "$SIT.md5.pc" "$SIT.md5.xbox"; exit 1; fi
    X 20 "uname -v; md5 -q /mach_kernel; kextstat | grep -c AVCensus"
    bad=0; n=0
    for d in $list; do
      gate_look
      echo "--- $(date '+%H:%M:%S') $d: kextload -n -t -z"
      o=$(X 60 "cd $RDIR/$d && kextload -n -t -z AVCensus.kext 2>&1; echo exit \$?") || exit 4
      echo "$o"
      n=$((n + 1))
      echo "$o" | grep -q 'appears to be valid' && echo "$o" | grep -qx 'exit 0' || bad=$((bad + 1))
    done
    for d in g00 g12; do
      gate_look
      echo "--- $(date '+%H:%M:%S') $d: kextload -n -z -s sym -a $ID@0x1e4bd000"
      o=$(X 60 "cd $RDIR/$d && rm -rf sym && mkdir sym && kextload -n -z -s sym -a $ID@0x1e4bd000 AVCensus.kext 2>&1; echo exit \$?; ls -l sym | tail -n +2 | awk '{ print \$5, \$NF }'") || exit 4
      echo "$o"
      echo "$o" | grep -qx 'exit 0' || bad=$((bad + 1))
    done
    echo "--- kextstat afterwards: AVCensus lines"
    k=$(X 20 "kextstat | grep -c AVCensus")
    echo "$k"
    [ "$k" = 0 ] || bad=$((bad + 1))
    if [ "$bad" = 0 ]; then echo "P4 pass: $n bundles valid, -s exit 0 for g00 and g12, no AVCensus loaded"
    else echo "P4 FAIL: $bad checks failed"; fi
    echo "--- $(date '+%Y-%m-%d %H:%M:%S') end"
    [ "$bad" = 0 ] || exit 5
  } 2>&1 | tee -a "$OUT/xbox-link-check.txt"
  rc=${PIPESTATUS[0]}
  rm -f "$SIT.md5.pc" "$SIT.md5.xbox"
  [ "$rc" = 0 ] || die "$cmd stopped (exit $rc)"
  echo "census-sitting: $cmd done; see out/census/xbox-link-check.txt"
  ;;
pre)
  "$DESK" check altivec || die "the altivec thread does not hold the Xbox"
  mkdir -p "$SIT"
  [ ! -e "$SIT/pre.txt" ] || mv "$SIT/pre.txt" "$SIT/pre.$(date +%H%M%S).txt"
  {
    fails=
    echo "--- $(date '+%Y-%m-%d %H:%M:%S') pre"
    "$DESK" state altivec
    bt=$(boottime) || fails="$fails ssh"
    echo "boottime: $bt"
    (cd "$OUT/run" && md5sum g*/AVCensus.kext/Contents/MacOS/AVCensus g*/AVCensus.kext/Contents/Info.plist | awk '{ print $2, $1 }' | sort) > "$OUT/md5.pc"
    X 30 "cd $RDIR && for f in g*/AVCensus.kext/Contents/MacOS/AVCensus g*/AVCensus.kext/Contents/Info.plist; do echo \$f \$(md5 -q \$f); done | sort" > "$OUT/md5.xbox"
    if cmp -s "$OUT/md5.pc" "$OUT/md5.xbox"; then echo "P3 pass: $(wc -l < "$OUT/md5.pc") files equal to the G5 build"; else echo "P3 FAIL: the copies differ"; fails="$fails P3"; fi
    rm -f "$OUT/md5.pc" "$OUT/md5.xbox"
    # P1: one processor. P2 (the lead, 09:08): Tiger has no hw.optional.altivec on
    # this machine at all; the vector unit is off when hw.vectorunit is 0 and no
    # hw.optional name contains altivec.
    v=$(X 20 'echo $(sysctl -n hw.availcpu) $(sysctl -n hw.activecpu) $(sysctl -n hw.vectorunit) $(sysctl hw.optional 2>&1 | grep -ci altivec) $(kextstat | grep -c AVCensus)')
    set -- $v
    echo "hw.availcpu ${1:-?} hw.activecpu ${2:-?} hw.vectorunit ${3:-?} hw.optional names with altivec ${4:-?} AVCensus loaded ${5:-?}"
    if [ "${1:-}" = 1 ] && [ "${2:-}" = 1 ]; then echo "P1 pass: one processor"; else echo "P1 FAIL"; fails="$fails P1"; fi
    if [ "${3:-}" = 0 ] && [ "${4:-}" = 0 ]; then echo "P2 pass: hw.vectorunit 0, no hw.optional.altivec"; else echo "P2 FAIL"; fails="$fails P2"; fi
    if [ "${5:-}" = 0 ]; then echo "no AVCensus loaded"; else echo "FAIL: AVCensus loaded"; fails="$fails loaded"; fi
    "$0" linkcheck || fails="$fails P4"
    if [ -x "$HEALTH" ]; then
      echo "health script: $HEALTH $(md5sum < "$HEALTH" | cut -c1-12)"
      "$HEALTH" --no-gpu-suite "$SIT/health-before.txt" || fails="$fails health"
    else
      echo "FAIL: no $HEALTH"; fails="$fails health"
    fi
    [ "$(boottime)" = "$bt" ] || fails="$fails boottime-changed"
    if [ -z "$fails" ]; then echo "PRE PASS"; else echo "PRE FAIL:$fails"; fi
  } 2>&1 | tee "$SIT/pre.txt"
  grep -qx 'PRE PASS' "$SIT/pre.txt"
  ;;
run)
  g=${2:-}
  line=$(load_line "$g")
  [ -n "$line" ] || die "no load $g in loads.txt"
  read -r _ first count phaseb label <<< "$line"
  n=$(gnum "$g")
  "$DESK" check altivec || die "the altivec thread does not hold the Xbox"
  mkdir -p "$SIT"
  for x in ioreg load.txt dmesg syslog result xav-before xav-after; do
    [ ! -e "$SIT/$g.$x" ] || die "$g has a record in $SIT already ($g.$x); move it away first (never overwrite a result)"
  done
  grep -qx 'PRE PASS' "$SIT/pre.txt" 2>/dev/null || die "pre has not passed (T5, T6)"
  bt=$(sed -n 's/^boottime: //p' "$SIT/pre.txt")
  [ -n "$bt" ] && [ "$(boottime)" = "$bt" ] || die "the Xbox has started since pre, or does not answer: run pre again"
  if [ "$g" != G00 ]; then
    grep -qx 'G00 pass C1 C2 C5' "$SIT/G00.result" 2>/dev/null || die "G00 has not passed C1, C2 and C5 (T2)"
  fi
  if [ "$g" = G12 ]; then
    for a in $(awk '$4 == 0 && $3 > 0 { print $1 }' "$OUT/run/loads.txt"); do
      [ -f "$SIT/$a.ioreg" ] || die "phase B only after all of phase A is on the PC: $a is missing"
    done
    $DECODE merge "$OUT/words.txt" "$SIT"/G*.ioreg > /dev/null || die "phase A records have problems"
  fi
  next=$(awk -v g="$g" 'found { print $1 " (" ($4 ? "B" : "A") ", words " $2 "+" $3 ")"; exit } $1 == g { found = 1 }' "$OUT/run/loads.txt")
  what="$g ($([ "$phaseb" = 1 ] && echo "A again, then B" || echo A), words $first to $((first + count - 1)): $label)"
  [ "$count" = 0 ] && what="$g ($label)"     # G00 dry load, G13 cost group, G14 vrsave
  echo "census $what: loading in 5 s"
  sleep 5
  "$DESK" note altivec "census $what: loading now; if the console stops, the stop is in $g"
  X 20 "test \$(kextstat | grep -c AVCensus) = 0 || exit 9; logger -t AVCensus-sitting 'census $what: loading now'; sync" ||
    die "before the load: the Xbox does not answer, or an AVCensus is loaded"
  # XenonPE's AltiVec properties before the load: reading them is also what
  # makes XenonPE publish XenonAltiVecHookFunction (it sets its properties in
  # serializeProperties), which a chaining census compares with perfTrapHook.
  X 30 "ioreg -w0 -c XenonPE | grep XenonAltiVec; true" > "$SIT/$g.xav-before"
  echo "XenonPE before: $(grep -c XenonAltiVec "$SIT/$g.xav-before") XenonAltiVec properties"
  t0=$(date +%s)
  X 75 "cd $RDIR/$(echo "$g" | tr G g) && sudo kextload AVCensus.kext 2>&1; echo kextload exit \$?" | tee "$SIT/$g.load.txt"
  rc=${PIPESTATUS[0]}
  echo "seconds: $(( $(date +%s) - t0 ))" | tee -a "$SIT/$g.load.txt"
  if [ "$rc" != 0 ] || ! X 10 true; then
    "$DESK" note altivec "census $g: no answer after the load (ssh exit $rc); the stop is in $g; the owner looks at the screen"
    die "no answer after the load of $g: the stop is in $g"
  fi
  # T3: the kernel's message buffer first, while it still has the load's lines.
  X 30 "sudo dmesg" > "$SIT/$g.dmesg"
  echo "dmesg: $(wc -l < "$SIT/$g.dmesg") lines, $(grep -c 'AVCensus: ' "$SIT/$g.dmesg") with AVCensus" | tee -a "$SIT/$g.load.txt"
  if ! grep -qx 'kextload exit 0' "$SIT/$g.load.txt"; then
    echo "C1 FAIL: kextload did not return 0" > "$SIT/$g.result"
    "$DESK" note altivec "census $g: kextload did not return 0 (C1); nothing unloaded; stopped"
    die "C1 FAIL for $g: stopped; see $SIT/$g.load.txt"
  fi
  X 30 "ioreg -w0 -c AVCensus; echo ioreg exit \$? >&2" > "$SIT/$g.ioreg" 2>> "$SIT/$g.load.txt"
  echo "ioreg: $(wc -c < "$SIT/$g.ioreg") bytes; $(tail -1 "$SIT/$g.load.txt")"
  X 30 "ioreg -w0 -c XenonPE | grep XenonAltiVec; true" > "$SIT/$g.xav-after"
  # T1: unload only when the record is on the PC and decodes.
  if ! $DECODE check "$SIT/$g.ioreg" "$first" "$count" "$phaseb" > "$SIT/$g.result" 2>&1; then
    cat "$SIT/$g.result"
    "$DESK" note altivec "census $g: the record on the PC is not complete (T1: $(tail -1 "$SIT/$g.result" | cut -c1-120)); AVCensus stays loaded; stopped"
    die "T1 FAIL for $g: AVCensus stays loaded, nothing more is run; tell the lead"
  fi
  cat "$SIT/$g.result"
  X 30 "sudo kextunload -b $ID 2>&1; echo kextunload exit \$?; echo AVCensus in kextstat: \$(kextstat | grep -c AVCensus); sync" | tee -a "$SIT/$g.load.txt"
  # T4: system.log by tail, not by a sudo grep with the pattern; from this load's logger line on.
  X 30 "sudo tail -n 4000 /var/log/system.log" |
    since_marker "census $g (" > "$SIT/$g.syslog"
  echo "system.log: $(wc -l < "$SIT/$g.syslog") lines since the logger line, $(grep -c 'kernel\[0\]: AVCensus: ' "$SIT/$g.syslog") kernel lines of AVCensus"
  {
    grep -qx 'kextload exit 0' "$SIT/$g.load.txt" && echo "C1 pass: kextload exit 0, $(grep '^seconds' "$SIT/$g.load.txt"), SSH answers" || echo "C1 FAIL"
    p=$($DECODE merge "$OUT/words.txt" "$SIT/$g.ioreg" 2>&1 > /dev/null | grep -c PROBLEM)
    st=$(grep -o '"CensusState" = "[^"]*"' "$SIT/$g.ioreg" | head -1)
    [ "$p" = 0 ] && echo "C2 C3 pass: $st, merge problems 0" || echo "C2 C3 FAIL: $st, merge problems $p"
    $DECODE logcheck "$SIT/$g.ioreg" "$OUT/words.txt" "$n" "$SIT/$g.dmesg" "$SIT/$g.syslog" 2>&1
    ! grep -q '"CensusCost" = ' "$SIT/$g.ioreg" || $DECODE cost "$SIT/$g.ioreg" 2>&1
    ! grep -q '"CensusVRSave" = ' "$SIT/$g.ioreg" || $DECODE vrsave "$SIT/$g.ioreg" 2>&1
    grep -o '"Census\(Chain\|PrevHook\)" = [^,}]*' "$SIT/$g.ioreg" | sed 's/^/chain: /'
    grep -qx 'kextunload exit 0' "$SIT/$g.load.txt" && grep -qx 'AVCensus in kextstat: 0' "$SIT/$g.load.txt" &&
      echo "C5 pass: kextunload exit 0, AVCensus gone from kextstat" || echo "C5 FAIL"
    # CC4c (LOG.md, "The census for step A"): perfTrapHook holds XenonPE's hook again.
    xv() { sed -n "s/.*\"XenonAltiVec$1\" = \\([0-9]*\\).*/\\1/p" "$SIT/$g.xav-after" | head -1; }
    if [ "$(xv Installed)" = 1 ]; then
      [ -n "$(xv HookWord)" ] && [ "$(xv HookWord)" = "$(xv HookFunction)" ] &&
        echo "CC4c pass: perfTrapHook after the load holds XenonPE's hook ($(xv HookWord))" ||
        echo "CC4c FAIL: perfTrapHook after the load $(xv HookWord), XenonPE's hook $(xv HookFunction)"
    else
      echo "CC4c: XenonPE's AltiVec hook not installed (XenonAltiVecInstalled $(xv Installed))"
    fi
  } >> "$SIT/$g.result"
  if grep -q '^C1 pass' "$SIT/$g.result" && grep -q '^C2 C3 pass' "$SIT/$g.result" && grep -q '^C5 pass' "$SIT/$g.result"; then
    echo "$g pass C1 C2 C5" >> "$SIT/$g.result"
  fi
  cat "$SIT/$g.result"
  res=$(grep -hE "AVCensus: (group $n: (phase A ran|ready|cost|vrsave done)|not run)" "$SIT/$g.dmesg" "$SIT/$g.syslog" 2>/dev/null | tail -1 | sed 's/.*AVCensus: //')
  "$DESK" note altivec "census $g ran: ${res:-summary line lost}; $(grep -c 'FAIL' "$SIT/$g.result") failed checks; $(grep -o 'C4 [a-z ]*:' "$SIT/$g.result"); record on the PC; next: ${next:-the health check}"
  grep -q 'FAIL' "$SIT/$g.result" && die "$g: a check failed (see $SIT/$g.result); stop and tell the lead"
  [ "$g" != G00 ] || echo "census-sitting: G00 passed: the chain works on Tiger (T2); G01 may run"
  exit 0
  ;;
health)
  "$DESK" check altivec || die "the altivec thread does not hold the Xbox"
  [ ! -e "$SIT/health-after.txt" ] || die "health-after.txt exists already"
  c=$(sed -n 's/^crash logs: //p' "$SIT/health-before.txt")
  "$HEALTH" --no-gpu-suite ${c:+--crashes $c} "$SIT/health-after.txt"
  ;;
merge)
  $DECODE merge "$OUT/words.txt" "$SIT"/G*.ioreg > "$SIT/merged.txt" || true
  $DECODE merge "$OUT/words.txt" "$OUT"/twin/G*-1.txt > "$SIT/twin-merged.txt"
  $DECODE compare "$SIT/merged.txt" "$SIT/twin-merged.txt" "$OUT/words.txt" > "$SIT/table.md"
  tail -1 "$SIT/table.md"
  ;;
*)
  sed -n '2,25p' "$0"
  exit 2
  ;;
esac
