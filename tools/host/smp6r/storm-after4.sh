#!/bin/sh
# storm-after4.sh OUT [MIN] (Xbox side; platform, 2026-12-11, for four on hw23: E1 and E2): storm-after.sh waiting for four
# processors instead of three (at most 600 s), then "FIVE UP" and fork-storm.sh. The processors start on a quiet system.
out=${1:?usage: storm-after4.sh OUT [MIN]}; min=${2:-20}; w=0
while [ "$(sysctl -n hw.availcpu)" -lt 4 ]; do
  w=$((w + 1)); [ $w -gt 600 ] && { echo "$(date +%T) NO FOUR after 600 s: no storm" >> "$out"; sync; exit 1; }
  sleep 1; done
echo "$(date +%T) FOUR UP: the storm starts" >> "$out"; sync
exec sh fork-storm.sh "$out" "$min"
