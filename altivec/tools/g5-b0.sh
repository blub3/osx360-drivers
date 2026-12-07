#!/bin/sh
# B0 and B0b on the G5 (LOG.md, "B0, VRSAVE in user mode", "B0b"): PROG=vrsave
# (B0, default) or PROG=b0b. Build the probe from
# clean in ~/osx360-build/altivec/b0-tree (10.4 SDK, 10.4 target, ppc),
# show its stubs with otool, run it three times (V1, V2), fetch the binary
# and the outputs to out/b0/. Nothing here touches the Xbox.
# Usage: tools/g5-b0.sh (from altivec/).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
SSH="ssh -o IgnoreUnknown=UseKeychain"
R=osx360-build/altivec/b0-tree
PROG=${PROG:-vrsave}
case "$PROG" in vrsave) out=$here/out/b0 ;; b0b) out=$here/out/b0b ;; *) echo "PROG is vrsave or b0b"; exit 2 ;; esac
rm -rf "$out"
mkdir -p "$out"

$SSH g5 "mkdir -p $R"
rsync -a -e "$SSH" "$here/b0/" "g5:$R/src/"
$SSH g5 "set -e; cd $R; uptime; rm -rf build; mkdir build
  # AV-1's flags (../Makefile): gcc-4.0, -mcpu=750, cpusubtype ALL, libgcc static: libSystem only.
  F='-arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -mcpu=750 -force_cpusubtype_ALL'
  gcc-4.0 \$F -O1 -Wall -W -Werror -c src/${PROG}_stubs.s -o build/${PROG}_stubs.o
  gcc-4.0 \$F -O1 -Wall -W -Werror -c src/$PROG.c -o build/$PROG.o
  gcc-4.0 \$F -static-libgcc build/$PROG.o build/${PROG}_stubs.o -o build/$PROG
  echo '== otool'; otool -tv build/${PROG}_stubs.o
  echo '== in $PROG.o, vector or float words:' \$(otool -tv build/$PROG.o | awk '{print \$2}' | grep -cE '^(v[a-z]|lv|stv|mfvscr|mtvscr|dst|dss|f[a-z]|lf|stf|mffs|mtfs)') \
       ', SPR words other than lr, ctr, xer:' \$(otool -tv build/$PROG.o | awk '{print \$2, \$3}' | grep -E '^m[ft]spr' | grep -cvE '(^| |,)(lr|ctr|xer)(,|\$)')
  echo '== file'; file build/$PROG; otool -h build/$PROG | tail -1; otool -L build/$PROG
  for i in 1 2 3; do ./build/$PROG > build/run\$i.txt; echo \"run \$i exit \$?\"; done
  md5 build/run1.txt build/run2.txt build/run3.txt
  md5 build/$PROG" > "$out/g5-build.txt" 2>&1 || { cat "$out/g5-build.txt"; exit 1; }
for f in $PROG run1.txt run2.txt run3.txt; do
  $SSH g5 "cat $R/build/$f" > "$out/$f"
done
chmod +x "$out/$PROG"
cat "$out/g5-build.txt"
cat "$out/run1.txt"
