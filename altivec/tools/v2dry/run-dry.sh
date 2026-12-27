#!/bin/bash
# The dry run of v2-xbox.sh: every case on a fake Xbox home behind the fake ssh; never the Xbox.
#   tools/v2dry/run-dry.sh [SCRATCH]     from altivec/; SCRATCH (default: a new mktemp folder) takes the outputs
# Each case names the result it must give; the run prints one line per case and "DRY n of m as designed".
here=$(cd "$(dirname "$0")/../.." && pwd); D=$here/tools/v2dry
S=${1:-$(mktemp -d)}; mkdir -p "$S"
export SSH=$D/bin/ssh DESK=$D/desk.sh V2_SLEEP=$D/sleep WATCH_S=1 DRY_REF=$S/ref
mkdir -p "$S/ref" && cp "$here/b2b/reference/g5-cold.txt" "$here/b2b/reference/g5-yield.txt" "$here/reference/g5.txt" \
  "$here/avmig/reference/g5-t6-n20000.txt" "$here/results/v2-xbox-2026-12-27-l3v/avtest-diff-1.txt" "$S/ref/"
ok=0; n=0
# name | DRY_FAULT | setup | the exit | the RESULT line must contain (the fake numbers its copies by their start,
# which is not the order of the output files, so a planted copy is not named)
while IFS='|' read -r name fault setup want pat; do
  [ -n "$name" ] || continue
  n=$((n + 1)); export DRY_HOME=$S/home-$name; rm -rf "$DRY_HOME"; mkdir -p "$DRY_HOME/SysCrash"; : > "$DRY_HOME/system.log"
  case "$setup" in noclaim) touch "$DRY_HOME/NOCLAIM";; novec) export DRY_VEC=0;; *) unset DRY_VEC;; esac
  case "$setup" in only-avmig) export V2_STEPS=avmig;; *) unset V2_STEPS;; esac
  unset V2_ENTRY DRY_UNITON
  case "$setup" in l3q) export V2_ENTRY=l3q DRY_VEC=0 DRY_UNITON=1;; l3q-on-l3t) export V2_ENTRY=l3q DRY_VEC=0;;
    l3q-vec1) export V2_ENTRY=l3q DRY_UNITON=1;; esac
  DRY_FAULT=$fault bash "$here/tools/v2-xbox.sh" run "$S/out-$name" > "$S/log-$name.txt" 2>&1; rc=$?
  got=$(grep -m1 -E 'RESULT|REFUSED' "$S/log-$name.txt")
  ran=$(grep -o 'STEP [a-z]*' "$S/log-$name.txt" | cut -d' ' -f2 | tr '\n' ',')
  if [ "$rc" = "$want" ] && [[ "$got" == *"$pat"* ]]; then ok=$((ok + 1)); v=ok; else v=WRONG; fi
  printf '%-8s %-14s exit %s (want %s) steps %-24s %s\n' "$v" "$name" "$rc" "$want" "$ran" "${got:9:150}"
done <<'CASES'
pass|none||0|PASS V2
noclaim|none|noclaim|3|REFUSED: altivec does not hold
novec|none|novec|2|hw.vectorunit and hw.ncpu are '0 3'
coldline|cold:2:line||1|60 of 61 lines equal; later programs not run
yieldsig|yield:3:sigill||1|exit 132 (SIGILL)
avtvsl|avtest:1:vsl||1|not byte-identical
avtvslall|avtest:a:vsl||0|PASS V2
estout|avtest:2:estout||1|meet neither case of D1
nan|avtest:a:nan||1|meet neither case of D1
flush1|avtest:a:flush1||1|case 2 of D1 1 times, not 2
copydiff|avtest:2:copydiff||1|not byte-identical
selfnoacc|avtest:1:selfnoacc||1|crash entries are not the named
selfextra|avtest:3:selfextra||1|crash entries are not the named
selfforeign|avtest:2:selfforeign||1|crash entries are not the named
selfwrongfn|avtest:1:selfwrongfn||1|crash entries are not the named
notmine2|avtest:2:notmine0||1|RefusedNotMine, or another boot
notmine4|avtest:3:notmine2||1|RefusedNotMine, or another boot
notmineyield|yield:1:notmine||1|RefusedNotMine, or another boot
avtadd|avtest:2:vaddubm||1|32839 of 32840 lines equal
avmigcrc|avmig:3:crc||1|32 of 33 lines equal
avmig5|avmig:1:exit5||1|exit 5;
crash|avtest:2:crash||1|crash entries are not the named
ill|yield:1:ill||1|FAIL yield: a crash report, an Illegal-instruction line, a mismatch
hot|avtest:1:hot||1|FAIL avtest stopped: SC-1: CPU 81.00 C reached
down|cold:1:down||1|FAIL cold: SSH did not answer
avmigonly|none|only-avmig|0|PASS V2 out-avmigonly (l3v): avmig, 3 of 3
avmigonlycrc|avmig:2:crc|only-avmig|1|32 of 33 lines equal
avmigmism|avmig:1:mismatch|only-avmig|1|a mismatch or refusal counter
avmigcoldref|avmig:2:coldref|only-avmig|1|a mismatch or refusal counter
coldmism|cold:1:mismatch||1|FAIL cold: a crash report
avmigother|avmig:1:othercrash|only-avmig|1|FAIL avmig: the crash entries are not the named
q2pass|none|l3q|0|PASS V2 out-q2pass (l3q)
q2onl3t|none|l3q-on-l3t|2|XenonAltiVecUnitOn is not 1
q2vec1|none|l3q-vec1|2|not '0 3' (l3q)
q2est|avtest:a:estout|l3q|1|estimate lines 387 of 388 equal to l3v's
q2vsl|avtest:a:vsl|l3q|1|33033 of 33034 lines equal
q2notmine|avtest:2:notmine0|l3q|0|PASS V2 out-q2notmine (l3q)
q2self|avtest:1:selfnoacc|l3q|1|crash entries are not the named
q2novec_l3v|none|novec|2|not '1 3'
CASES
echo "DRY $ok of $n as designed (outputs in $S)"
[ $ok = $n ]
