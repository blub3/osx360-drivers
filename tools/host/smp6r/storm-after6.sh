#!/bin/sh
# storm-after6.sh OUT [MIN] (Xbox side; platform, 2026-12-11, for hw24's night with six): storm-after.sh waiting for six
# processors instead of three (at most 600 s), then "SIX UP" and fork-storm.sh. The processors start on a quiet system.
out=${1:?usage: storm-after6.sh OUT [MIN]}; min=${2:-20}; w=0
while [ "$(sysctl -n hw.availcpu)" -lt 6 ]; do
  w=$((w + 1)); [ $w -gt 600 ] && { echo "$(date +%T) NO SIX after 600 s: no storm" >> "$out"; sync; exit 1; }
  sleep 1; done
echo "$(date +%T) SIX UP: the storm starts" >> "$out"; sync
exec sh fork-storm.sh "$out" "$min"
