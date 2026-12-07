#!/bin/sh
# B2B on the G5 (LOG.md, "B2B: the 22 back to back"): generate the stubs on
# the PC (tools/b2b-gen.py), build from clean in
# ~/osx360-build/altivec/b2b-tree with AV-1's flags (10.4 SDK, 10.4 target,
# ppc, cpusubtype ALL, -mcpu=750), save otool's disassembly of the groups,
# run the program three times in each mode (default, -cold, -yield), fetch the binary and the outputs
# to out/b2b/. Nothing here touches the Xbox.
# Usage: tools/g5-b2b.sh (from altivec/).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
SSH="ssh -o IgnoreUnknown=UseKeychain"
R=osx360-build/altivec/b2b-tree
out=$here/out/b2b
python3 -I "$here/tools/b2b-gen.py"
rm -rf "$out"
mkdir -p "$out"

$SSH g5 "mkdir -p $R"
rsync -a --delete -e "$SSH" "$here/b2b/" "g5:$R/src/"
$SSH g5 "set -e; cd $R; uptime; rm -rf build; mkdir build
  F='-arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -mcpu=750 -force_cpusubtype_ALL'
  gcc-4.0 \$F -c src/b2b_groups.s -o build/b2b_groups.o
  gcc-4.0 \$F -O1 -Wall -W -Werror -Isrc -c src/b2b.c -o build/b2b.o
  gcc-4.0 \$F -static-libgcc build/b2b.o build/b2b_groups.o -o build/b2b
  otool -tv build/b2b_groups.o > build/groups-disasm.txt
  echo '== in b2b.o, vector or float words:' \$(otool -tv build/b2b.o | awk '{print \$2}' | grep -cE '^(v[a-z]|lv|stv|mfvscr|mtvscr|dst|dss|f[a-z]|lf|stf|mffs|mtfs)')
  echo '== file'; file build/b2b; otool -h build/b2b | tail -1; otool -L build/b2b
  for i in 1 2 3; do ./build/b2b > build/run\$i.txt; echo \"run \$i exit \$?\"; done
  for i in 1 2 3; do ./build/b2b -cold > build/cold\$i.txt; echo \"cold \$i exit \$?\"; done
  for i in 1 2 3; do /usr/bin/time ./build/b2b -yield > build/yield\$i.txt; echo \"yield \$i exit \$?\"; done
  md5 build/run1.txt build/run2.txt build/run3.txt build/cold1.txt build/cold2.txt build/cold3.txt build/yield1.txt build/yield2.txt build/yield3.txt
  md5 build/b2b" > "$out/g5-build.txt" 2>&1 || { cat "$out/g5-build.txt"; exit 1; }
for f in b2b groups-disasm.txt run1.txt run2.txt run3.txt cold1.txt cold2.txt cold3.txt yield1.txt yield2.txt yield3.txt; do
  $SSH g5 "cat $R/build/$f" > "$out/$f"
done
chmod +x "$out/b2b"
cat "$out/g5-build.txt"
