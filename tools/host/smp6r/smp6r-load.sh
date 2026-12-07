#!/bin/sh
# smp6r-load.sh OUT [MINUTES]: runs ON THE XBOX as the normal user. Every 60 s one perl loop
# alone, then six at once (uptime6.sh's load, without its Ethernet transfer). A line before and
# after each cycle, synced, so a hang's record says whether the loops were running.
out=${1:?usage: smp6r-load.sh OUT [MINUTES]}; min=${2:-75}
end=$(( $(date +%s) + min * 60 )); m=0
w() { perl -MTime::HiRes=time -e 'my $s=time; my $x=0; $x+=$_ for 1..2500000; printf q{%.2f}, time-$s'; }
while [ $(date +%s) -lt $end ]; do
  t0=$(date +%s); m=$((m+1))
  echo "$(date +%T) L$m begin" >> "$out"; sync
  one=$(w)
  for i in 1 2 3 4 5 6; do w > /tmp/osx360-smp6r-$i.txt & done; wait
  six=$(for i in 1 2 3 4 5 6; do cat /tmp/osx360-smp6r-$i.txt; echo; done | sort -n | tr '\n' ' ')
  echo "$(date +%T) L$m one=$one six=$six" >> "$out"; sync
  s=$((60 - ($(date +%s) - t0))); [ $s -gt 0 ] && sleep $s
done
rm -f /tmp/osx360-smp6r-*.txt
echo "$(date +%T) LOAD END $m cycles" >> "$out"; sync
