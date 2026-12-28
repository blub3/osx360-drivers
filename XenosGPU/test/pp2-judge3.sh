#!/bin/bash
# pp2-judge3.sh [control record] [pp2 record]   (2026-12-28, gpusys; queue row 248, decision 101): pp2-judge2.sh with only
# the pp2 record's default changed, gpu-work/gpusys-pp2-run3/boot.txt.
# From pp2-judge2.sh (queue row 247, decision 100): pp2-judge.sh with one
# check written out before the run: "the sizes ended by themselves" = gs1-submit's own exit status 0, its last line
# "gs1-submit: PASS", no line of the sizes' output beginning "WATCHDOG:", and the log window's counts as before; and the
# pp2 record's default (row 247's) gpu-work/gpusys-pp2-run2/boot.txt. From pp2-judge.sh: part 1's verdict, on the
# host only (no ssh), from pp2-control.sh's record on the h13 boot (default gpu-work/gpusys-pp2-control/boot.txt) and
# pp2-run.sh's on the pp2 boot (default gpu-work/gpusys-pp2-run/boot.txt). The numbers were written into row 241 before
# the h13 boot. r = the desktop's frames a second during a size, g = the longest time without a frame (ms), t = the size's
# time (the "in T s" of its frames line); _p pp2's, _c the control's.
# - HARM: a size's batches not all accepted and completed, one lost, or the sizes not ending by themselves on pp2; or, at
#   4,096 or 7,680 words, r_p below 0.90 x r_c, or t_p above 1.20 x t_c.
# - HELPS: no harm; every P10 criterion of pp2-run.sh PASS (25 a second or more and at most 100 ms at 4,096 and 7,680);
#   and at 7,680 words r_p at least 1.20 x r_c and at least r_c + 5.0, and g_p below g_c.
# - NO EFFECT: neither.
# Without a VALID control: HELPS if every P10 criterion PASS; HARM as above, against row 215's 19.5 a second at 7,680
# (r_p below 17.6); else NO EFFECT; each "against an older base (row 215)".
# Part 1 only: the row's "helps" also needs part 2's no harm (gpu: Q1 to Q6, and P at least 0.90 x 59.9 = 53.9).
# Exit 0 HELPS, 1 NO EFFECT, 2 HARM, 3 a record missing or unreadable.
set -u
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
CTL=${1:-$top/gpu-work/gpusys-pp2-control/boot.txt}
RUN=${2:-$top/gpu-work/gpusys-pp2-run3/boot.txt}
[ -f "$RUN" ] && grep -qE '^pp2 run: (PASS|FAIL)$' "$RUN" || { echo "JUDGE STOP: no judged pp2 record ($RUN)"; exit 3; }
frt() { awk -v w="$1" '$1 == "sizes:" && $2 == w && $3 == "words:" {on = 1; next} on && $1 == "sizes:" && $2 == "frames" {print $7, $(NF - 1), $5; exit} on && $1 == "sizes:" && $3 == "words:" {exit}' "$2" | tr -d '('; }
valid=0
[ -f "$CTL" ] && [ "$(grep -E '^pp2 control: ' "$CTL" | tail -1)" = "pp2 control: VALID" ] && valid=1
p10ok=1; grep -q '^FAIL P10' "$RUN" && p10ok=0; [ "$(grep -c '^PASS P10' "$RUN")" -ge 7 ] || p10ok=0
clientok=1
for w in 1 4096 7680; do grep -q "^PASS P10 $w words: 1000 of 1000 accepted and completed, lost 0\$" "$RUN" || clientok=0; done
grep -q '^sizes exit: 0$' "$RUN" && [ "$(grep '^sizes: ' "$RUN" | tail -1)" = 'sizes: gs1-submit: PASS' ] && ! grep -q '^sizes: WATCHDOG:' "$RUN" \
  && grep -qE '^sizes log: [0-9]+ lines, rotated 0, refused 0, stall 0, hang 0$' "$RUN" || clientok=0   # decision 100 (a)
read -r rp4 gp4 tp4 <<< "$(frt 4096 "$RUN")"; read -r rp7 gp7 tp7 <<< "$(frt 7680 "$RUN")"
[ -n "${tp4:-}" ] && [ -n "${tp7:-}" ] || { echo "JUDGE STOP: pp2's frames lines at 4096 and 7680 not found"; exit 3; }
echo "pp2: 4096 words r $rp4 g $gp4 t $tp4; 7680 words r $rp7 g $gp7 t $tp7; P10 all PASS: $p10ok; the client's batches whole: $clientok"
if [ $valid = 1 ]; then
  read -r rc4 gc4 tc4 <<< "$(frt 4096 "$CTL")"; read -r rc7 gc7 tc7 <<< "$(frt 7680 "$CTL")"
  [ -n "${tc4:-}" ] && [ -n "${tc7:-}" ] || { echo "JUDGE STOP: the control's frames lines not found"; exit 3; }
  echo "control (h13): 4096 words r $rc4 g $gc4 t $tc4; 7680 words r $rc7 g $gc7 t $tc7"
  harm=$(awk -v a="$rp4" -v b="$rc4" -v c="$tp4" -v d="$tc4" -v e="$rp7" -v f="$rc7" -v g="$tp7" -v h="$tc7" \
    'BEGIN { print (a < 0.90 * b || c > 1.20 * d || e < 0.90 * f || g > 1.20 * h) ? 1 : 0 }')
  [ $clientok = 1 ] || harm=1
  better=$(awk -v r="$rp7" -v c="$rc7" -v g="$gp7" -v k="$gc7" 'BEGIN { print (r >= 1.20 * c && r >= c + 5.0 && g < k) ? 1 : 0 }')
  echo "checks: harm $harm (r_p < 0.90 r_c or t_p > 1.20 t_c at 4096/7680, or the client's batches not whole); at 7680 r_p >= 1.20 r_c and >= r_c + 5.0 and g_p < g_c: $better"
  if [ $harm = 1 ]; then echo "row 241 part 1: HARM"; v=2
  elif [ $p10ok = 1 ] && [ $better = 1 ]; then echo "row 241 part 1: HELPS"; v=0
  else echo "row 241 part 1: NO EFFECT"; v=1; fi
else
  harm=$(awk -v e="$rp7" 'BEGIN { print (e < 0.90 * 19.5) ? 1 : 0 }'); [ $clientok = 1 ] || harm=1
  echo "no VALID control ($CTL): judged against the written line alone"
  if [ $harm = 1 ]; then echo "row 241 part 1: HARM, against an older base (row 215)"; v=2
  elif [ $p10ok = 1 ]; then echo "row 241 part 1: HELPS, against an older base (row 215)"; v=0
  else echo "row 241 part 1: NO EFFECT, against an older base (row 215)"; v=1; fi
fi
echo "the row's verdict: part 1's HELPS counts only with part 2's no harm (gpu: Q1 to Q6, and P at least 53.9)"
exit $v
