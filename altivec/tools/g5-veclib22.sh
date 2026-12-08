#!/bin/sh
# Copied to the G5 and run there: scp tools/g5-veclib22.sh g5:osx360-build/altivec/veclib/c22.sh; ssh g5 sh osx360-build/altivec/veclib/c22.sh
# On the G5: per text symbol of Apple's vector libraries (ppc slice), count the 22 words
# and all vector words. Output only counts, never the disassembly.
V=/System/Library/Frameworks/Accelerate.framework/Frameworks
O=$HOME/osx360-build/altivec/veclib
cd $O || exit 1
for L in $V/vImage.framework/Versions/A/vImage $V/vecLib.framework/Versions/A/libvDSP.dylib $V/vecLib.framework/Versions/A/libvMisc.dylib $V/vecLib.framework/Versions/A/libBLAS.dylib; do
  n=$(basename $L)
  otool -arch ppc -tV $L | awk -v lib=$n '
    BEGIN { split("vmhaddshs vmhraddshs vmladduhm vmsummbm vmsumshm vmsumshs vmsumubm vmsumuhm vmsumuhs vmulesb vmulesh vmuleub vmuleuh vmulosb vmulosh vmuloub vmulouh vsumsws vsum2sws vsum4sbs vsum4shs vsum4ubs", a, " "); for (i in a) t[a[i]] = 1 }
    /^[_A-Za-z.$][^ \t]*:$/ { flush(); sym = substr($0, 1, length($0) - 1); next }
    { m = $2; if (m in t) { c22++; w[m]++ } if (m ~ /^(v[a-z]|lvx|lve|lvs|stvx|stve|mfvscr|mtvscr|dst|dss)/) nv++ }
    function flush(  k, s) { if (sym != "" && (c22 || nv)) { s = ""; for (k in w) s = s " " k "=" w[k]; print lib, sym, c22 + 0, nv + 0, s } c22 = 0; nv = 0; delete w }
    END { flush() }'
done > census22.txt
wc -l census22.txt; awk '$3 > 0' census22.txt | wc -l
