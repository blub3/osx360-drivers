#!/bin/bash
# scenes-r2.sh: decision 16's optional second scene run: scenes-r1.sh with GLD r4 (routes 1, 2 and 3: limits words "alphazero",
# "texlog" and "doubles"; built from 42298ea, G5 ~/osx360-build/gpu/r4-out). Run it only after tools/gpu/copy-check printed PASS
# on the Xbox on the same boot (decision 16, term (c)), and after scenes-r1.sh, on the same boot. Criteria: plan log, entries
# 19:48, 20:20 and the route 2 entry. Below, scenes-b22.sh's own description:
# scenes-b22.sh: A-02/B-10's scene run in composite mode (decision 14, 2026-12-07): b22-ws.sh's command with only --scenes 3
# added, so A-02's scenes 1 to 9 are played three times each (scene 9 once unrecorded first) and window-bench moves after
# them, instead of the five minutes of desk-use.txt. Needs b22 loaded by tools/host/b22-run.sh on this boot and the desk
# claimed. Criteria: plan log, entry "scene run prepared" (2026-12-07). Judge with tools/gpu/scene-split.py RESULT_DIR.
# Changes /System/Library/Extensions (ws-g3.sh's plug-in and GLD): the last thing on its boot, then put the folder's time back.
set -u
here=$(cd "$(dirname "$0")/../.." && pwd); out=${1:-../gpu-work/scenes-r2}   # relative, as b22-ws.sh
cd "$here" || exit 1
tools/host/ws-g3.sh --g3d --direct 300000 --drive osx360-build/tools-out/b17gld/desk-drive 2afbc8c321fa5c5e6aa1a86a63e549d7 \
  --scenes 3 --small-scene osx360-build/tools-out/b07pic2/ws-scene osx360-build/gpu/r4-out/GLDriverXenos-direct \
  1a3435c1bac8b68c00ac0bf31fa72966 'direct 2147483647 300000 1 paced cache lazy private pictures alphazero texlog doubles' \
  2b786aec6763345e1e13cecca0a19d36 osx360-build/tools-out/null2d/XenosNull2D.plugin 9ebd189035ec3f384871720f9d1a2270 \
  0b77ad813c20a1e34ebd4e620e8383c0 1607c9e7d4bd3661bca43e9f8e9c1a8f "$out"
status=$?
[ -d "$out" ] && python3 -I tools/gpu/scene-split.py "$out" | tee "$out/scene-split.txt"
exit $status
