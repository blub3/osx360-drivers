#!/bin/sh
# Builds XenosTestBench.app on the G5 (Mac OS X 10.5, Xcode 3.1, 10.4 SDK) for Tiger on the Xbox.
#   XenosTestBench/make-app.sh SOURCE_ROOT OUT_DIR [COMMIT]
# SOURCE_ROOT is the osx360-drivers tree; the app lands in OUT_DIR/XenosTestBench.app.
set -e
ROOT=${1:?usage: make-app.sh SOURCE_ROOT OUT_DIR [COMMIT]}
OUT=${2:?usage: make-app.sh SOURCE_ROOT OUT_DIR [COMMIT]}
COMMIT=${3:-unknown}
APP="$OUT/XenosTestBench.app"
FLAGS="-arch ppc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk -Wall -O2"
INCLUDES="-I $ROOT/libxenos -I $ROOT/XenosGPU/src -I $ROOT/XenosTestBench/src"
OBJ="$OUT/XenosTestBench.build"
rm -rf "$APP" "$OBJ"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$OBJ"
for f in xenos_cmd xenos_tests xenos_client xenos_driver_tests xenos_state xenos_edram xenos_shader xenos_context \
  xenos_backend_tiger xenos_staged_tests xenos_vertex_tests xenos_quad_tests xenos_2d xenos_2d_probe xenos_2d_tests xenos_2d_catalog; do
  gcc $FLAGS -std=c99 $INCLUDES -c "$ROOT/libxenos/$f.c" -o "$OBJ/$f.o"
done
gcc $FLAGS -std=c99 $INCLUDES -c "$ROOT/XenosGPU/src/XenosCommandCheck.c" -o "$OBJ/XenosCommandCheck.o"
for f in main XTBController XTBPixelView; do
  gcc $FLAGS -std=gnu99 $INCLUDES -DXTB_COMMIT="\"$COMMIT\"" -c "$ROOT/XenosTestBench/src/$f.m" -o "$OBJ/$f.o"
done
gcc $FLAGS -o "$APP/Contents/MacOS/XenosTestBench" "$OBJ"/*.o \
  -framework Cocoa -framework IOKit -framework CoreFoundation -lcrypto
cp "$ROOT/XenosTestBench/Info.plist" "$APP/Contents/Info.plist"
printf 'APPL????' > "$APP/Contents/PkgInfo"
cp "$ROOT/XenosTestBench/Resources/Tests.plist" "$APP/Contents/Resources/Tests.plist"
# The icon: classic icns types (16 to 128 pixels) that Tiger reads, made with tiff2icns from
# Resources/XenosTestBench-icon.png (the owner's artwork).
cp "$ROOT/XenosTestBench/Resources/XenosTestBench.icns" "$APP/Contents/Resources/XenosTestBench.icns"
plutil -lint "$APP/Contents/Info.plist" "$APP/Contents/Resources/Tests.plist"
rm -rf "$OBJ"
echo "built $APP ($COMMIT)"
