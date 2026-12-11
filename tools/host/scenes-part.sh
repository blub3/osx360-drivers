#!/bin/bash
# scenes-part.sh: the "part" run (2026-12-11): queue 44's cap run (scenes-cap.sh: cap 1500000, the wide settle band, r7's
# window-check settle-wide and ws-scene) with GLD r9 (built from 1a9a9b3, G5 ~/osx360-build/gpu/r9-out) and the words "quick"
# (decision 24) and "part" added: the texture cache hashes and writes only the tiles an update draws from. A/B against queue 44
# (the same cap and checks, r6 without quick and part). Criteria: plan log, entries 2026-12-11 07:50 and 07:51 (run 2 of 2, decision 26). Then the splits, the
# slow-region lines and the cache's part line. Needs b22 loaded by tools/host/b22-run.sh on this boot and the desk claimed.
# Changes /System/Library/Extensions (ws-g3.sh's plug-in and GLD): the last thing on its boot, then put the folder's time back.
# Dry run: scenes-part.sh --dry.
set -u
dry=(); [ "${1:-}" != --dry ] || { dry=(--dry); shift; }   # --dry: ws-g3.sh's dry run, no SSH to the Xbox or the G5
here=$(cd "$(dirname "$0")/../.." && pwd); out=${1:-../gpu-work/scenes-part}   # relative, as b22-ws.sh
cd "$here" || exit 1
tools/host/ws-g3.sh "${dry[@]}" --g3d --direct 1500000 --drive osx360-build/tools-out/b17gld/desk-drive 2afbc8c321fa5c5e6aa1a86a63e549d7 \
  --scenes 3 --small-scene osx360-build/gpu/r7-out/ws-scene \
  --wide-check osx360-build/gpu/r7-out/window-check 13051a3baaf5da1d46f9a52689e88b8b osx360-build/gpu/r9-out/GLDriverXenos-direct \
  d600ec6a08c275e8ea248825c727de4a 'direct 2147483647 1500000 1 paced cache lazy private pictures alphazero texlog stagetime reuse quick part' \
  2b786aec6763345e1e13cecca0a19d36 osx360-build/tools-out/null2d/XenosNull2D.plugin 9ebd189035ec3f384871720f9d1a2270 \
  0b77ad813c20a1e34ebd4e620e8383c0 6afc56807484b62dd057cccc3a2615b1 "$out"
status=$?
[ ${#dry[@]} = 0 ] && [ -d "$out" ] && { python3 -I tools/gpu/scene-split.py "$out"; python3 -I tools/gpu/stage-split.py "$out"; python3 -I tools/gpu/cap-split.py "$out"/xenos-display.*.log;
  echo "slow-region lines (new region, try dropped, try kept, latch):"; cat "$out"/xenos-display.*.log | grep -c "left to WindowServer (slow region"
  cat "$out"/xenos-display.*.log | grep -c "region dropped"; cat "$out"/xenos-display.*.log | grep -c "region kept"; cat "$out"/xenos-display.*.log | grep -c "slow-CPU latch"
  grep -h "quick (decision 24)\|display: part:" "$out"/xenos-display.*.log | head -2
  grep -h "texture cache part:\|texture cache at a give-up" "$out"/xenos-display.*.log | tail -2; } | tee "$out/scene-split.txt"
exit $status
