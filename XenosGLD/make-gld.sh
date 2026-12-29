#!/bin/sh
# Build the logging GLD and its tests with the G5's gcc.   make-gld.sh SOURCE_DIR OUTPUT_DIR [STOCK_GLDRIVER]
# Nothing is installed or loaded into OpenGL: the tests link the GLD's objects and use a fake renderer.
#
# The WindowServer GLD builds (GLDriverXenos-*), roadmap A-01 (2026-12-04):
#   check          CHECK MODE, the referee: the readback path of step 4.3 ("GPU alone", lazy CPU path, cached readback), frozen
#                  at the tag gpu-check-mode-1. The same flags and objects as alonews; every change to composition must
#                  still pass with it. Never changed except to keep it building.
#   alonews        the same as check (kept under its old name for the scripts and the log)
#   direct         the same as check; B-03's direct mode when the limits file says "direct" (XenosGPU b01, XenosGPUScreen)
#   alonewsfilter  alonews with the C3 shader filter on (C3 stopped by the owner, D-03; kept, not run)
#   alonepretend   the pretend build of step 4.3 (a program instead of WindowServer, cpu-probe)
#   live-scanout, live-pair, live-repeat   G4e to G4g, behind XenosGPU test keys
#   ws, pretend    the hybrid builds of step 4.2 (a dead end, kept for its tests)
set -e
# The pretend variants (g3-0, alonepretend) name files in the Xbox user's home folder at compile time. XBOX_HOME is that folder;
# by default the home folder of the account that builds (the G5's account has the same name as the Xbox's).
XBOX_HOME=${XBOX_HOME:-$HOME}
src=$1/XenosGLD; out=$2; stockfile=$3
[ -f "$src/exports.txt" ] && [ -n "$out" ] || { echo "usage: make-gld.sh SOURCE_DIR OUTPUT_DIR [STOCK_GLDRIVER]"; exit 2; }
rm -rf "$out"; mkdir -p "$out/t" "$out/log"
sdk="-arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk"
cc="gcc $sdk -std=c99 -Wall -Wextra -O2"
# Decision 132 (2026-12-29, for the side builds on the Leopard VM, whose one emulated processor spends most of a build in
# the tests): MAKE_GLD_TESTS=none builds every product and tool with the same command lines and builds and runs none of the
# tests. A compile or link whose output (-o) is under $out/t, the tests' folder, is not run: an object or a test bundle there
# is left empty, and an executable there becomes a stub that prints "NAME: NOT RUN (MAKE_GLD_TESTS=none)". No product links
# anything from $out/t. Such a build is a side build only (decision 129): its products count when a full build of the same
# commit gives the same md5s.
if [ "${MAKE_GLD_TESTS:-}" = none ]; then
  [ "${MAKE_GLD_RASTER:-}" = side ] && { echo "make-gld.sh: MAKE_GLD_TESTS=none and MAKE_GLD_RASTER=side do not go together"; exit 2; }
  gcc() {
    gcc_o=; gcc_prev=
    for gcc_a in "$@"; do [ "$gcc_prev" = -o ] && gcc_o=$gcc_a; gcc_prev=$gcc_a; done
    case $gcc_o in
      "$out"/t/*.o|"$out"/t/fake|"$out"/t/lacking) : > "$gcc_o";;
      "$out"/t/*) printf '#!/bin/sh\necho "%s: NOT RUN (MAKE_GLD_TESTS=none)"\n' "${gcc_o##*/}" > "$gcc_o"; chmod 755 "$gcc_o";;
      *) command gcc "$@";;
    esac
  }
  echo "tests: NOT RUN (MAKE_GLD_TESTS=none): the products and tools only"
elif [ -n "${MAKE_GLD_TESTS:-}" ]; then echo "make-gld.sh: MAKE_GLD_TESTS is none or unset"; exit 2
fi
name=GLDriverXenosLog
bundle="$out/$name.bundle/Contents"
mkdir -p "$bundle/MacOS"
$cc -c -o "$out/log.o" "$src/src/xenos_gld_log.c"
gcc $sdk -x assembler -force_cpusubtype_ALL -c -o "$out/stubs.o" "$src/src/gld_stubs.s"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -o "$bundle/MacOS/$name" "$out/stubs.o" "$out/log.o"
sed "s/@NAME@/$name/g" "$src/Info.plist.in" > "$bundle/Info.plist"

# The hybrid GLD (step 4.2): the same with XENOS_GLD_HYBRID.
hybrid=GLDriverXenosHybrid
hbundle="$out/$hybrid.bundle/Contents"
mkdir -p "$hbundle/MacOS"
$cc -DXENOS_GLD_HYBRID -c -o "$out/hlog.o" "$src/src/xenos_gld_log.c"
$cc -c -o "$out/hybrid.o" "$src/src/xenos_gld_hybrid.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -o "$hbundle/MacOS/$hybrid" "$out/stubs.o" "$out/hlog.o" "$out/hybrid.o"
sed "s/@NAME@/$hybrid/g" "$src/Info.plist.in" > "$hbundle/Info.plist"

# The measuring build (step 4.3, g1a): on GLRendererFloat, with the drawing slots recorded.
float=/System/Library/Frameworks/OpenGL.framework/Resources/GLRendererFloat.bundle/GLRendererFloat
$cc -DXENOS_GLD_DRAW -DXENOS_GLD_STOCK=\"$float\" -c -o "$out/dlog.o" "$src/src/xenos_gld_log.c"
# The logging GLD on that renderer, nothing recorded, no slot touched.
$cc -DXENOS_GLD_STOCK=\"$float\" -c -o "$out/flog.o" "$src/src/xenos_gld_log.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -o "$out/GLDriverXenosFloat" "$out/stubs.o" "$out/flog.o"
$cc -c -o "$out/draw.o" "$src/src/xenos_gld_draw.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -o "$out/GLDriverXenosDraw" "$out/stubs.o" "$out/dlog.o" "$out/draw.o"
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -o "$out/gl-draws" "$1/tools/gpu/gl-draws.c"
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -o "$out/gl-units" "$1/tools/gpu/gl-units.c"

