#!/bin/sh
# Decision 103 (2026-12-28): test-raster's three passes on this computer (Linux, gcc), from a source tree, as make-gld.sh runs
# them on the G5: plain, XR_STREAMS=1, XR_STREAMS=1 XR_SPLIT=600; all three at once. A logic check beside the G5's passes,
# never instead of them for a merge.   host-raster.sh SOURCE_DIR OUTPUT_DIR
set -e
s=$1; o=$2
[ -f "$s/XenosGLD/test/test-raster.c" ] && [ -n "$o" ] || { echo "usage: host-raster.sh SOURCE_DIR OUTPUT_DIR"; exit 2; }
mkdir -p "$o"
g=$(cd "$s" && git rev-parse --short HEAD 2>/dev/null || echo "not a git tree")
cc="gcc -std=c99 -O2 -w -I $s/XenosGLD/src -I $s/libxenos -I $s/XenosGPU/src -I $s/tools/gpu"
$cc -o "$o/test-raster" "$s/XenosGLD/test/test-raster.c" \
  "$s/XenosGLD/src/xenos_raster.c" "$s/XenosGLD/src/xenos_texture.c" "$s/XenosGLD/src/xenos_texture_place.c" "$s/XenosGLD/src/xenos_fragment.c" \
  "$s/XenosGLD/src/xenos_gld_state.c" "$s/libxenos/xenos_bands.c" "$s/libxenos/xenos_band_tests.c" "$s/libxenos/xenos_cmd.c" \
  "$s/libxenos/xenos_state.c" "$s/libxenos/xenos_shader.c" "$s/libxenos/xenos_vertex_tests.c" "$s/libxenos/xenos_edram.c" \
  "$s/XenosGPU/src/XenosCommandCheck.c" -lm
echo "host test-raster built from $g at $(date +%H:%M:%S)"
"$o/test-raster" > "$o/raster-1.txt" 2>&1 && echo 0 > "$o/raster-1.rc" || echo 1 > "$o/raster-1.rc" &
XR_STREAMS=1 "$o/test-raster" > "$o/raster-2.txt" 2>&1 && echo 0 > "$o/raster-2.rc" || echo 1 > "$o/raster-2.rc" &
XR_STREAMS=1 XR_SPLIT=600 "$o/test-raster" > "$o/raster-3.txt" 2>&1 && echo 0 > "$o/raster-3.rc" || echo 1 > "$o/raster-3.rc" &
wait
bad=0
for k in 1 2 3; do
  echo "pass $k: $(tail -1 "$o/raster-$k.txt")"
  [ "$(cat "$o/raster-$k.rc")" = 0 ] && tail -1 "$o/raster-$k.txt" | grep -q "^test-raster: PASS" || bad=1
done
[ $bad = 0 ] && echo "host test-raster: PASS, three passes ($(date +%H:%M:%S))" || { echo "host test-raster: FAIL"; exit 1; }
