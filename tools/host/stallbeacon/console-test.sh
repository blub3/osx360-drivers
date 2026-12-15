#!/bin/bash
# console-test.sh (platform, 2026-12-15): the stall beacon's first run on the Xbox, judged by criteria C1 to C9.
#
#   console-test.sh [--dry] OUTDIR
#
# Needs platform's claim (stall-beacon.sh refuses without it). No restart, nothing loaded, nobody at the console.
# The steps: start; 60 s; status; idle to IDLE_S (600); hold for HOLD_S (60) and resume; pause (SIGSTOP) for
# PAUSE_S (30) and cont; SETTLE_S (120) idle; status; stop. Then the passive mode (PROBE=off: no probe thread, no
# probe file, no write of its own after the pid file): start; PASSIVE_S (60); status; stop. About 17 minutes. The
# result goes to OUTDIR/console-test.txt, the passive part's records to OUTDIR/passive/. OUTDIR belongs outside the
# repository (session-baseline/): the records hold program names and kernel lines from the Xbox. --dry prints the steps and every Xbox command and makes no connection.
# BIN and BIN_MD5 as for stall-beacon.sh. NCPU (3) and KMEM_NOTE (kmem=msg:on,irq:on) are what C1 expects.
set -u; export LC_ALL=C
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
out=${1:?usage: console-test.sh [--dry] OUTDIR}
B=$(cd "$(dirname "$0")" && pwd)
IDLE_S=${IDLE_S:-600}; HOLD_S=${HOLD_S:-60}; PAUSE_S=${PAUSE_S:-30}; SETTLE_S=${SETTLE_S:-120}; FIRST_S=${FIRST_S:-60}
PASSIVE_S=${PASSIVE_S:-60}
export INTERVAL=${INTERVAL:-5} FSYNC=${FSYNC:-10} FULL=${FULL:-60} PROBE=on KMEM=${KMEM:-1}
NCPU=${NCPU:-3}; KMEM_NOTE=${KMEM_NOTE:-kmem=msg:on,irq:on}
sb() { bash "$B/stall-beacon.sh" "$@"; }
sbp() { PROBE=off bash "$B/stall-beacon.sh" "$@"; }      # the passive mode

if [ $DRY = 1 ]; then
  echo "DRY console-test: start; ${FIRST_S} s; status; idle to ${IDLE_S} s; hold ${HOLD_S} s; resume; pause ${PAUSE_S} s; cont; ${SETTLE_S} s; status; stop; passive: start; ${PASSIVE_S} s; status; stop"
  for c in start status hold resume pause cont status stop; do
    case $c in start|status|stop) sb --dry $c "$out";; *) sb --dry $c;; esac
  done
  for c in start status stop; do sbp --dry $c "$out/passive"; done
  exit 0
fi

mkdir -p "$out"; R=$out/console-test.txt
pass=0; fail=0
say() { echo "$(date '+%F %T') $*" | tee -a "$R"; }
ok() { pass=$((pass + 1)); say "PASS $*"; }
no() { fail=$((fail + 1)); say "FAIL $*"; }
stamp() { date '+%F %T'; }
lastn() { grep ' SB1 n=' "$out/beacon.log" | tail -1 | sed 's/.* SB1 n=\([0-9]*\) .*/\1/'; }
fsn() { awk -v n="$1" '$3 == "SB1" && $4 == "n=" n { for (i = 5; i <= NF; i++) if ($i ~ /^fs=/) { split(substr($i, 4), a, ":"); print a[1] } }' "$out/beacon.log" | tail -1; }
field() { echo "$1" | sed -n "s/.* $2 \([^ ]*\).*/\1/p"; }
secs() { echo "$1" | awk -F: '{ if (NF == 3) print $1 * 3600 + $2 * 60 + $3; else print $1 * 60 + $2 }'; }

