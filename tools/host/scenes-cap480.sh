#!/bin/bash
# scenes-cap480.sh: decision 27 (a), 2026-12-11: the cap that leaves large window moves to the software path. Queue 49's run 2
# (scenes-part.sh: the wide settle band, r7's window-check settle-wide and ws-scene) with the cap 480000 instead of 1500000 and
# GLD r8 (a36b1687..., "reuse quick"; no "part", which skips nothing: plan log 2026-12-11 08:50). From queue 49 run 2's own
# updates: every window-bench move of the 800 x 600 and 1200 x 900 windows is 497,600 pixels or more, and 95.6 % of the scenes'
# updates stay fully on the GPU under 480,000. Criteria and the prediction: plan log, entry 2026-12-11 08:56.
# Needs b22 loaded by tools/host/b22-run.sh on this boot and the desk claimed. Changes /System/Library/Extensions (ws-g3.sh's
# plug-in and GLD): put the folder's time back after the last run of the boot. Dry run: scenes-cap480.sh --dry.
set -u
dry=(); [ "${1:-}" != --dry ] || { dry=(--dry); shift; }   # --dry: ws-g3.sh's dry run, no SSH to the Xbox or the G5
here=$(cd "$(dirname "$0")/../.." && pwd); out=${1:-../gpu-work/scenes-cap480}   # relative, as b22-ws.sh
cd "$here" || exit 1
tools/host/ws-g3.sh "${dry[@]}" --g3d --direct 480000 --drive osx360-build/tools-out/b17gld/desk-drive 2afbc8c321fa5c5e6aa1a86a63e549d7 \
  --scenes 3 --small-scene osx360-build/gpu/r7-out/ws-scene \
  --wide-check osx360-build/gpu/r7-out/window-check 13051a3baaf5da1d46f9a52689e88b8b osx360-build/gpu/r8-out/GLDriverXenos-direct \
  a36b1687d0f3b0d2502921d3526ecbdc 'direct 2147483647 480000 1 paced cache lazy private pictures alphazero texlog stagetime reuse quick' \
  2b786aec6763345e1e13cecca0a19d36 osx360-build/tools-out/null2d/XenosNull2D.plugin 9ebd189035ec3f384871720f9d1a2270 \
  0b77ad813c20a1e34ebd4e620e8383c0 6afc56807484b62dd057cccc3a2615b1 "$out"
status=$?
[ ${#dry[@]} = 0 ] && [ -d "$out" ] && { python3 -I tools/gpu/scene-split.py "$out"; python3 -I tools/gpu/stage-split.py "$out"; python3 -I tools/gpu/cap-split.py "$out"/xenos-display.*.log;
  echo "slow-region lines (new region, try dropped, try kept, latch):"; cat "$out"/xenos-display.*.log | grep -c "left to WindowServer (slow region"
  cat "$out"/xenos-display.*.log | grep -c "region dropped"; cat "$out"/xenos-display.*.log | grep -c "region kept"; cat "$out"/xenos-display.*.log | grep -c "slow-CPU latch"
  grep -h "quick (decision 24)" "$out"/xenos-display.*.log | head -1; } | tee "$out/scene-split.txt"
exit $status
