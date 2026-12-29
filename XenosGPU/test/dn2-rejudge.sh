#!/bin/bash
# dn2-rejudge.sh [OUT_DIR]   (2026-12-29, gpusys; queue row 311, decision 136): N1, N3 and every look's L8 of the night
# of dn2-night.sh judged again under LC_ALL=C from the raw records, by the row's own numbers (N1 to N5 word for word as
# in dn2-night.sh e69d296e: L8 at least 10 frames a second over at least 60 s since the look before; every gap at most
# 60 s). OUT_DIR: the night's folder (default gpu-work/gpusys-dn2-night beside the frozen kit).
# Why: dn2-night.sh ran with this computer's LC_NUMERIC=de_DE, so awk wrote the present's rate "66,4" (L8's check takes
# digits and a point: FAIL at every look) and read ping.log's times "1798575367.387262" as whole seconds (N1's ping gap).
# Read only: it opens the night's files for reading and writes nothing there (one temp file of its own, removed at its
# end); its output is stdout. It never touches the night
# script. First the script's own verdict lines as they are, then the recomputed L8 lines, N1, N3 and the verdict (N2, N4
# and N5 as the script wrote them: they count whole numbers and strings only).
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
D=${1:-$top/gpu-work/gpusys-dn2-night}
MINDT=60; GAP_S=60
R=$D/night.txt; HB=$D/hb.log; PG=$D/ping.log
for f in "$R" "$HB" "$PG" "$D/start-0.txt"; do [ -r "$f" ] || { echo "REJUDGE STOP: no $f"; exit 1; }; done
v() { sed -n "s/^$2: //p" "$1" | head -1; }
frames() { sed -n 's/^status: GPU running, \([0-9]*\) frames,.*/\1/p' "$1" | head -1; }

echo "== the script's own verdict lines, as they are:"
grep -E '^(PASS|FAIL) N[1-5] |dn2 night: ' "$R" || echo "(none: the night has no verdict lines)"

echo "== recomputed under LC_ALL=C:"
# The looks in the order the script judged them: look-1 .. look-K, then final-K, then again-K (no client: pt, pf kept).
k=$(ls "$D" | sed -n 's/^look-\([0-9]*\)\.txt$/\1/p' | sort -n | tail -1)
files=$(for i in $(seq 1 "${k:-0}"); do [ -f "$D/look-$i.txt" ] && echo "look-$i.txt look_$i client"; done
  f=$(ls "$D" | grep -E '^final-[0-9]+\.txt$' | head -1); [ -n "$f" ] && echo "$f final client"
  a=$(ls "$D" | grep -E '^again-[0-9]+\.txt$' | head -1); [ -n "$a" ] && echo "$a again noclient")
pt=$(v "$D/start-0.txt" time | cut -d' ' -f1); pf=$(frames "$D/start-0.txt")
L8=$(mktemp) || exit 1; trap 'rm -f "$L8"' EXIT
rates=
while read -r fn name kind; do
  [ -n "$fn" ] || continue
  f=$D/$fn; n=${name/_/ }
  t=$(v "$f" time | cut -d' ' -f1); fr=$(frames "$f")
  dt=$(( ${t:-$pt} - pt ))
  if [ $dt -ge $MINDT ]; then
    if awk -v a="${pf:-x}" -v b="${fr:-x}" 'BEGIN { exit !(a ~ /^[0-9]+$/ && b ~ /^[0-9]+$/ && b > a) }'; then s=PASS; else s=FAIL; fi
    echo "$s $n L8 the desktop's present: frames ${pf:-none} to ${fr:-none}, risen" | tee -a "$L8"
    r=$(awk -v a="${pf:-x}" -v b="${fr:-x}" -v t="${t:-x}" -v pt="$pt" 'BEGIN { if (a ~ /^[0-9]+$/ && b ~ /^[0-9]+$/ && t ~ /^[0-9]+$/ && t > pt) printf "%.1f", (b - a) / (t - pt); else print "none" }')
    if awk -v r="$r" 'BEGIN { exit !(r ~ /^[0-9.]+$/ && r >= 10) }'; then s=PASS; else s=FAIL; fi
    echo "$s $n L8 the desktop's present: $r a second since the last look (at least 10)" | tee -a "$L8"
    rates="$rates $n $r;"
  else
    echo "NOTE $n L8's rate not judged: $dt s since the last look (under $MINDT); frames ${pf:-none} to ${fr:-none}"
  fi
  [ "$kind" = noclient ] || { pt=${t:-$pt}; pf=${fr:-$pf}; }