say "START console-test: line every $INTERVAL s, fsync every $FSYNC s, full fsync every $FULL s; idle $IDLE_S, hold $HOLD_S, pause $PAUSE_S, settle $SETTLE_S"
sb start "$out" 2>&1 | tee -a "$R"
if ! grep -q 'PASS start' "$R"; then no "C1 the start"; sb stop "$out" >> "$R" 2>&1; say "END console-test: stopped at the start"; exit 1; fi
st=$(grep ' SB1 START ' "$out/beacon.log" | tail -1); nt=$(grep ' SB1 NOTE ' "$out/beacon.log" | tail -1)
if echo "$st" | grep -q " ncpu=$NCPU " && echo "$st" | grep -q ' probe=on ' && echo "$st" | grep -q " kmem=$KMEM " \
   && echo "$st" | grep -q ' lockfail=0 ' && echo "$st" | grep -q ' threads=11$' && echo "$nt" | grep -q -- "$KMEM_NOTE"; then
  ok "C1 start: $NCPU processors, the probe on, both helper threads, nothing unlocked, $KMEM_NOTE"
else no "C1 start: START or NOTE is not as expected: $(echo "$st" | cut -d' ' -f5-) / $(echo "$nt" | cut -d' ' -f5-)"; fi

sleep "$FIRST_S"; s1=$(sb status "$out" 2>&1 | grep 'beacon: pid'); t1=$(date +%s); say "status 1: $s1"
sleep $((IDLE_S > FIRST_S ? IDLE_S - FIRST_S : 0)); nA=$(lastn)
sb hold | tee -a "$R"; sleep "$HOLD_S"; nH=$(lastn); fsH1=$(fsn $((nA + 2))); fsH2=$(fsn "$nH")
sb resume | tee -a "$R"; sleep $((INTERVAL * 3 + FSYNC)); nR=$(lastn); fsR=$(fsn "$nR")
tP=$(stamp); sb pause | tee -a "$R"; sleep "$PAUSE_S"; sb cont | tee -a "$R"; sleep $((INTERVAL * 3 + 2)); tC=$(stamp)
sleep "$SETTLE_S"; s2=$(sb status "$out" 2>&1 | grep 'beacon: pid'); t2=$(date +%s); say "status 2: $s2"
sb stop "$out" 2>&1 | tee -a "$R"
sum=$(sb summary "$out" | head -1); say "summary: $sum"
val() { echo "$sum" | tr ' ' '\n' | sed -n "s/^$1=//p" | sed 's/(.*//'; }

# C2: the lines
want=$(( (IDLE_S + HOLD_S + SETTLE_S) / INTERVAL ))
late=$(awk '$3 == "SB1" && $4 ~ /^n=/ { for (i = 5; i <= NF; i++) if ($i ~ /^late=/ && substr($i, 6) + 0 >= 1000) print substr($i, 6) }' "$out/beacon.log" | tr '\n' ' ')
if [ "$(val lines)" -ge "$want" ] && [ "$(val lost)" = 0 ] && [ "$(val send_errors)" = 0 ] && [ "$(val late_1s)" = 1 ] \
   && [ "${late% }" -ge $(( (PAUSE_S - INTERVAL) * 1000 )) ] && [ "${late% }" -le $(( (PAUSE_S + INTERVAL) * 1000 )) ]; then
  ok "C2 lines: $(val lines) (at least $want), none lost, no send error, one late line (${late% } ms, the pause)"
else no "C2 lines: lines=$(val lines) (want at least $want) lost=$(val lost) send_errors=$(val send_errors) late lines: '${late% }'"; fi

