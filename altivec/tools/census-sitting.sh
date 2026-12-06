#!/bin/bash
# AV-3 census on the Xbox, run from the PC (from altivec/). One load per group
# of out/census/run/loads.txt, so that a stop names its group (the lead,
# 2026-12-06 12:59; criteria in LOG.md, "The census in groups").
#
#   tools/census-sitting.sh stage        copy the bundles to the Xbox, check them, Tiger's
#                                        no-load link check (kextload -n only). Needs no claim;
#                                        stops while another thread's claim says quiet=yes
#   tools/census-sitting.sh linkcheck [g12 ...]   the link check again without the copy (default: all)
#   tools/census-sitting.sh pre          P1 to P3 before the first load: the desk's look, AltiVec
#                                        off, one processor, the copies equal to the build, no
#                                        AVCensus loaded. Needs the claim
#   tools/census-sitting.sh run G05      one load: logger and sync on the Xbox and a desk note
#                                        first; kextload, ioreg into a file on the PC, kextunload;
#                                        sync, a desk note with what ran and what comes next.
#                                        Needs the claim (desk.sh check altivec) and the owner
#                                        at the console. G12 (phase B) only after G01 to G11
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
[ -x "$DESK" ] || { echo "census-sitting: desk.sh not found above $here"; exit 2; }
OUT=$here/out/census
SIT=$OUT/sitting
RDIR='osx360-altivec/census-r'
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

case "${1:-}" in
stage|linkcheck)
  [ -f "$OUT/run/loads.txt" ] || die "no build: run tools/g5-census.sh first"
  gate_look
  X 20 true || die "the Xbox does not answer"
  cmd=$1
  if [ "$cmd" = stage ]; then
    (cd "$OUT/run" && tar cf - loads.txt g*) | X 60 "rm -rf $RDIR && mkdir -p $RDIR && cd $RDIR && tar xf - && echo copied" || die "copy failed"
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
    for d in $list; do
      gate_look
      echo "--- $(date '+%H:%M:%S') $d: kextload -n -t -z"
      X 60 "cd $RDIR/$d && kextload -n -t -z AVCensus.kext 2>&1; echo exit \$?" || exit 4
    done
    for d in g00 g12; do
      gate_look
      echo "--- $(date '+%H:%M:%S') $d: kextload -n -z -s sym -a $ID@0x1e4bd000"
      X 60 "cd $RDIR/$d && rm -rf sym && mkdir sym && kextload -n -z -s sym -a $ID@0x1e4bd000 AVCensus.kext 2>&1; echo exit \$?; ls -l sym | tail -n +2" || exit 4
    done
    echo "--- kextstat afterwards: AVCensus lines"
    X 20 "kextstat | grep -c AVCensus"
    echo "--- $(date '+%Y-%m-%d %H:%M:%S') end"
  } 2>&1 | tee -a "$OUT/xbox-link-check.txt"
  rc=${PIPESTATUS[0]}
  rm -f "$SIT.md5.pc" "$SIT.md5.xbox"
  [ "$rc" = 0 ] || die "$cmd stopped (exit $rc)"
  echo "census-sitting: $cmd done; see out/census/xbox-link-check.txt"
  ;;
