#!/bin/sh
# AV-3 census on the G5: build the kext AVCensus (one bundle per load, run/g00
# to g12) and its twin from clean, run the twin twice over every load's range
# and twice over all words, run the checks, fetch everything to out/census/.
# Nothing here touches the Xbox. Usage: tools/g5-census.sh (from altivec/).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
SSH="ssh -o IgnoreUnknown=UseKeychain"
# HALVE="G05" builds that group as two loads (census/Makefile); CENSUS_OUT
# another output folder on the PC, so that a test does not replace the
# bundles that were staged on the Xbox; CENSUS_G5DIR another folder on the G5
# (default the census's, census-tree). CHAIN=true sets the plist key
# AVCensusChain (step A), COST=n adds G13, the cost group, VRSAVE=1 adds G14,
# VRSAVE in supervisor mode (census/Makefile).
R=${CENSUS_G5DIR:-osx360-build/altivec/census-tree}
case "$R" in osx360-build/altivec/*) ;; *) echo "CENSUS_G5DIR must be under osx360-build/altivec/"; exit 2 ;; esac
HALVE=${HALVE:-}
CHAIN=${CHAIN:-false}
COST=${COST:-0}
VRSAVE=${VRSAVE:-0}
case "$VRSAVE" in 0|1) ;; *) echo "VRSAVE is 0 or 1"; exit 2 ;; esac
case "$CHAIN" in true|false) ;; *) echo "CHAIN is true or false"; exit 2 ;; esac
case "$COST" in *[!0-9]*|'') echo "COST is a number"; exit 2 ;; esac
out=${CENSUS_OUT:-$here/out/census}
mkdir -p "$out"

# Tiger's kernel as the Xbox boots it (MD5 from osx360-drivers/docs/gpu-panic-and-interrupts.md).
K='$HOME/osx360-build/kernel/mach_kernel.tiger'
KMD5=def99c6ef0231ea3c2a627dd26201371

$SSH g5 "mkdir -p $R/common"
rsync -a -e "$SSH" "$here/census" "$here/instructions.tsv" "g5:$R/"
rsync -a -e "$SSH" "$here/../common/kmod_info.c" "g5:$R/common/"

$SSH g5 "set -e; cd $R/census
  test \"\$(md5 -q $K)\" = $KMD5 || { echo 'kernel MD5 differs'; exit 1; }
  hook=\$(nm $K | awk '\$3 == \"_perfTrapHook\" { print \$1 }')
  h=\$((0x\$hook)); ha=\$(( (h + 0x8000) >> 16 )); lo=\$(( h & 0xFFFF ))
  pat1=\$(printf 'lis\tr2,0x%x' \$ha); pat2=\$(printf 'lwz\tr12,0x%x(r2)' \$lo)
  code=\$(otool -tv -p _trap $K | awk -v a=\"\$pat1\" -v b=\"\$pat2\" '
    { line = \$2 \"\t\" \$3 } prev == a && line == b { print paddr; exit } { prev = line; paddr = \$1 }')
  test -n \"\$code\" || { echo 'hook load not found in _trap'; exit 1; }
  echo \"kernel md5 $KMD5 perfTrapHook 0x\$hook trap code 0x\$code\"
  uptime
  nice make SDK=\$HOME/osx360-build/osx360-drivers/MacPPCKernelSDK/Headers HOOK=\$h TRAPCODE=\$((0x\$code)) HALVE='$HALVE' CHAIN=$CHAIN COST=$COST VRSAVE=$VRSAVE clean all check
  ./build/hooktest > build/hooktest.txt || { cat build/hooktest.txt; echo 'hooktest failed'; exit 1; }
  echo \"hooktest: \$(tail -1 build/hooktest.txt)\"
  ./build/census_twin > build/twin1.txt
  ./build/census_twin > build/twin2.txt
  md5 build/twin1.txt build/twin2.txt
  mkdir -p build/twin
  while read g f c b label; do
    if [ \$g = G13 ]; then   # the cost group: timings differ from run to run, so one run
      CENSUS_TWIN_COST=$COST ./build/census_twin \$f \$c \$b > build/twin/\$g-1.txt 2> build/twin/\$g-1.err
      continue
    fi
    if [ \$g = G14 ]; then   # G14 in user mode, twice; and once with record 9 refused (G3)
      for k in 1 2; do CENSUS_TWIN_VR=1 ./build/census_twin \$f \$c \$b > build/twin/\$g-\$k.txt 2> build/twin/\$g-\$k.err; done
      cmp -s build/twin/\$g-1.txt build/twin/\$g-2.txt || { echo \"twin \$g: the two runs differ\"; exit 1; }
      CENSUS_TWIN_VR=1 CENSUS_TWIN_VRREFUSE=9 ./build/census_twin \$f \$c \$b > build/twin/\$g-ref.txt 2> build/twin/\$g-ref.err
      continue
    fi
    for k in 1 2; do ./build/census_twin \$f \$c \$b > build/twin/\$g-\$k.txt; done
    cmp -s build/twin/\$g-1.txt build/twin/\$g-2.txt || { echo \"twin \$g: the two runs differ\"; exit 1; }
  done < build/run/loads.txt
  echo \"twin by load: \$(ls build/twin/*-2.txt | wc -l | tr -d ' ') loads, each run twice, the runs identical\"
  nm -g $K | awk 'NF == 3 { print \$3 }' | sort -u > build/kernel-syms.txt
  awk '{ print \$1 }' build/imports.txt | sort -u | comm -23 - build/kernel-syms.txt > build/imports-missing.txt
  echo \"K3 imports not defined in Tiger's kernel: \$(wc -l < build/imports-missing.txt)\"
  cd build && tar cf census-out.tar run words.txt groups.txt imports.txt imports-missing.txt twin1.txt twin2.txt twin hooktest.txt" > "$out/build.txt" 2>&1 || { cat "$out/build.txt"; exit 1; }
rm -rf "$out/run" "$out/twin"
$SSH g5 "cat $R/census/build/census-out.tar" | tar xf - -C "$out"
grep -E '^(kernel|K1|K2|K3|K4|twin|MD5|hooktest)' "$out/build.txt" || true
md5sum "$out/run/g00/AVCensus.kext/Contents/MacOS/AVCensus" | sed 's/ .*/  AVCensus (G00 to G13)/'
[ ! -d "$out/run/g14" ] || md5sum "$out/run/g14/AVCensus.kext/Contents/MacOS/AVCensus" | sed 's/ .*/  AVCensus-g14 (G14)/'
