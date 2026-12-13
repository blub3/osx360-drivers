#!/bin/sh
# storm-after5d.sh OUT [MIN] (Xbox side; platform, 2026-12-13, for I1: the device interrupts moved off core 0):
# storm-after5.sh, and after "FIVE UP" it waits for the PC's word in this folder: devirq.go starts fork-storm.sh,
# devirq.nogo (or 1200 s without either) ends it without a storm. The PC writes devirq.go only after the move (D1)
# and the health check (D2) passed, so a dead network or a refused move shows before any load.
out=${1:?usage: storm-after5d.sh OUT [MIN]}; min=${2:-20}; w=0
rm -f devirq.go devirq.nogo
while [ "$(sysctl -n hw.availcpu)" -lt 5 ]; do
  w=$((w + 1)); [ $w -gt 600 ] && { echo "$(date +%T) NO FIVE after 600 s: no storm" >> "$out"; sync; exit 1; }
  sleep 1; done
echo "$(date +%T) FIVE UP: the storm waits for devirq.go (D1, D2)" >> "$out"; sync
w=0
while [ ! -f devirq.go ]; do
  [ -f devirq.nogo ] && { echo "$(date +%T) NO GO (devirq.nogo): no storm" >> "$out"; sync; exit 1; }
  w=$((w + 1)); [ $w -gt 1200 ] && { echo "$(date +%T) NO GO after 1200 s: no storm" >> "$out"; sync; exit 1; }
  sleep 1; done
echo "$(date +%T) GO: the storm starts" >> "$out"; sync
exec sh fork-storm.sh "$out" "$min"
