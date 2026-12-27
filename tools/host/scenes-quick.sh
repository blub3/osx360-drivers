#!/bin/bash
# scenes-quick.sh: decision 24's run: scenes-ru.sh (queue 42: cap 300000, "reuse", the old settle band) with GLD r8 (built from
# 9d99f30, G5 ~/osx360-build/gpu/r8-out) and the word "quick" added: a new slow region's next update is its try (plan log,
# entry 2026-12-10 18:51). Criteria: that entry. Then the splits and the slow-region lines. Dry run: scenes-quick.sh --dry.
# Below, scenes-ru.sh's own description: decision 21's reuse run: scenes-st.sh with GLD r6 and the
# word "reuse" added (evicted GPU storage pooled and reused). Criteria: plan log, entry 2026-12-09 07:52. Then tools/gpu/stage-split.py.
# scenes-b22.sh: A-02/B-10's scene run in composite mode (decision 14, 2026-12-07): b22-ws.sh's command with only --scenes 3
# added, so A-02's scenes 1 to 9 are played three times each (scene 9 once unrecorded first) and window-bench moves after
# them. Needs b22 loaded by tools/host/b22-run.sh on this boot and the desk claimed. Judge with tools/gpu/scene-split.py.
# Changes /System/Library/Extensions (ws-g3.sh's plug-in and GLD): the last thing on its boot, then put the folder's time back.
set -u
dry=(); [ "${1:-}" != --dry ] || { dry=(--dry); shift; }   # --dry: ws-g3.sh's dry run, no SSH to the Xbox or the G5
here=$(cd "$(dirname "$0")/../.." && pwd); out=${1:-../gpu-work/scenes-quick}   # relative, as b22-ws.sh
cd "$here" || exit 1
tools/host/ws-g3.sh "${dry[@]}" --g3d --direct 300000 --drive osx360-build/tools-out/b17gld/desk-drive 2afbc8c321fa5c5e6aa1a86a63e549d7 \
  --scenes 3 --small-scene osx360-build/tools-out/b07pic2/ws-scene osx360-build/gpu/r8-out/GLDriverXenos-direct \
  a36b1687d0f3b0d2502921d3526ecbdc 'direct 2147483647 300000 1 paced cache lazy private pictures alphazero texlog stagetime reuse quick' \
  2b786aec6763345e1e13cecca0a19d36 osx360-build/tools-out/null2d/XenosNull2D.plugin 9ebd189035ec3f384871720f9d1a2270 \
  0b77ad813c20a1e34ebd4e620e8383c0 1607c9e7d4bd3661bca43e9f8e9c1a8f "$out"
status=$?
[ ${#dry[@]} = 0 ] && [ -d "$out" ] && { python3 -I tools/gpu/scene-split.py "$out"; python3 -I tools/gpu/stage-split.py "$out"; python3 -I tools/gpu/cap-split.py "$out"/xenos-display.*.log;
  echo "slow-region lines (new region, try dropped, try kept, latch):"; cat "$out"/xenos-display.*.log | grep -c "left to WindowServer (slow region"
  cat "$out"/xenos-display.*.log | grep -c "region dropped"; cat "$out"/xenos-display.*.log | grep -c "region kept"; cat "$out"/xenos-display.*.log | grep -c "slow-CPU latch"
  grep -h "quick (decision 24)" "$out"/xenos-display.*.log | head -1; } | tee "$out/scene-split.txt"
exit $status
