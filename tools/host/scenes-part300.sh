#!/bin/bash
# scenes-part300.sh: decision 26, run 1 of 2 (2026-12-11): scenes-quick.sh (queue 46: cap 300000, "reuse quick", the old
# settle band) with GLD r9 (built from 1a9a9b3, G5 ~/osx360-build/gpu/r9-out) and the word "part" added, so only "part"
# differs from queue 46. Run 2 is scenes-part.sh (cap 1500000), only if this run passes its correctness criteria. Criteria:
# plan log, entry 2026-12-11 07:51. Needs b22 loaded by tools/host/b22-run.sh on this boot and the desk claimed. Changes
# /System/Library/Extensions (ws-g3.sh's plug-in and GLD): put the folder's time back after the last run of the boot.
# Dry run: scenes-part300.sh --dry.
set -u
dry=(); [ "${1:-}" != --dry ] || { dry=(--dry); shift; }   # --dry: ws-g3.sh's dry run, no SSH to the Xbox or the G5
here=$(cd "$(dirname "$0")/../.." && pwd); out=${1:-../gpu-work/scenes-part300}   # relative, as b22-ws.sh
cd "$here" || exit 1
tools/host/ws-g3.sh "${dry[@]}" --g3d --direct 300000 --drive osx360-build/tools-out/b17gld/desk-drive 2afbc8c321fa5c5e6aa1a86a63e549d7 \
  --scenes 3 --small-scene osx360-build/tools-out/b07pic2/ws-scene osx360-build/gpu/r9-out/GLDriverXenos-direct \
  d600ec6a08c275e8ea248825c727de4a 'direct 2147483647 300000 1 paced cache lazy private pictures alphazero texlog stagetime reuse quick part' \
  2b786aec6763345e1e13cecca0a19d36 osx360-build/tools-out/null2d/XenosNull2D.plugin 9ebd189035ec3f384871720f9d1a2270 \
  0b77ad813c20a1e34ebd4e620e8383c0 1607c9e7d4bd3661bca43e9f8e9c1a8f "$out"
status=$?
[ ${#dry[@]} = 0 ] && [ -d "$out" ] && { python3 -I tools/gpu/scene-split.py "$out"; python3 -I tools/gpu/stage-split.py "$out"; python3 -I tools/gpu/cap-split.py "$out"/xenos-display.*.log;
  echo "slow-region lines (new region, try dropped, try kept, latch):"; cat "$out"/xenos-display.*.log | grep -c "left to WindowServer (slow region"
  cat "$out"/xenos-display.*.log | grep -c "region dropped"; cat "$out"/xenos-display.*.log | grep -c "region kept"; cat "$out"/xenos-display.*.log | grep -c "slow-CPU latch"
  grep -h "quick (decision 24)\|display: part:" "$out"/xenos-display.*.log | head -2
  grep -h "texture cache part:\|texture cache at a give-up" "$out"/xenos-display.*.log | tail -2; } | tee "$out/scene-split.txt"
exit $status