# C3: the probe, and no alarm outside the pause
bad_out=$(awk -v a="$tP" -v b="$tC" '{ t = $1 " " $2 } $3 == "BEGIN" && $4 != "UWAIT" && (t < a || t > b) { print $4 } $3 == "DISKERR" { print "DISKERR" }' "$out/alerts.log" | sort | uniq -c | tr '\n' ' ')
bad_in=$(awk -v a="$tP" -v b="$tC" '{ t = $1 " " $2 } $3 == "BEGIN" && t >= a && t <= b && $4 != "SILENT" && $4 != "LATE" && $4 != "SAMPLER" && $4 != "UWAIT" { print $4 }' "$out/alerts.log" | sort | uniq -c | tr '\n' ' ')
if awk -v a="$(val fsync_max_ms)" -v b="$(val fullfsync_max_ms)" -v c="$(val in_flight_max_s)" 'BEGIN { exit !(a <= 1000 && b <= 3000 && c <= 5) }' \
   && [ "$(val fsyncs)" -ge 1 ] && [ "$(val fullfsyncs)" -ge 1 ] && [ -z "$bad_out" ] && [ -z "$bad_in" ]; then
  ok "C3 probe: $(val fsyncs) fsyncs, slowest $(val fsync_max_ms) ms; $(val fullfsyncs) full, slowest $(val fullfsync_max_ms) ms; in flight at most $(val in_flight_max_s) s; no alarm outside the pause"
else no "C3 probe: fsync_max_ms=$(val fsync_max_ms) fullfsync_max_ms=$(val fullfsync_max_ms) in_flight_max_s=$(val in_flight_max_s); alarms outside the pause: '${bad_out}' other alarms inside it: '${bad_in}'"; fi

# C4: every line whole
whole=$(awk -v k="$NCPU" '$3 == "SB1" && $4 ~ /^n=/ && substr($4, 3) + 0 >= 2 { t++; pc = ""; ki = ""; okk = 0
    for (i = 5; i <= NF; i++) { if ($i ~ /^pc=/) pc = substr($i, 4); if ($i ~ /^ki=/) ki = substr($i, 4) }
    if (/ vm=[0-9]/ && / ct=[0-9]/ && / sm=[0-9]/ && / fs=[0-9]/ && / ff=[0-9]/ && / load=[0-9]/ && / np=[0-9]/ && / dk=[0-9]+\/[0-9]+\/[0-9]+\/[0-9]+\/[0-9]+\/[0-9]+/ && / log=[0-9]/ \
        && split(pc, x, ",") == k && split(ki, y, ",") == k) w++ }
  END { print w + 0 "/" t + 0 }' "$out/beacon.log")
[ "${whole%/*}" = "${whole#*/}" ] && [ "${whole%/*}" -gt 0 ] && ok "C4 fields: $whole lines whole (memory, ticks, scan, probe, load, $NCPU processors' ticks and interrupts, processes, disk, log size)" \
  || no "C4 fields: only $whole lines whole"

# C5: the silent picture
nb=$(grep -c ' BEGIN SILENT' "$out/alerts.log"); np=$(grep -c 'SILENT for .*ping answers' "$out/alerts.log"); ne=$(grep -c ' END SILENT after' "$out/alerts.log")
[ "$nb" = 1 ] && [ "$np" -ge 1 ] && [ "$ne" = 1 ] && ok "C5 the pause: SILENT begun once, 'ping answers' $np times, SILENT ended: $(grep ' END SILENT' "$out/alerts.log" | cut -d' ' -f3-7)" \
  || no "C5 the pause: SILENT begun $nb, 'ping answers' $np, ended $ne"

# C6: the hold
nh=$(grep -c ' hold=1 ' "$out/beacon.log")
if [ "$nh" -ge $((HOLD_S / INTERVAL - 2)) ] && [ -n "$fsH1" ] && [ -n "$fsH2" ] && [ $((fsH2 - fsH1)) -le 1 ] && [ "${fsR:-0}" -gt "$fsH2" ]; then
  ok "C6 hold: $nh lines with hold=1, fsyncs $fsH1 to $fsH2 in the hold, $fsR after the resume"
else no "C6 hold: lines with hold=1: $nh; fsync counts '$fsH1' '$fsH2' '$fsR'"; fi

