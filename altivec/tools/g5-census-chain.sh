#!/bin/sh
# The census for step A (LOG.md, "The census for step A"), host tests CC1 to
# CC5 on the G5: two builds from clean in a folder of their own
# (osx360-build/altivec/chain-tree, so the census's census-tree stays as it
# was staged), the key false (13 loads) and the key true with the cost group
# (14 loads, G13, n = COST); then the twin of the second build with emulation
# simulated for G08's 22 (sim/emu) and with one of them refused (sim/ref);
# everything fetched to out/census-chain/ and checked there by
# tools/census-chain-check.py. Nothing here touches the Xbox.
# Usage: tools/g5-census-chain.sh (from altivec/).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
SSH="ssh -o IgnoreUnknown=UseKeychain"
R=osx360-build/altivec/chain-tree
COST=${COST:-10000}
out=$here/out/census-chain
rm -rf "$out"
mkdir -p "$out/sim"

$SSH g5 uptime
CENSUS_G5DIR=$R CENSUS_OUT="$out/off" CHAIN=false COST=0 "$here/tools/g5-census.sh"
CENSUS_G5DIR=$R CENSUS_OUT="$out/on" CHAIN=true COST="$COST" "$here/tools/g5-census.sh"

$SSH g5 "set -e; cd $R/census/build
  rm -rf sim; mkdir -p sim/emu sim/ref
  while read g f c b label; do
    [ \$g = G13 ] && continue
    CENSUS_TWIN_EMULATE=83-104 ./census_twin \$f \$c \$b > sim/emu/\$g.txt 2> sim/emu/\$g.err
    CENSUS_TWIN_EMULATE=83-104 CENSUS_TWIN_REFUSE=88 ./census_twin \$f \$c \$b > sim/ref/\$g.txt 2> sim/ref/\$g.err
  done < run/loads.txt
  tar cf sim.tar sim" > "$out/sim/run.txt" 2>&1 || { cat "$out/sim/run.txt"; exit 1; }
$SSH g5 "cat $R/census/build/sim.tar" | tar xf - -C "$out"
$SSH g5 "cat osx360-build/altivec/mkext/booting-imports.txt" | awk '{ print $1 }' > "$out/booting-imports.txt"
python3 -I "$here/tools/census-chain-check.py" "$out" | tee "$out/check.txt"
