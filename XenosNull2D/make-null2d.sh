#!/bin/sh
# Build the null 2D plug-in and its test with the G5's gcc.   make-null2d.sh SOURCE_DIR OUTPUT_DIR
set -e
src=$1/XenosNull2D; out=$2
[ -f "$src/src/xenos_null2d.c" ] && [ -n "$out" ] || { echo "usage: make-null2d.sh SOURCE_DIR OUTPUT_DIR"; exit 2; }
rm -rf "$out"; mkdir -p "$out/log"
sdk="-arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk"
cc="gcc $sdk -std=c99 -Wall -Wextra -O2"
printf '_XenosNull2DFactory\n' > "$out/exports.txt"
plugin() { # name, defines: builds $out/NAME.plugin
  mkdir -p "$out/$1.plugin/Contents/MacOS"
  $cc $2 -bundle -Wl,-exported_symbols_list,"$out/exports.txt" -framework CoreFoundation \
    -o "$out/$1.plugin/Contents/MacOS/XenosNull2D" "$src/src/xenos_null2d.c"
  cp "$src/Info.plist.in" "$out/$1.plugin/Contents/Info.plist"
  plutil -lint "$out/$1.plugin/Contents/Info.plist" > /dev/null
}
plugin XenosNull2D ""
plugin test-other "-DXENOS_NULL2D_LOG_DIR=\"$out/log\""
plugin test-ours "-DXENOS_NULL2D_LOG_DIR=\"$out/log\" -DXENOS_NULL2D_CLASS=\"IOFramebuffer\""
gcc $sdk -std=gnu99 -Wall -Wextra -framework IOKit -framework CoreFoundation -o "$out/test-null2d" "$src/test/test-null2d.c"
b="$out/XenosNull2D.plugin/Contents/MacOS/XenosNull2D"
otool -tV "$b" | grep -w -E 'lvx|stvx|stvewx|lvewx|vxor|vperm|dst|dss' && { echo "AltiVec"; exit 1; }
[ "$(nm -g "$b" | grep -v ' U ' | grep -v __mh_bundle_header | sed 's/.* //')" = _XenosNull2DFactory ] || { echo "exports"; exit 1; }
otool -L "$b" | tail -n +2 | grep -v -E 'libSystem.B.dylib|CoreFoundation.framework' && { echo "another library"; exit 1; }
echo "built $out/XenosNull2D.plugin: one export, libSystem and CoreFoundation only, no AltiVec"
