#!/bin/sh
# B0 on the G5 (LOG.md, "B0, VRSAVE in user mode"): build the probe from
# clean in ~/osx360-build/altivec/b0-tree (10.4 SDK, 10.4 target, ppc),
# show its stubs with otool, run it three times (V1, V2), fetch the binary
# and the outputs to out/b0/. Nothing here touches the Xbox.
# Usage: tools/g5-b0.sh (from altivec/).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
SSH="ssh -o IgnoreUnknown=UseKeychain"
R=osx360-build/altivec/b0-tree
out=$here/out/b0
rm -rf "$out"
mkdir -p "$out"

$SSH g5 "mkdir -p $R"
rsync -a -e "$SSH" "$here/b0/" "g5:$R/src/"
$SSH g5 "set -e; cd $R; uptime; rm -rf build; mkdir build
  # AV-1's flags (../Makefile): gcc-4.0, -mcpu=750, cpusubtype ALL, libgcc static: libSystem only.
  F='-arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -mcpu=750 -force_cpusubtype_ALL'
  gcc-4.0 \$F -O1 -Wall -W -Werror -c src/vrsave_stubs.s -o build/vrsave_stubs.o
  gcc-4.0 \$F -O1 -Wall -W -Werror -c src/vrsave.c -o build/vrsave.o
  gcc-4.0 \$F -static-libgcc build/vrsave.o build/vrsave_stubs.o -o build/vrsave
  echo '== otool'; otool -tv build/vrsave_stubs.o
  echo '== in vrsave.o, vector or float words:' \$(otool -tv build/vrsave.o | awk '{print \$2}' | grep -cE '^(v[a-z]|lv|stv|mfvscr|mtvscr|dst|dss|f[a-z]|lf|stf|mffs|mtfs)') \
       ', SPR words other than lr, ctr, xer:' \$(otool -tv build/vrsave.o | awk '{print \$2, \$3}' | grep -E '^m[ft]spr' | grep -cvE '(^| |,)(lr|ctr|xer)(,|\$)')
  echo '== file'; file build/vrsave; otool -h build/vrsave | tail -1; otool -L build/vrsave
  for i in 1 2 3; do ./build/vrsave > build/run\$i.txt; echo \"run \$i exit \$?\"; done
  md5 build/run1.txt build/run2.txt build/run3.txt
  md5 build/vrsave" > "$out/g5-build.txt" 2>&1 || { cat "$out/g5-build.txt"; exit 1; }
for f in vrsave run1.txt run2.txt run3.txt; do
  $SSH g5 "cat $R/build/$f" > "$out/$f"
done
chmod +x "$out/vrsave"
cat "$out/g5-build.txt"
cat "$out/run1.txt"