# The checking build (g1d): the same renderer, the drawings collected, compared with what the GPU draws.
check="$out/check"; mkdir -p "$check"
for f in xenos_gld_check xenos_compose xenos_gld_state; do $cc -std=gnu99 -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -c -o "$check/$f.o" "$src/src/$f.c"; done
for f in xenos_2d xenos_2d_probe xenos_cmd xenos_state xenos_shader xenos_vertex_tests xenos_edram xenos_client; do $cc -I "$1/libxenos" -I "$1/XenosGPU/src" -c -o "$check/$f.o" "$1/libxenos/$f.c"; done
$cc -I "$1/XenosGPU/src" -c -o "$check/XenosCommandCheck.o" "$1/XenosGPU/src/XenosCommandCheck.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenosCheck" "$out/stubs.o" "$out/dlog.o" "$check"/*.o
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -o "$out/gl-compose" "$1/tools/gpu/gl-compose.c"

# G4a uses the existing 2D command recorder and client for a standalone readback benchmark.
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -framework IOKit -framework CoreFoundation -o "$out/g4-readback" \
  "$1/tools/gpu/g4-readback.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o \
  "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
"$out/g4-readback" --selftest
"$out/g4-readback" --cached-selftest
# Roadmap E-02: upload speed through the uncached client mapping (run on the Xbox with XenosGPU loaded, any user).
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -framework IOKit -framework CoreFoundation -o "$out/upload-speed" \
  "$1/tools/gpu/upload-speed.c" "$check"/xenos_client.o
"$out/upload-speed" --selftest | tail -1
# decision 16, route 4: the hash's speed on the Xbox (a normal user program; here only built and run once small)
$cc -I "$src/src" -o "$out/hash-speed" "$1/tools/gpu/hash-speed.c" "$src/src/xenos_texture_cache.c"
"$out/hash-speed" 1 3 | head -2
# decision 16, route 2: the floating-point row copy, byte for byte (here; once more on the Xbox before a run uses it)
$cc -I "$src/src" -o "$out/copy-check" "$1/tools/gpu/copy-check.c" "$src/src/xenos_texture_cache.c"
"$out/copy-check"
# C2 part c2b: the GPU's filtering of stretched copies against the model and GLRendererFloat (run on the Xbox: --gpu DIR).
$cc -std=gnu99 -Wall -I "$1/libxenos" -I "$1/XenosGPU/src" -framework IOKit -framework CoreFoundation -framework OpenGL -o "$out/c2b-filter" \
  "$1/tools/gpu/c2b-filter.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o \
  "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
# r12: the warps' self-test (run on the Xbox: --gpu DIR); here its selftest, the model in place of the GPU.
$cc -std=gnu99 -Wall -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -framework IOKit -framework CoreFoundation -o "$out/warp-test" \
  "$1/tools/gpu/warp-test.c" "$src/src/xenos_compose.c" "$src/src/xenos_cpu_draw.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o \
  "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o \
  "$check"/xenos_client.o "$check"/XenosCommandCheck.o
rm -rf "$out/t/warp-sel" && mkdir -p "$out/t/warp-sel" && "$out/warp-test" --selftest "$out/t/warp-sel"

# The looking build (g2a): a surface drawable is answered with memory of its own.
$cc -DXENOS_GLD_DRAW -DXENOS_GLD_DISPLAY -DXENOS_GLD_STOCK=\"$float\" -c -o "$out/alog.o" "$src/src/xenos_gld_log.c"
$cc -c -o "$out/attach.o" "$src/src/xenos_gld_attach.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -o "$out/GLDriverXenosAttach" "$out/stubs.o" "$out/alog.o" "$out/attach.o"
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -framework ApplicationServices -o "$out/attach-probe" "$1/tools/gpu/attach-probe.c"
gcc $sdk -std=gnu99 -Wall -Wextra -framework Carbon -o "$out/screen-write" "$1/tools/gpu/screen-write.c"

# The display build (g2c): a surface drawable is taken as xenos_display.c says.
dis="$out/display"; mkdir -p "$dis"
for f in xenos_gld_display xenos_display xenos_gpu_exec xenos_texture_cache xenos_tile_read xenos_compose xenos_gld_state xenos_present; do $cc -std=gnu99 -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -c -o "$dis/$f.o" "$src/src/$f.c"; done
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -framework IOKit -framework CoreFoundation -o "$out/g4-compositor-scanout" \
  "$1/tools/gpu/g4-compositor-scanout.c" "$dis/xenos_gpu_exec.o" "$dis/xenos_texture_cache.o" "$dis/xenos_tile_read.o" "$dis/xenos_compose.o" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o \
  "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o \
  "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
"$out/g4-compositor-scanout" --selftest
# Roadmap E-03: the cost of a composed update on the direct path against check mode (run on the Xbox as root).
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -framework IOKit -framework CoreFoundation -o "$out/frame-cost" \
  "$1/tools/gpu/frame-cost.c" "$dis/xenos_gpu_exec.o" "$dis/xenos_texture_cache.o" "$dis/xenos_tile_read.o" "$dis/xenos_compose.o" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o \
  "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o \
  "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
"$out/frame-cost" --selftest
# B-03's diagnosis: the screen surface (seed and an exact upload) read back against Tiger's framebuffer (run on the Xbox as root).
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -framework IOKit -framework CoreFoundation -framework ApplicationServices \
  -o "$out/screen-compare" "$1/tools/gpu/screen-compare.c" "$dis/xenos_gpu_exec.o" "$dis/xenos_texture_cache.o" "$dis/xenos_tile_read.o" "$dis/xenos_compose.o" \
  "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o \
  "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
# B-02's validation: the pointer moved by program, the shown surface around it read back against the framebuffer (Xbox, root).
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -framework IOKit -framework CoreFoundation -framework ApplicationServices \
  -o "$out/pointer-sweep" "$1/tools/gpu/pointer-sweep.c" "$dis/xenos_gpu_exec.o" "$dis/xenos_texture_cache.o" "$dis/xenos_tile_read.o" "$dis/xenos_compose.o" \
  "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o \
  "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
# b06-4's diagnosis: a block written under the software pointer as the GLD writes an update, the pointer moved away, both sides read.
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -framework IOKit -framework CoreFoundation -framework ApplicationServices \
  -o "$out/pointer-under" "$1/tools/gpu/pointer-under.c" "$dis/xenos_gpu_exec.o" "$dis/xenos_texture_cache.o" "$dis/xenos_tile_read.o" "$dis/xenos_compose.o" \
  "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o \
  "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
# Step 3's diagnosis (2026-12-04): the square test's frames through the GLD's direct path, the surface read back after each.
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -framework IOKit -framework CoreFoundation \
  -o "$out/screen-square" "$1/tools/gpu/screen-square.c" "$dis/xenos_gpu_exec.o" "$dis/xenos_texture_cache.o" "$dis/xenos_tile_read.o" "$dis/xenos_compose.o" \
  "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o \
  "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
# b13 (2026-12-06): Dock-like updates through the direct path, paced, with the cache: drawn within one refresh after the wait?
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -framework IOKit -framework CoreFoundation \
  -o "$out/dock-burst" "$1/tools/gpu/dock-burst.c" "$dis/xenos_gpu_exec.o" "$dis/xenos_texture_cache.o" "$dis/xenos_tile_read.o" "$dis/xenos_compose.o" \
  "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o \
  "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
# Desktop use by program (runs without the owner; A-02, C-07): posts mouse and key events from a script.
$cc -framework ApplicationServices -o "$out/desk-drive" "$1/tools/gpu/desk-drive.c"
# B-02's diagnosis: IOFramebuffer's shared cursor memory, read-only from user space (run on the Xbox).
$cc -framework IOKit -o "$out/cursor-shmem" "$1/tools/gpu/cursor-shmem.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenosDisplay" "$out/stubs.o" "$out/alog.o" "$dis"/*.o "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
gcc $sdk -std=gnu99 -Wall -Wextra -framework IOKit -framework ApplicationServices -o "$out/query-probe" "$1/tools/gpu/query-probe.c"
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -framework Carbon -framework ApplicationServices -framework IOKit -o "$out/screen-draw" "$1/tools/gpu/screen-draw.c"
gcc $sdk -std=gnu99 -Wall -Wextra -framework IOKit -framework CoreFoundation -o "$out/t/test-gld-display" "$src/test/test-gld-display.c" "$dis"/xenos_display.o "$dis"/xenos_compose.o "$dis"/xenos_present.o
gcc $sdk -std=gnu99 -Wall -Wextra -I "$1/include" -I "$src/src" -I "$1/libxenos" -DXENOS_DISPLAY_C='"../src/xenos_display.c"' -o "$out/t/test-display" "$src/test/test-display.c" "$dis"/xenos_compose.o "$dis"/xenos_present.o
"$out/t/test-gld-display"
"$out/t/test-display" 300
# b06-4's fix: the software pointer taken out before the GLD reads or writes the framebuffer, against a model of the cursor.
gcc $sdk -std=c99 -Wall -Wextra -O2 -I "$src/src" -I "$1/XenosGPU/src" -I "$1/include" -o "$out/t/test-pointer-guard" "$src/test/test-pointer-guard.c" "$src/src/xenos_present.c"
"$out/t/test-pointer-guard"
gcc $sdk -std=c99 -Wall -Wextra -O2 -I "$src/src" -o "$out/t/test-app-policy" "$src/test/test-app-policy.c" "$src/src/xenos_app_policy.c"   # G-07
"$out/t/test-app-policy" | tail -1

# The WindowServer build (G3): hybrid, display and decision on GLRendererFloat; and the same made for pretend (g3-0).
for variant in ws pretend; do
  vo="$out/$variant"; mkdir -p "$vo"
  flags="-DXENOS_GLD_HYBRID -DXENOS_GLD_DRAW -DXENOS_GLD_DISPLAY -DXENOS_GLD_WINDOWSERVER -DXENOS_GLD_STOCK=\"$float\""   # the quotes stay in the word (no spaces in the paths)
  [ $variant = pretend ] && flags="$flags -DXENOS_GLD_PRETEND -DXENOS_GLD_HYBRID_PROGRAM=\"$XBOX_HOME/g3/pretend\" -DXENOS_GLD_LIMIT_FILE=\"$XBOX_HOME/g3/limit\""
  $cc $flags -c -o "$vo/log.o" "$src/src/xenos_gld_log.c"
  $cc $flags -std=gnu99 -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -c -o "$vo/glue.o" "$src/src/xenos_gld_display.c"
  $cc -std=gnu99 -c -o "$vo/limits.o" "$src/src/xenos_gld_limits.c"
  $cc -std=gnu99 -I "$src/src" -c -o "$vo/display.o" "$src/src/xenos_display.c"
  gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenos-$variant" "$out/stubs.o" "$vo"/*.o "$out/hybrid.o" "$dis"/xenos_gpu_exec.o "$dis"/xenos_texture_cache.o "$dis"/xenos_tile_read.o "$dis"/xenos_compose.o "$dis"/xenos_gld_state.o "$dis"/xenos_present.o "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
done
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -o "$out/pretend-program" "$1/tools/gpu/pretend.c"
gcc $sdk -std=gnu99 -Wall -Wextra -I "$1/include" -I "$src/src" -DXENOS_GLD_WINDOWSERVER -framework IOKit -framework CoreFoundation -o "$out/t/test-gld-ws" "$src/test/test-gld-ws.c" "$dis"/xenos_display.o "$dis"/xenos_compose.o "$dis"/xenos_present.o "$out/ws/limits.o"
$cc -std=gnu99 -o "$out/t/test-limits" "$src/test/test-limits.c" "$out/ws/limits.o" -I "$src/src"
"$out/t/test-gld-ws"
"$out/t/test-limits" /tmp
gcc $sdk -std=c99 -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -o "$out/t/test-cpu-draw" "$src/test/test-cpu-draw.c" "$src/src/xenos_cpu_draw.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-cpu-draw" 1000
gcc $sdk -std=c99 -Wall -Wextra -O2 -I "$src/src" -o "$out/t/test-gld-cpu" "$src/test/test-gld-cpu.c" "$src/src/xenos_gld_cpu.c" "$src/src/xenos_gld_state.c" "$src/src/xenos_cpu_draw.c"
"$out/t/test-gld-cpu"
# g1c's compose decision against GL's own pixel loop, with h8b's near-whole positions.
gcc $sdk -std=c99 -Wall -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -o "$out/t/test-compose" "$src/test/test-compose.c" "$src/src/xenos_compose.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-compose" 1000
# r12: the warps (the genie's quads with w other than 1) against the CPU path, pixel by pixel
gcc $sdk -std=c99 -Wall -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -o "$out/t/test-warp" "$src/test/test-warp.c" "$src/src/xenos_compose.c" "$src/src/xenos_cpu_draw.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-warp" 2000
# h6: the tile-order read, and xenos_gpu_exec with a stand-in client whose every batch goes through the real address check.
gcc $sdk -std=c99 -Wall -Wextra -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -o "$out/t/test-tile-read" "$src/test/test-tile-read.c" "$src/src/xenos_tile_read.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-tile-read"
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$1/include" -framework IOKit -o "$out/t/test-gpu-exec" "$src/test/test-gpu-exec.c" "$src/src/xenos_texture_cache.c" "$src/src/xenos_tile_read.c" "$src/src/xenos_compose.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-gpu-exec"
# G-01 and B-08's question: a windowed OpenGL program that checks its window reaches the screen (tools/gpu/gl-cube.c)
gcc $sdk -std=c99 -Wall -framework GLUT -framework OpenGL -framework ApplicationServices -o "$out/gl-cube" "$1/tools/gpu/gl-cube.c"
# B-06, first form: the texture cache on its own (GPU copies in plain memory, every use compared word for word)
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -o "$out/t/test-texture-cache" "$src/test/test-texture-cache.c" "$src/src/xenos_texture_cache.c"
"$out/t/test-texture-cache"
# r46 (2026-12-15, G-2): the App GLD's texture copies kept between frames (conf `cache N`), against a simulated area
gcc $sdk -std=c99 -Wall -Wextra -O2 -I "$src/src" -I "$1/libxenos" -o "$out/t/test-texture-place" "$src/test/test-texture-place.c" \
  "$src/src/xenos_texture_place.c" "$src/src/xenos_texture.c" "$check"/xenos_cmd.o
"$out/t/test-texture-place"
# r55p (decision 128): xenos_texture_levels_where names the test of xenos_texture_check that gave XT_LEVELS
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -I "$1/libxenos" -o "$out/t/test-levels-where" "$src/test/test-levels-where.c" \
  "$src/src/xenos_texture.c" "$check"/xenos_cmd.o
"$out/t/test-levels-where"
# B-02, second form (b06): the pointer XenosGPU draws into the screen surface (XenosDrawnPointer.h, the kernel's pure part)
$cc -I "$1/libxenos" -I "$1/XenosGPU/src" -framework IOKit -framework CoreFoundation -o "$out/t/test-drawn-pointer" \
  "$1/XenosGPU/test/test-drawn-pointer.c" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o \
  "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o \
  "$check"/XenosCommandCheck.o
"$out/t/test-drawn-pointer"
# G-03, first form (2026-12-04): the rasterization core against the GPU model and GL's rules (frames of coloured triangles)
gcc $sdk -std=c99 -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$1/tools/gpu" -o "$out/t/test-raster" "$src/test/test-raster.c" \
  "$src/src/xenos_raster.c" "$src/src/xenos_texture.c" "$src/src/xenos_texture_place.c" "$src/src/xenos_fragment.c" "$src/src/xenos_gld_state.c" \
  "$1/libxenos/xenos_bands.c" "$1/libxenos/xenos_band_tests.c" "$check"/xenos_cmd.o \
  "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
# Decision 103 (2026-12-28): MAKE_GLD_RASTER=side runs the three passes in the background, two at once (the G5's two CPUs),
# the third after the first; the rest of the build and the products go on meanwhile; their results are judged at the end.
if [ "${MAKE_GLD_RASTER:-}" = none ]; then
  # Decision 103: only for a build whose test-raster inputs are byte-identical to a commit whose G5 passes ran or run (the row
  # names that commit and the diff); never for a merge.
  echo "test-raster: NOT RUN (MAKE_GLD_RASTER=none)"
elif [ "${MAKE_GLD_RASTER:-}" = side ]; then
  r="$out/t/raster"
  { "$out/t/test-raster" > "$r-1.txt" 2>&1 && echo 0 > "$r-1.rc" || echo 1 > "$r-1.rc"
    XR_STREAMS=1 XR_SPLIT=600 "$out/t/test-raster" > "$r-3.txt" 2>&1 && echo 0 > "$r-3.rc" || echo 1 > "$r-3.rc"; } &
  { XR_STREAMS=1 "$out/t/test-raster" > "$r-2.txt" 2>&1 && echo 0 > "$r-2.rc" || echo 1 > "$r-2.rc"; } &
  echo "test-raster: three passes started in the background at $(date +%H:%M:%S); their results at the end"
else
"$out/t/test-raster"
XR_STREAMS=1 "$out/t/test-raster"                                                # r50d: with `streams shared`
XR_STREAMS=1 XR_SPLIT=600 "$out/t/test-raster"                                    # r50f: every band over 600 words split, EDRAM kept
fi
# G-04, first form (2026-12-04): GL's texture environment as generated pixel shaders, run by the model
gcc $sdk -std=c99 -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$1/tools/gpu" -o "$out/t/test-fragment" "$src/test/test-fragment.c" \
  "$src/src/xenos_fragment.c" "$1/libxenos/xenos_bands.c" "$1/libxenos/xenos_band_tests.c" "$check"/xenos_cmd.o "$check"/xenos_state.o \
  "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-fragment"
# G-05, first form (2026-12-04): 2D textures (reader, conversion, GL's level and filter per triangle, fetch constants), run by the model
gcc $sdk -std=c99 -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$1/tools/gpu" -o "$out/t/test-texture" "$src/test/test-texture.c" \
  "$src/src/xenos_texture.c" "$src/src/xenos_fragment.c" "$1/libxenos/xenos_bands.c" "$1/libxenos/xenos_band_tests.c" "$check"/xenos_cmd.o \
  "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-texture"
# G-01 (the reading part): the logging GLD on Apple's GLDriver with the dispatch slots counted (GLDriverXenosSlots, for
# programs only), and the stubs' test
sh "$src/src/gld_slot_stubs.sh" 8 64 > "$out/slot_stubs.s"
gcc $sdk -x assembler -force_cpusubtype_ALL -c -o "$out/slot_stubs.o" "$out/slot_stubs.s"
$cc -c -o "$out/slots.o" "$src/src/xenos_gld_slots.c"
$cc -DXENOS_GLD_SLOTS -c -o "$out/slog.o" "$src/src/xenos_gld_log.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -o "$out/GLDriverXenosSlots" "$out/stubs.o" "$out/slog.o" "$out/slots.o" "$out/slot_stubs.o"
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -o "$out/t/test-gld-slots" "$src/test/test-gld-slots.c" "$out/slots.o" "$out/slot_stubs.o"
"$out/t/test-gld-slots"
# G-07's app glue through the app form of the stubs, with a fake renderer (test-gld-app, 2026-12-12)
sh "$src/src/gld_slot_stubs.sh" 8 64 app > "$out/app_stubs.s"
gcc $sdk -x assembler -force_cpusubtype_ALL -c -o "$out/app_stubs.o" "$out/app_stubs.s"
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$1/tools/gpu" -o "$out/t/test-gld-app" \
  "$src/test/test-gld-app.c" "$src/src/xenos_gld_app.c" "$src/src/xenos_app_policy.c" "$src/src/xenos_gld_slots.c" "$src/src/xenos_raster.c" "$src/src/xenos_raster_queue.c" \
  "$src/src/xenos_texture.c" "$src/src/xenos_fragment.c" "$src/src/xenos_gld_state.c" "$1/libxenos/xenos_bands.c" "$1/libxenos/xenos_band_tests.c" \
  "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o \
  "$check"/XenosCommandCheck.o "$out/app_stubs.o"
TEST_RECORD="$out/t/record-3.bin" "$out/t/test-gld-app"
TEST_RASTER_THREAD=1 TEST_RECORD="$out/t/record-3t.bin" "$out/t/test-gld-app"   # r48: the same checks with `raster thread`
TEST_RASTER_THREAD=2 TEST_RECORD="$out/t/record-3p.bin" "$out/t/test-gld-app"   # r48c: and with `raster pipeline`
TEST_RASTER_THREAD=3 TEST_RECORD="$out/t/record-3q.bin" "$out/t/test-gld-app"   # r48f: and with `raster pair`
TEST_RASTER_THREAD=3 TEST_QUEUE_SAME=1 TEST_RECORD="$out/t/record-3s.bin" "$out/t/test-gld-app"   # r51a: and with `queue same`
# r55a: xenos_same_words (queue same's compare) gives memcmp's == 0 answer; the timing line is printed, not judged
gcc $sdk -std=c99 -Wall -Wextra -O2 -I "$src/src" -o "$out/t/test-same-words" "$src/test/test-same-words.c"
"$out/t/test-same-words" 2000000
# r46s: a recorded frame (test-gld-app's record 3) played again by raster-replay: every answer and the end's counts the same
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$1/tools/gpu" -o "$out/t/raster-replay" \
  "$1/tools/gpu/raster-replay.c" "$src/src/xenos_raster.c" "$src/src/xenos_raster_queue.c" "$src/src/xenos_texture.c" "$src/src/xenos_texture_place.c" "$src/src/xenos_fragment.c" \
  "$src/src/xenos_gld_state.c" "$1/libxenos/xenos_bands.c" "$1/libxenos/xenos_band_tests.c" "$check"/xenos_cmd.o "$check"/xenos_state.o \
  "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/raster-replay" "$out/t/record-3.bin" 7680 3 > "$out/t/replay-3.txt"; cat "$out/t/replay-3.txt"
if [ "${MAKE_GLD_TESTS:-}" = none ]; then echo "raster-replay: NOT RUN (MAKE_GLD_TESTS=none)"; else grep -q '^answers that differ: 0 ' "$out/t/replay-3.txt" && grep -q '(the same)' "$out/t/replay-3.txt" && echo "raster-replay: PASS" || echo "raster-replay: FAIL"; fi
# r51a: the same frame on two players with `queue same`: every answer and the build's hashes as in line
RASTER_REPLAY_THREAD=3 RASTER_REPLAY_SAME=1 "$out/t/raster-replay" "$out/t/record-3.bin" 7680 3 > "$out/t/replay-3s.txt"; cat "$out/t/replay-3s.txt"
h1=$(grep '^build:' "$out/t/replay-3.txt" | tail -1 | sed 's/.*hashes: //'); h2=$(grep '^build:' "$out/t/replay-3s.txt" | tail -1 | sed 's/.*hashes: //')
if [ "${MAKE_GLD_TESTS:-}" = none ]; then echo "raster-replay queue same: NOT RUN (MAKE_GLD_TESTS=none)"; else grep -q '^answers that differ: 0 ' "$out/t/replay-3s.txt" && [ -n "$h1" ] && [ "$h1" = "$h2" ] && echo "raster-replay queue same: PASS" || echo "raster-replay queue same: FAIL"; fi
# G-07's app variant (GLDriverXenosApp, 2026-12-12): the logging GLD with the app stubs and hooks, for the programs
# /Library/OSX360/XenosGLDApp.conf names (off without it); and the hooks' pure parts' test
I="-I $src/src -I $1/libxenos -I $1/XenosGPU/src -I $1/tools/gpu"
mkdir -p "$out/app"
gcc $sdk -std=gnu99 -Wall -Wextra -O2 $I -DXENOS_GLD_SLOTS -DXENOS_GLD_APP -DXENOS_GLD_STOCK=\"$float\" -c -o "$out/app/alog.o" "$src/src/xenos_gld_log.c"
for f in xenos_gld_app xenos_app_policy xenos_raster xenos_raster_queue xenos_texture xenos_texture_place xenos_fragment xenos_app_conf xenos_app_flight xenos_gld_app_gpu; do
  gcc $sdk -std=gnu99 -Wall -Wextra -O2 $I -c -o "$out/app/$f.o" "$src/src/$f.c"
done
for f in xenos_bands xenos_band_tests; do gcc $sdk -std=gnu99 -O2 $I -c -o "$out/app/$f.o" "$1/libxenos/$f.c"; done
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenosApp" \
  "$out/stubs.o" "$out/slots.o" "$out/app_stubs.o" "$out"/app/*.o "$check"/xenos_gld_state.o "$check"/xenos_cmd.o "$check"/xenos_state.o \
  "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o \
  "$check"/xenos_2d.o "$check"/xenos_2d_probe.o   # r46v: the full-screen copy
nm -u "$out/GLDriverXenosApp" | grep -v "^_\(dyld\|_\)" > "$out/app/undefined.txt" || true
gcc $sdk -std=gnu99 -Wall -Wextra -O2 $I -o "$out/t/test-app-conf" "$src/test/test-app-conf.c" "$out/app/xenos_app_conf.o" \
  "$out/app/xenos_bands.o" "$out/app/xenos_band_tests.o" "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o \
  "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-app-conf"
# r52 (decision 94): the full-screen rules b1, b2, c1 (xenos_app_fs.h) against a fake screen
gcc $sdk -std=gnu99 -Wall -Wextra -O2 $I -o "$out/t/test-app-fs" "$src/test/test-app-fs.c"
"$out/t/test-app-fs"
# r56b: two frames in flight (xenos_app_flight.h) in changed orders against an in-order GPU model; two broken rules caught
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -o "$out/t/test-app-flight" "$src/test/test-app-flight.c" "$src/src/xenos_app_flight.c"
"$out/t/test-app-flight"
# r34 (2026-12-14): which GLEngine context a window is read from (xenos_app_engine.h)
gcc $sdk -std=gnu99 -Wall -Wextra -O2 -I "$src/src" -o "$out/t/test-app-engine" "$src/test/test-app-engine.c"
"$out/t/test-app-engine"
# r23 (2026-12-14): the same app variant on Apple's generic renderer (GLDriver, 0x20200), which windows get: GLDriverXenosAppG
# (in a renderer folder without Apple's GLDriver.bundle, as chess-gen.sh's)
generic=/System/Library/Frameworks/OpenGL.framework/Resources/GLDriver.bundle/GLDriver
mkdir -p "$out/app-g"   # r24: the generic renderer keeps the GL state at +0x0c of its context (GLRendererFloat: +0xd8)
gcc $sdk -std=gnu99 -Wall -Wextra -O2 $I -DXENOS_GLD_SLOTS -DXENOS_GLD_APP -DXENOS_GLD_STOCK=\"$generic\" -DXENOS_GLD_STATE_AT=0x0c -c -o "$out/app-g/generic-log.o" "$src/src/xenos_gld_log.c"
for f in xenos_gld_app xenos_gld_app_gpu; do gcc $sdk -std=gnu99 -Wall -Wextra -O2 $I -DXENOS_GLD_STATE_AT=0x0c -c -o "$out/app-g/$f.o" "$src/src/$f.c"; done
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenosAppG" \
  "$out/stubs.o" "$out/slots.o" "$out/app_stubs.o" $(ls "$out"/app/*.o | grep -v -e /alog.o -e /xenos_gld_app.o -e /xenos_gld_app_gpu.o) "$out"/app-g/*.o \
  "$check"/xenos_gld_state.o "$check"/xenos_cmd.o "$check"/xenos_state.o \
  "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o \
  "$check"/xenos_2d.o "$check"/xenos_2d_probe.o   # r46v: the full-screen copy
nm -u "$out/GLDriverXenosAppG" | grep -v "^_\(dyld\|_\)" | diff - "$out/app/undefined.txt" > /dev/null && echo "app G: PASS, the same imports as GLDriverXenosApp" || echo "app G: FAIL, other imports"

# The rectangle build (r1): on GLDriver, the rectangle limit raised, drawings kept from GLDriver, a CPU painter.
ro="$out/rect"; mkdir -p "$ro"
driver=/System/Library/Frameworks/OpenGL.framework/Resources/GLDriver.bundle/GLDriver
$cc -DXENOS_GLD_DRAW -DXENOS_GLD_DISPLAY -DXENOS_GLD_RECT -DXENOS_GLD_STOCK=\"$driver\" -c -o "$ro/log.o" "$src/src/xenos_gld_log.c"
$cc -DXENOS_GLD_GPU_ALONE -std=gnu99 -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -c -o "$ro/glue.o" "$src/src/xenos_gld_display.c"
$cc -std=gnu99 -I "$1/libxenos" -I "$src/src" -c -o "$ro/paint.o" "$src/src/xenos_cpu_paint.c"
$cc -std=gnu99 -I "$src/src" -c -o "$ro/cpu.o" "$src/src/xenos_cpu_draw.c"
$cc -std=gnu99 -I "$src/src" -c -o "$ro/gldcpu.o" "$src/src/xenos_gld_cpu.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenos-rect" "$out/stubs.o" "$ro"/*.o "$dis"/xenos_display.o "$dis"/xenos_gpu_exec.o "$dis"/xenos_texture_cache.o "$dis"/xenos_tile_read.o "$dis"/xenos_compose.o "$dis"/xenos_gld_state.o "$dis"/xenos_present.o "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -o "$out/rect-probe" "$1/tools/gpu/rect-probe.c"

# The GPU-alone build (r3c): as the rectangle build, with the CPU path drawing every drawing.
ao="$out/alone"; mkdir -p "$ao"
$cc -DXENOS_GLD_GPU_ALONE -std=gnu99 -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -c -o "$ao/glue.o" "$src/src/xenos_gld_display.c"
$cc -std=gnu99 -I "$src/src" -c -o "$ao/display.o" "$src/src/xenos_display.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenos-alone" "$out/stubs.o" "$ro/log.o" "$ro/paint.o" "$ro/cpu.o" "$ro/gldcpu.o" "$ao"/*.o "$dis"/xenos_gpu_exec.o "$dis"/xenos_texture_cache.o "$dis"/xenos_tile_read.o "$dis"/xenos_compose.o "$dis"/xenos_gld_state.o "$dis"/xenos_present.o "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
gcc $sdk -std=gnu99 -Wall -Wextra -framework OpenGL -o "$out/cpu-probe" "$1/tools/gpu/cpu-probe.c"

# The WindowServer build for GPU alone (G3, g3-1): on GLDriver with the hybrid's list for it (as s4b), the start guard, the
# rectangle limit for the armed compositor only, the CPU path; and the same made for pretend (g3-2: ~/g3/cpu-probe counts as
# the compositor, its own limits file, a screen in memory).
# c3d: alonewsfilter is alonews with the filter shader for linear stretched copies switched on (XENOS_GLD_SHADER_FILTER_ON).
for variant in alonews alonewsfilter alonepretend live-scanout live-pair live-repeat; do
  vo="$out/$variant"; mkdir -p "$vo"
  flags="-DXENOS_GLD_HYBRID -DXENOS_GLD_DRAW -DXENOS_GLD_DISPLAY -DXENOS_GLD_WINDOWSERVER -DXENOS_GLD_RECT -DXENOS_GLD_STOCK=\"$driver\""
  [ $variant != alonepretend ] && flags="$flags -DXENOS_GLD_LINES=200000 -DXENOS_GLD_FULL_SURFACE_LOG"
  [ $variant = alonewsfilter ] && flags="$flags -DXENOS_GLD_SHADER_FILTER_ON"
  [ $variant = live-scanout ] && flags="$flags -DXENOS_GLD_LIVE_SCANOUT"
  [ $variant = live-pair ] && flags="$flags -DXENOS_GLD_LIVE_SCANOUT -DXENOS_GLD_LIVE_PAIR"
  [ $variant = live-repeat ] && flags="$flags -DXENOS_GLD_LIVE_SCANOUT -DXENOS_GLD_LIVE_PAIR -DXENOS_GLD_LIVE_REPEAT"
  [ $variant = alonepretend ] && flags="$flags -DXENOS_GLD_PRETEND -DXENOS_GLD_HYBRID_PROGRAM=\"$XBOX_HOME/g3/cpu-probe\" -DXENOS_GLD_LIMIT_FILE=\"$XBOX_HOME/g3/limit\""
  $cc $flags -c -o "$vo/log.o" "$src/src/xenos_gld_log.c"
  $cc $flags -DXENOS_GLD_GPU_ALONE -std=gnu99 -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -c -o "$vo/glue.o" "$src/src/xenos_gld_display.c"
  gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -framework IOKit -framework CoreFoundation -o "$out/GLDriverXenos-$variant" "$out/stubs.o" "$vo/log.o" "$vo/glue.o" "$out/ws/limits.o" "$out/ws/display.o" "$out/hybrid.o" "$ro/paint.o" "$ro/cpu.o" "$ro/gldcpu.o" "$dis"/xenos_gpu_exec.o "$dis"/xenos_texture_cache.o "$dis"/xenos_tile_read.o "$dis"/xenos_compose.o "$dis"/xenos_gld_state.o "$dis"/xenos_present.o "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/xenos_client.o "$check"/XenosCommandCheck.o
done
# A-01: check mode is the alonews build under its own name (see the table above); the two must stay identical.
cp "$out/GLDriverXenos-alonews" "$out/GLDriverXenos-check"
cmp "$out/GLDriverXenos-alonews" "$out/GLDriverXenos-check"
# B-03: direct mode is the same build too; the limits file chooses it ("direct UPDATES PIXELS STARTS"). It needs XenosGPU b01 or
# later with the XenosGPUScreen key; without them the screen surface is refused and the update goes to the framebuffer only.
cp "$out/GLDriverXenos-alonews" "$out/GLDriverXenos-direct"
gcc $sdk -std=gnu99 -Wall -Wextra -Wno-deprecated-declarations -framework Carbon -framework ApplicationServices -o "$out/ws-scene" "$1/tools/gpu/ws-scene.c"
$cc -I "$1/XenosGPU/src" -framework IOKit -framework CoreFoundation -o "$out/g4e-arm" "$1/tools/gpu/g4e-arm.c"
for invalid in 0 42x 2147483648; do
  code=0; "$out/g4e-arm" "$invalid" || code=$?
  [ "$code" = 2 ] || { echo "g4e-arm accepted invalid PID $invalid"; exit 1; }
done
# The guard and the display of that build, with stand-ins (as test-gld-ws, with the CPU path).
gcc $sdk -std=gnu99 -Wall -Wextra -I "$1/include" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -DXENOS_GLD_WINDOWSERVER -DXENOS_GLD_GPU_ALONE -framework IOKit -framework CoreFoundation -o "$out/t/test-gld-ws-alone" "$src/test/test-gld-ws.c" "$dis"/xenos_display.o "$dis"/xenos_compose.o "$dis"/xenos_present.o "$out/ws/limits.o" "$ro/cpu.o" "$ro/gldcpu.o" "$ro/paint.o" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-gld-ws-alone"
# c3d: the same with the filter switched on as in GLDriverXenos-alonewsfilter
gcc $sdk -std=gnu99 -Wall -Wextra -I "$1/include" -I "$1/libxenos" -I "$1/XenosGPU/src" -I "$src/src" -DXENOS_GLD_WINDOWSERVER -DXENOS_GLD_GPU_ALONE -DXENOS_GLD_SHADER_FILTER_ON -framework IOKit -framework CoreFoundation -o "$out/t/test-gld-ws-alonefilter" "$src/test/test-gld-ws.c" "$dis"/xenos_display.o "$dis"/xenos_compose.o "$dis"/xenos_present.o "$out/ws/limits.o" "$ro/cpu.o" "$ro/gldcpu.o" "$ro/paint.o" "$check"/xenos_2d.o "$check"/xenos_2d_probe.o "$check"/xenos_cmd.o "$check"/xenos_state.o "$check"/xenos_shader.o "$check"/xenos_vertex_tests.o "$check"/xenos_edram.o "$check"/XenosCommandCheck.o
"$out/t/test-gld-ws-alonefilter"

# The same with a stock path that does not exist (step 4.1b: GLEngine must drop it).
$cc -DXENOS_GLD_STOCK=\"/nonexistent/GLDriver\" -c -o "$out/refuse.o" "$src/src/xenos_gld_log.c"
gcc $sdk -bundle -Wl,-exported_symbols_list,"$src/exports.txt" -o "$out/GLDriverXenosRefuse" "$out/stubs.o" "$out/refuse.o"
gcc $sdk -std=c99 -Wall -framework OpenGL -framework GLUT -o "$out/gl-check" "$1/tools/gpu/gl-check.c"

# Tests: the same objects with another stock path and log folder; the limits are the real ones.
gcc $sdk -x assembler -force_cpusubtype_ALL -c -o "$out/t/fake.o" "$src/test/fake_stock.s"
gcc $sdk -x assembler -force_cpusubtype_ALL -c -o "$out/t/trash.o" "$src/test/trash.s"
gcc $sdk -bundle -o "$out/t/fake" "$out/t/fake.o"
# A stock renderer without gldFlush.
sed '/FAKE _gldFlush,/d' "$src/test/fake_stock.s" > "$out/t/lacking.s"
gcc $sdk -x assembler -force_cpusubtype_ALL -c -o "$out/t/lacking.o" "$out/t/lacking.s"
gcc $sdk -bundle -o "$out/t/lacking" "$out/t/lacking.o"
for variant in fake lacking missing nolog; do
  stock=$variant; log=$out/log/$variant
  [ $variant = nolog ] && stock=fake
  mkdir -p "$out/log/$variant"; [ $variant = nolog ] && log=$out/does-not-exist
  define="-DXENOS_GLD_TEST -DXENOS_GLD_STOCK=\"$out/t/$stock\" -DXENOS_GLD_LOG_DIR=\"$log\""
  $cc $define -c -o "$out/t/log-$variant.o" "$src/src/xenos_gld_log.c"
  gcc $sdk -std=gnu99 -Wall -O1 $define -o "$out/t/test-$variant" "$src/test/test-gld.c" "$out/t/log-$variant.o" "$out/stubs.o" "$out/t/trash.o"
done
# The hybrid: as the compositor program (its path set to the test's), and with the real path (another program).
mkdir -p "$out/log/hybrid"
for who in allowed other; do
  define="-DXENOS_GLD_TEST -DXENOS_GLD_HYBRID -DXENOS_GLD_STOCK=\"$out/t/fake\" -DXENOS_GLD_LOG_DIR=\"$out/log/hybrid\""
  [ $who = allowed ] && define="$define -DXENOS_GLD_HYBRID_PROGRAM=\"$out/t/test-hybrid-allowed\""
  $cc $define -c -o "$out/t/hlog-$who.o" "$src/src/xenos_gld_log.c"
  gcc $sdk -std=gnu99 -Wall -Wextra -O1 $define -o "$out/t/test-hybrid-$who" "$src/test/test-hybrid.c" "$out/t/hlog-$who.o" "$out/hybrid.o" "$out/stubs.o" "$out/t/trash.o"
done
# The WindowServer build on GLDriver (G3 "GPU alone"): the guard asked, GLDriver's list (never GLRendererFloat's) with a start.
for who in ws-armed ws-unarmed; do
  define="-DXENOS_GLD_TEST -DXENOS_GLD_HYBRID -DXENOS_GLD_WINDOWSERVER -DXENOS_GLD_RECT -DTEST_WS -DXENOS_GLD_FULL_SURFACE_LOG -DXENOS_GLD_STOCK=\"$out/t/fake\" -DXENOS_GLD_LOG_DIR=\"$out/log/hybrid\" -DXENOS_GLD_HYBRID_PROGRAM=\"$out/t/test-hybrid-$who\""
  $cc $define -c -o "$out/t/hlog-$who.o" "$src/src/xenos_gld_log.c"
  gcc $sdk -std=gnu99 -Wall -Wextra -O1 $define -o "$out/t/test-hybrid-$who" "$src/test/test-hybrid.c" "$out/t/hlog-$who.o" "$out/hybrid.o" "$out/stubs.o" "$out/t/trash.o"
done
for who in allowed other ws-armed ws-unarmed; do
  checks=$("$out/t/test-hybrid-$who" "$who") || { printf '%s\n' "$checks"; exit 1; }
  printf '%s\n' "$checks" | tail -1
done
echo "built $bundle and $hbundle"

# Tiger on the Xbox has no AltiVec: none of its instructions in what goes there.
for f in "$bundle/MacOS/$name" "$hbundle/MacOS/$hybrid" "$out/GLDriverXenosRefuse" "$out/gl-check" "$out/GLDriverXenosDraw" "$out/gl-draws" "$out/GLDriverXenosCheck" "$out/gl-compose" "$out/GLDriverXenosAttach" "$out/attach-probe" "$out/screen-write" "$out/GLDriverXenosDisplay" "$out/screen-draw" "$out/GLDriverXenos-ws" "$out/GLDriverXenos-pretend" "$out/pretend-program" "$out/GLDriverXenos-rect" "$out/rect-probe" "$out/GLDriverXenos-alone" "$out/cpu-probe" "$out/GLDriverXenos-alonews" "$out/GLDriverXenos-check" "$out/GLDriverXenos-alonepretend" "$out/ws-scene" "$out/g4-readback" "$out/upload-speed" "$out/frame-cost" "$out/g4-compositor-scanout" "$out/GLDriverXenos-live-scanout" "$out/GLDriverXenos-live-pair" "$out/GLDriverXenos-live-repeat" "$out/g4e-arm" "$out/GLDriverXenosSlots"; do
  otool -tV "$f" | grep -w -E 'stvewx|lvx|stvx|lvewx|lvsl|lvsr|mfvscr|mtvscr|vxor|vor|vand|vsplt[a-z]*|vperm|dst|dstst|dss' > "$out/altivec.txt" && { echo "AltiVec in $f"; exit 1; }
done
echo "no AltiVec"

# The exports: gld_exports.def (GLEngine's names), and Apple's renderer when a copy is given. exports.txt is
# only what the linker keeps.
defined() { nm -g "$1" | grep -v ' U ' | grep -v __mh_bundle_header | sed 's/.* //' | sort; }
defined "$bundle/MacOS/$name" > "$out/exports-built.txt"
sed -n 's/^GLD_EXPORT(\(.*\))$/_\1/p' "$src/src/gld_exports.def" | sort > "$out/exports-def.txt"
cmp "$out/exports-built.txt" "$out/exports-def.txt"
defined "$hbundle/MacOS/$hybrid" > "$out/exports-hybrid.txt"
cmp "$out/exports-hybrid.txt" "$out/exports-def.txt"
defined "$out/GLDriverXenosSlots" > "$out/exports-slots.txt"
cmp "$out/exports-slots.txt" "$out/exports-def.txt"
echo "exports: $(wc -l < "$out/exports-built.txt" | tr -d ' '), the names GLEngine looks up"
if [ -n "$stockfile" ]; then
  defined "$stockfile" | grep '^_gld' > "$out/exports-stock.txt"
  cmp "$out/exports-built.txt" "$out/exports-stock.txt"
  echo "exports: equal to $stockfile"
fi
if [ "${MAKE_GLD_RASTER:-}" = side ]; then
  echo "products at $(date +%H:%M:%S): App $(md5 -q "$out/GLDriverXenosApp"), AppG $(md5 -q "$out/GLDriverXenosAppG"), direct $(md5 -q "$out/GLDriverXenos-direct")"
  wait
  bad=0
  for k in 1 2 3; do
    tail -1 "$out/t/raster-$k.txt"
    [ "$(cat "$out/t/raster-$k.rc" 2>/dev/null)" = 0 ] && tail -1 "$out/t/raster-$k.txt" | grep -q "^test-raster: PASS" || bad=1
  done
  [ $bad = 0 ] && echo "test-raster: the three passes PASS at $(date +%H:%M:%S)" || { echo "test-raster: FAIL in the background passes"; exit 1; }
fi
