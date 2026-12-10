#!/bin/sh
# fork-storm.sh OUT [MINUTES] [PERIOD_S] [N] (Xbox side; platform, 2026-12-10, docs/platform-log.md "fork-storm
# trials"): every PERIOD_S seconds (default 2) forks N (default 6) perl processes at once, each computing about
# 0.3 s and exiting: the load loop's six perls of R3's stop, 30 times a minute instead of once. A line before
# each burst and one after it, each followed by sync, so the disk and the PC's live copy name the last burst.
# Run by smp6r-run.sh with LOAD=fork-storm.sh (smp6r-run-storm.patch) in place of smp6r-load.sh.
out=${1:?usage: fork-storm.sh OUT [MINUTES] [PERIOD_S] [N]}; min=${2:-20}; per=${3:-2}; n=${4:-6}
end=$(( $(date +%s) + min * 60 )); b=0
while [ $(date +%s) -lt $end ]; do
  b=$((b + 1)); t0=$(date +%s)
  echo "$(date +%T) B$b fork $n" >> "$out"; sync
  i=0
  while [ $i -lt $n ]; do i=$((i + 1)); perl -e '$x = 0; $x += $_ for 1..300000' & done
  wait
  echo "$(date +%T) B$b done" >> "$out"; sync
  s=$(( per - ($(date +%s) - t0) )); [ $s -gt 0 ] && sleep $s
done
echo "$(date +%T) STORM END $b bursts" >> "$out"; sync
