#!/bin/sh
# storm-after5.sh OUT [MIN] (Xbox side; platform, 2026-12-11, for five on hw23 at night): storm-after.sh waiting for five
# processors instead of three (at most 600 s), then "FIVE UP" and fork-storm.sh. The processors start on a quiet system.
out=${1:?usage: storm-after5.sh OUT [MIN]}; min=${2:-20}; w=0
while [ "$(sysctl -n hw.availcpu)" -lt 5 ]; do
  w=$((w + 1)); [ $w -gt 600 ] && { echo "$(date +%T) NO FIVE after 600 s: no storm" >> "$out"; sync; exit 1; }
  sleep 1; done
echo "$(date +%T) FIVE UP: the storm starts" >> "$out"; sync
exec sh fork-storm.sh "$out" "$min"