run)
  g=${2:-}
  line=$(load_line "$g")
  [ -n "$line" ] || die "no load $g in loads.txt"
  read -r _ first count phaseb label <<< "$line"
  "$DESK" check altivec || die "the altivec thread does not hold the Xbox"
  mkdir -p "$SIT"
  [ ! -e "$SIT/$g.ioreg" ] && [ ! -e "$SIT/$g.load.txt" ] || die "$g has a record in $SIT already; move it away first (never overwrite a result)"
  if [ "$g" = G12 ]; then
    for a in $(awk '$4 == 0 && $3 > 0 { print $1 }' "$OUT/run/loads.txt"); do
      [ -f "$SIT/$a.ioreg" ] || die "phase B only after all of phase A is on the PC: $a is missing"
    done
    $DECODE merge "$OUT/words.txt" "$SIT"/G0[1-9].ioreg "$SIT"/G1[01].ioreg > /dev/null || die "phase A records have problems"
  fi
  next=$(awk -v g="$g" 'found { print $1 " (" ($4 ? "B" : "A") ", words " $2 "+" $3 ")"; exit } $1 == g { found = 1 }' "$OUT/run/loads.txt")
  what="$g ($([ "$phaseb" = 1 ] && echo "A again, then B" || echo A), words $first to $((first + count - 1)): $label)"
  [ "$count" = 0 ] && what="$g (dry load: the address checks only)"
  echo "census $what: loading in 5 s"
  sleep 5
  "$DESK" note altivec "census $what: loading now; if the console stops, the stop is in $g"
  X 20 "test \$(kextstat | grep -c AVCensus) = 0 || exit 9; logger -t AVCensus-sitting 'census $what: loading now'; sync" ||
    die "before the load: the Xbox does not answer, or an AVCensus is loaded"
  t0=$(date +%s)
  X 75 "cd $RDIR/$(echo "$g" | tr G g) && sudo kextload AVCensus.kext 2>&1; echo kextload exit \$?" | tee "$SIT/$g.load.txt"
  rc=${PIPESTATUS[0]}
  echo "seconds: $(( $(date +%s) - t0 ))" | tee -a "$SIT/$g.load.txt"
  if [ "$rc" != 0 ] || ! X 10 true; then
    "$DESK" note altivec "census $g: no answer after the load (ssh exit $rc); the stop is in $g; the owner looks at the screen"
    die "no answer after the load of $g: the stop is in $g"
  fi
  X 30 "ioreg -l -w0 -r -c AVCensus" > "$SIT/$g.ioreg"
  X 30 "sudo kextunload -b $ID 2>&1; echo kextunload exit \$?; echo AVCensus in kextstat: \$(kextstat | grep -c AVCensus); sudo grep 'AVCensus' /var/log/system.log | tail -n 40; sync" | tee -a "$SIT/$g.load.txt"
  $DECODE show "$SIT/$g.ioreg" "$OUT/words.txt" | head -1
  res=$(grep -E 'AVCensus: (group [0-9]+: (phase A|ready)|not run)' "$SIT/$g.load.txt" | tail -1 | sed 's/.*AVCensus: //')
  check=$($DECODE merge "$OUT/words.txt" "$SIT/$g.ioreg" 2>&1 > /dev/null | grep -c PROBLEM)
  "$DESK" note altivec "census $g ran: ${res:-no summary line}; record problems: $check; ioreg on the PC; next: ${next:-the health check}"
  ;;
pre)
  "$DESK" check altivec || die "the altivec thread does not hold the Xbox"
  "$DESK" state altivec
  (cd "$OUT/run" && md5sum g*/AVCensus.kext/Contents/MacOS/AVCensus g*/AVCensus.kext/Contents/Info.plist | awk '{ print $2, $1 }' | sort) > "$OUT/md5.pc"
  X 30 "cd $RDIR && for f in g*/AVCensus.kext/Contents/MacOS/AVCensus g*/AVCensus.kext/Contents/Info.plist; do echo \$f \$(md5 -q \$f); done | sort" > "$OUT/md5.xbox"
  if cmp -s "$OUT/md5.pc" "$OUT/md5.xbox"; then echo "P3 pass: $(wc -l < "$OUT/md5.pc") files equal to the G5 build"; else echo "P3 FAIL: the copies differ"; fi
  rm -f "$OUT/md5.pc" "$OUT/md5.xbox"
  X 20 "echo P2 hw.optional.altivec \$(sysctl -n hw.optional.altivec) \(must be 0\); echo P1 processors running \$(sysctl -n hw.availcpu) \(must be 1\); echo AVCensus loaded: \$(kextstat | grep -c AVCensus) \(must be 0\)"
  ;;
merge)
  $DECODE merge "$OUT/words.txt" "$SIT"/G*.ioreg > "$SIT/merged.txt" || true
  $DECODE merge "$OUT/words.txt" "$OUT"/twin/G*-1.txt > "$SIT/twin-merged.txt"
  $DECODE compare "$SIT/merged.txt" "$SIT/twin-merged.txt" "$OUT/words.txt" > "$SIT/table.md"
  tail -1 "$SIT/table.md"
  ;;
*)
  sed -n '2,21p' "$0"
  exit 2
  ;;
esac
