#!/bin/bash
# b23-ws.sh: b22-ws.sh (queue entry 33's driven WindowServer run) for b23 (decision 31): the same GLD, plug-in and
# criteria; only XenosGPU differs. Made from b22-ws.sh by name only. Below, b22-ws.sh's own words: the driven run of queue 33, on the boot where b23-run.sh loaded b23, as b21-ws3 (2026-12-07
# 10:47) with only the GLD changed: b17 (a334344: a stale check overtaken by a give-up no longer switches the lazy path off).
# Criteria: plan log, b21-ws3's (entry of 10:46) with criterion 1 as written at 11:05 (refused for a wrong pixel at most 1;
# "too few" counted only) and the quarter recorded, not judged. Changes /System/Library/Extensions: the last thing on its boot.
set -u
here=$(cd "$(dirname "$0")/../.." && pwd); out=../gpu-work/b23-ws   # relative, as b21-ws3 ran
cd "$here" || exit 1
tools/host/ws-g3.sh --g3d --direct 300000 --drive osx360-build/tools-out/b17gld/desk-drive 2afbc8c321fa5c5e6aa1a86a63e549d7 \
  --small-scene osx360-build/tools-out/b07pic2/ws-scene osx360-build/tools-out/b17gld/GLDriverXenos-direct \
  610f58e18eb8af02ce11b8f680694764 'direct 2147483647 300000 1 paced cache lazy private pictures' \
  2b786aec6763345e1e13cecca0a19d36 osx360-build/tools-out/null2d/XenosNull2D.plugin 9ebd189035ec3f384871720f9d1a2270 \
  0b77ad813c20a1e34ebd4e620e8383c0 1607c9e7d4bd3661bca43e9f8e9c1a8f "$out"
