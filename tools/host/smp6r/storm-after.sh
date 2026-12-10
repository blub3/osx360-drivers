#!/bin/sh
# storm-after.sh OUT [MIN] (Xbox side; platform, 2026-12-10, T5 on hw19): the load for smp6r-run.sh (LOAD=storm-after.sh)
# that waits until three processors run (at most 600 s), writes "THREE UP", then runs fork-storm.sh. So the processors
# start on a quiet system and the storm starts with three.
out=${1:?usage: storm-after.sh OUT [MIN]}; min=${2:-20}; w=0
while [ "$(sysctl -n hw.availcpu)" -lt 3 ]; do
  w=$((w + 1)); [ $w -gt 600 ] && { echo "$(date +%T) NO THREE after 600 s: no storm" >> "$out"; sync; exit 1; }
  sleep 1; done
echo "$(date +%T) THREE UP: the storm starts" >> "$out"; sync
exec sh fork-storm.sh "$out" "$min"