# C7: the cost
c1=$(secs "$(field "$s1" cpu)"); c2=$(secs "$(field "$s2" cpu)"); r1=$(field "$s1" rss_kb); r2=$(field "$s2" rss_kb)
p1=$(field "$s1" ports | tr -cd 0-9); p2=$(field "$s2" ports | tr -cd 0-9); h1=$(field "$s1" threads); h2=$(field "$s2" threads)
if awk -v c1="$c1" -v c2="$c2" -v d=$((t2 - t1)) -v r1="${r1:-x}" -v r2="${r2:-x}" -v p1="${p1:-x}" -v p2="${p2:-x}" -v h1="${h1:-x}" -v h2="${h2:-x}" \
     'BEGIN { exit !(c2 - c1 <= 0.01 * d && r2 + 0 <= r1 + 200 && r1 + 0 > 0 && p1 + 0 > 0 && p2 - p1 <= 2 && p1 - p2 <= 2 && h1 == 3 && h2 == 3) }'; then
  ok "C7 cost: $(awk -v a="$c1" -v b="$c2" -v d=$((t2 - t1)) 'BEGIN { printf "%.2f s of processor in %d s (%.2f %%)", b - a, d, 100 * (b - a) / d }'); memory $r1 to $r2 KiB; ports $p1 to $p2; 3 threads"
else no "C7 cost: cpu $c1 to $c2 s in $((t2 - t1)) s; memory '$r1' to '$r2' KiB; ports '$p1' to '$p2'; threads '$h1' '$h2'"; fi

# C8: the stop
grep -q 'PASS stop' "$R" && ok "C8 stop: ended on SIGTERM, END line, nothing left" || no "C8 stop"

# C9: the passive mode: the line without a probe thread, a probe file or a write of its own
po=$out/passive
sbp start "$po" 2>&1 | tee -a "$R"
if [ "$(grep -c 'PASS start' "$R")" = 2 ]; then
  sleep "$PASSIVE_S"; s3=$(sbp status "$po" 2>&1 | grep 'beacon: pid'); say "status 3 (passive): $s3"
  sbp stop "$po" 2>&1 | tee -a "$R"
  pst=$(grep ' SB1 START ' "$po/beacon.log" | tail -1); psum=$(sbp summary "$po" | head -1)
  pl=$(grep -c ' SB1 n=' "$po/beacon.log"); pf=$(grep ' SB1 n=' "$po/beacon.log" | grep -vc ' fs=off ff=off ')
  pa=$(awk '$3 == "BEGIN" && $4 != "UWAIT" { print $4 }' "$po/alerts.log" 2> /dev/null | sort | uniq -c | tr '\n' ' ')
  if echo "$pst" | grep -q ' probe=off ' && echo "$pst" | grep -q ' lockfail=0 ' && echo "$pst" | grep -q ' threads=10$' \
     && [ "$pl" -ge $((PASSIVE_S / INTERVAL - 1)) ] && [ "$pf" = 0 ] && echo "$psum" | grep -q ' lost=0 ' && echo "$psum" | grep -q ' send_errors=0 ' \
     && [ "$(field "$s3" probe_file)" = no ] && [ "$(field "$s3" threads)" = 2 ] && [ -z "$pa" ] && [ "$(grep -c 'PASS stop' "$R")" = 2 ]; then
    ok "C9 passive: $pl lines in $PASSIVE_S s, none lost, no probe thread (2 threads), no probe file, no alarm, the stop clean"
  else no "C9 passive: START '$(echo "$pst" | cut -d' ' -f5-)'; lines $pl (want at least $((PASSIVE_S / INTERVAL - 1))), with a probe field $pf; status '$s3'; alarms '$pa'; $psum"; fi
else no "C9 passive: the start"; sbp stop "$po" >> "$R" 2>&1; fi

say "recorded: $(grep -c ' BEGIN UWAIT' "$out/alerts.log") UWAIT alarms; kernel lines $(grep -c . "$out/kernel.log" 2> /dev/null); first and last line's interrupts: $(grep ' SB1 n=' "$out/beacon.log" | sed -n '3p;$p' | sed 's/.* ki=\([^ ]*\).*/\1/' | tr '\n' ' ')"
say "END console-test: $pass PASS, $fail FAIL"
[ $fail = 0 ]