done <<< "$files"
echo "the rates (a second):${rates:- none}"

# N1, as the script computes it (lines 323 to 331 of e69d296e), the numbers read under LC_ALL=C.
end_why=$(sed -n 's/^[0-9-]* [0-9:]* END of the watch: //p' "$R" | tail -1)
looks=$(grep -cE '^look [0-9]+: (PASS|FAIL);' "$R")
mins=$(sed -n 's/^[A-Z]* N1 no hang: [0-9]* looks and the final, \([0-9]*\) minutes of the watch.*/\1/p' "$R" | head -1)
hbgap=$(awk '/ HB [0-9]/ { if (p && $1 - p > g) g = $1 - p; p = $1 } END { print g + 0 }' "$HB")
pggap=$(awk -F'[][]' '/bytes from/ { t = $2 + 0; if (p && t - p > g) g = t - p; p = t } END { printf "%.1f", g }' "$PG")
pgn=$(grep -c 'bytes from' "$PG")
why="$( [ "$end_why" = time ] || echo "ended by ${end_why:-none (no END line)}; " )$( [ "$pgn" -gt 0 ] || echo 'no ping reply; ' )$(awk -v a="$hbgap" -v b="$pggap" -v g=$GAP_S 'BEGIN { if (a > g || b > g) print "a gap above the limit" }')$(grep -q 'answered at the second try' "$R" && echo '; a look answered only at the second try')"
t1="N1 no hang: $looks looks and the final, ${mins:-none} minutes of the watch (${end_why:-none}), the longest heartbeat gap $hbgap s and ping reply gap $pggap s (at most $GAP_S), $pgn ping replies"
if [ -z "$why" ]; then n1="PASS $t1"; else n1="FAIL $t1: $why"; fi
echo "$n1 [recomputed]"

# N3: L5, L6 and L11 as the script judged them (strings and whole numbers), L8 recomputed above, the attaches.
fails() { grep -E "^FAIL (look [0-9]+|final|again) $1 " "$2" | head -2 | cut -c6-140 | tr '\n' ';'; }
att0=$(sed -n 's/^counter: XenosGPUFullScreenAttaches //p' "$D/start-0.txt" | head -1)
ag=$(ls "$D" | grep -E '^again-[0-9]+\.txt$' | head -1)
a=; [ -n "$ag" ] && a=$(sed -n 's/^counter: XenosGPUFullScreenAttaches //p' "$D/$ag" | head -1)
why3="$(fails L5 "$R")$(fails L6 "$R")$(fails L11 "$R")$(fails L8 "$L8")$( [ "${a:-x}" = "$att0" ] || echo "full-screen attaches $att0 at the start, ${a:-none} at the end")"
t3="N3 the GPU: every look's client 1000 of 1000 at each size, lost 0, PASS; 0 GPU hang and 0 stall lines from the start to the end; the present at least 10 a second between looks; no full-screen attach during the night"
if [ -z "$why3" ]; then n3="PASS $t3"; else n3="FAIL $t3: $why3"; fi
echo "$n3 [recomputed]"

# The verdict as the script's lines 338 to 341, with N1 and N3 recomputed and N2, N4, N5 as the script wrote them.
n245=$(grep -E '^(PASS|FAIL) N[245] ' "$R")
c245=$(echo "$n245" | grep -cE '^(PASS|FAIL) N[245] ')
nf=$(printf '%s\n%s\n%s\n' "$n1" "$n3" "$n245" | grep -c '^FAIL N')
if [ "$c245" != 3 ]; then echo "dn2 night [recomputed]: FAIL (the script wrote $c245 of the lines N2, N4, N5: the night has no whole verdict)"
elif [ "$end_why" = time ] && [ "$nf" = 0 ]; then echo "dn2 night [recomputed]: PASS"
elif [ "${end_why#the lead}" != "$end_why" ] && [ "$nf" = 1 ] && [ "${n1#FAIL}" != "$n1" ]; then
  echo "dn2 night [recomputed]: ENDED EARLY by the lead's word after ${mins:-none} minutes, N2 to N5 PASS (not a pass of the night)"
else echo "dn2 night [recomputed]: FAIL"; fi
