#!/bin/bash
# scenes-cap.sh: decision 22's cap run: scenes-ru.sh (GLD r6, "reuse") with the pixel cap 1500000 instead of 300000, in --direct
# and in the limits line (the cap is the limits line's pixel number; the GLD is r6). The window check and the scene settle with
# the wide band (r7's window-check settle-wide and ws-scene --tiny-settle-wide, built from c496dc2; tools/gpu/settle-band.h),
# since the old band (460,800 px) is under the cap. Criteria: plan log, entry 2026-12-10 05:29. Dry run: scenes-cap.sh --dry.
# Below, scenes-ru.sh's own description: decision 21's reuse run: scenes-st.sh with GLD r6 and the
# word "reuse" added (evicted GPU storage pooled and reused). Criteria: plan log, entry 2026-12-09 07:52. Then tools/gpu/stage-split.py.
# Below, scenes-st.sh's own description: the staging split run: scenes-r1.sh with GLD r5 and the
# word "stagetime" added (each paced update logs "staged parts: hash, write, alloc, free, arena"); "doubles" stays off (no gain,
# plan log 2026-12-07 22:11). Measurement run; criteria: plan log, the stagetime entry. Below, scenes-b22.sh's own description:
# scenes-b22.sh: A-02/B-10's scene run in composite mode (decision 14, 2026-12-07): b22-ws.sh's command with only --scenes 3
# added, so A-02's scenes 1 to 9 are played three times each (scene 9 once unrecorded first) and window-bench moves after
# them, instead of the five minutes of desk-use.txt. Needs b22 loaded by tools/host/b22-run.sh on this boot and the desk
# claimed. Criteria: plan log, entry "scene run prepared" (2026-12-07). Judge with tools/gpu/scene-split.py RESULT_DIR.
# Changes /System/Library/Extensions (ws-g3.sh's plug-in and GLD): the last thing on its boot, then put the folder's time back.
set -u
dry=(); [ "${1:-}" != --dry ] || { dry=(--dry); shift; }   # --dry: ws-g3.sh's dry run, no SSH to the Xbox or the G5
here=$(cd "$(dirname "$0")/../.." && pwd); out=${1:-../gpu-work/scenes-cap}   # relative, as b22-ws.sh
cd "$here" || exit 1
tools/host/ws-g3.sh "${dry[@]}" --g3d --direct 1500000 --drive osx360-build/tools-out/b17gld/desk-drive 2afbc8c321fa5c5e6aa1a86a63e549d7 \
  --scenes 3 --small-scene osx360-build/gpu/r7-out/ws-scene \
  --wide-check osx360-build/gpu/r7-out/window-check 13051a3baaf5da1d46f9a52689e88b8b osx360-build/gpu/r6-out/GLDriverXenos-direct \
  a280700ad1e4d9c76787eace369fd370 'direct 2147483647 1500000 1 paced cache lazy private pictures alphazero texlog stagetime reuse' \
  2b786aec6763345e1e13cecca0a19d36 osx360-build/tools-out/null2d/XenosNull2D.plugin 9ebd189035ec3f384871720f9d1a2270 \
  0b77ad813c20a1e34ebd4e620e8383c0 6afc56807484b62dd057cccc3a2615b1 "$out"
status=$?
[ ${#dry[@]} = 0 ] && [ -d "$out" ] && { python3 -I tools/gpu/scene-split.py "$out"; python3 -I tools/gpu/stage-split.py "$out"; python3 -I tools/gpu/cap-split.py "$out"/xenos-display.*.log; } | tee "$out/scene-split.txt"
exit $status
