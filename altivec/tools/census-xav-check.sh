#!/bin/bash
# The read between the census loads of the A sitting (step 4, run sheet
# session-baseline/2026-12-07-altivec-sitting/RUN-SHEET.md; platform's
# option (b), coordination/notes/lead.md 14:49): after load Gnn, XenonPE's
# AltiVec properties (census-sitting.sh's Gnn.xav-after, the same
# `ioreg -w0 -c XenonPE | grep XenonAltiVec`) against platform's stops:
#   Mismatch, RefusedNotPassed, RefusedVM, RefusedIntsOn, EmulatedUser 0;
#   HookWord 402898304;
#   EmulatedKernel at its cumulative value for the group (CC3, LOG.md: the
#   22 emulated once in G08's phase A, five times in G12, A and B sets 0 to
#   3; G13 n 10,000 vmsumshs): G00-G07 0, G08-G11 22, G12 132, G13 10132.
# RefusedNotIllegal, RefusedNotMine, RefusedNoVec, RefusedCaseB: printed, not judged.
# Usage: tools/census-xav-check.sh SITTINGDIR Gnn. Exit 0 pass, 1 stop.
set -u
d=$1 g=$2 f=$1/$2.xav-after
[ -s "$f" ] || { echo "xav $g: STOP: $f missing or empty"; exit 1; }
v() { sed -n "s/.*\"XenonAltiVec$1\" = \\([0-9]*\\).*/\\1/p" "$f" | head -1; }
case "$g" in
  G0[0-7]) ek=0 ;; G08|G09|G10|G11) ek=22 ;; G12) ek=132 ;; G13) ek=10132 ;;
  *) echo "xav $g: STOP: no expected value for this group"; exit 1 ;;
esac
bad=0
for k in Mismatch RefusedNotPassed RefusedVM RefusedIntsOn EmulatedUser; do
  x=$(v $k); [ "$x" = 0 ] || { echo "xav $g: STOP: $k = '${x}' (must be 0)"; bad=1; }
done
x=$(v HookWord); [ "$x" = 402898304 ] || { echo "xav $g: STOP: HookWord = '${x}' (must be 402898304)"; bad=1; }
x=$(v EmulatedKernel); [ "$x" = "$ek" ] || { echo "xav $g: STOP: EmulatedKernel = '${x}' (must be $ek)"; bad=1; }
echo "xav $g: EmulatedKernel $(v EmulatedKernel) (expected $ek), HookWord $(v HookWord), Mismatch $(v Mismatch), RefusedNotPassed $(v RefusedNotPassed), RefusedVM $(v RefusedVM), RefusedIntsOn $(v RefusedIntsOn), EmulatedUser $(v EmulatedUser); recorded: RefusedNotIllegal $(v RefusedNotIllegal), RefusedNotMine $(v RefusedNotMine), RefusedNoVec $(v RefusedNoVec), RefusedCaseB $(v RefusedCaseB)"
[ $bad = 0 ] && echo "xav $g: pass" || echo "xav $g: STOP before the next load"
exit $bad
