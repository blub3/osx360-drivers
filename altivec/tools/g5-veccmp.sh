#!/bin/sh
# veccmp on the G5 (LOG.md, "veccmp"): build from clean in ~/osx360-build/altivec/veccmp-tree with
# AV-1's and b2b's flags (10.4u SDK, 10.4 target, ppc, cpusubtype ALL, -mcpu=750), count vector
# words in veccmp.o (must be 0), run it three times, fetch the binary and the outputs to out/veccmp/.
# Nothing here touches the Xbox. Usage: tools/g5-veccmp.sh (from altivec/).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
SSH="ssh -o IgnoreUnknown=UseKeychain"
R=osx360-build/altivec/veccmp-tree
out=$here/out/veccmp
rm -rf "$out"; mkdir -p "$out"
$SSH g5 "mkdir -p $R"
rsync -a --delete -e "$SSH" "$here/veclib/" "g5:$R/src/"
$SSH g5 "set -e; cd $R; uptime; rm -rf build; mkdir build
  F='-arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -mcpu=750 -force_cpusubtype_ALL'
  gcc-4.0 \$F -O1 -Wall -W -Werror -c src/veccmp.c -o build/veccmp.o
  gcc-4.0 \$F -static-libgcc build/veccmp.o -framework Accelerate -o build/veccmp
  echo '== in veccmp.o, vector words:' \$(otool -tv build/veccmp.o | awk '{print \$2}' | grep -cE '^(v[a-z]|lv[xesl]|stv|mfvscr|mtvscr|dst|dss)')
  echo '== file'; file build/veccmp; otool -h build/veccmp | tail -1; otool -L build/veccmp
  for i in 1 2 3; do ./build/veccmp > build/run\$i.txt; echo \"run \$i exit \$?\"; done
  md5 build/run1.txt build/run2.txt build/run3.txt build/veccmp" > "$out/g5-build.txt" 2>&1 || { cat "$out/g5-build.txt"; exit 1; }
for f in veccmp run1.txt run2.txt run3.txt; do $SSH g5 "cat $R/build/$f" > "$out/$f"; done
chmod +x "$out/veccmp"
cat "$out/g5-build.txt"
