#!/bin/bash
# q3-native-build.sh (gpu, 2026-12-29; docs/gpu-q3-native-modules-plan.md; the owner's "Yes, fetch them", desk log 08:21:43,
# covers the fetch and this build): Quake 3's native cgame and qagame modules for Tiger, built on the G5 from id's GPL source
# fetched by q3-native-fetch.sh. Run on this computer. It checks the G5's load, copies the fetched folder and our two files
# (q3-native-entry.c, q3-native-load.c) into ~/osx360-build/gpu/q3native/ (gpu's G5 folder: src/ is replaced), builds
# under nice with the flags of our GLD for Tiger (XenosGLD/make-gld.sh's sdk), links each bundle with id's Mac link flags
# (-bundle -undefined error), and checks it: the warnings counted, otool -L, the four entry names by nm, and
# q3-native-load (dlopen and dlsym of both spellings; nothing in the module is called). The products stay on the G5;
# their md5s and the checks go to gpu-work/q3native-<time>/ here. Nothing is run on this computer from id's source.
# Usage: q3-native-build.sh [--dry]
set -u
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
man=$here/q3-native-manifest.txt
commit=$(sed -n 's/^# id-Software\/Quake-III-Arena at commit \([0-9a-f]\{40\}\) .*/\1/p' "$man")
dl=$top/gpu-work/dl-q3-gpl-${commit:0:8}
CG=$(sed -n 's/^# cgame sources (in this order): //p' "$man"); QG=$(sed -n 's/^# qagame sources (in this order): //p' "$man")
S="-o IgnoreUnknown=UseKeychain"; G=osx360-build/gpu/q3native
DRY=0; [ "${1:-}" = --dry ] && DRY=1
g5() { if [ $DRY = 1 ]; then echo "DRY g5: $1" | cut -c1-300; else timeout 1800 ssh $S -n g5 "$1"; fi; }
[ -n "$CG" ] && [ -n "$QG" ] || { echo "no source lists in the manifest"; exit 2; }
# the fetched folder must still hold exactly the manifest's files with their blob ids
n=0; while read -r path size blob mod; do case $path in ''|'#'*) continue;; esac; n=$((n + 1))
  [ "$(git hash-object "$dl/$path" 2>/dev/null)" = "$blob" ] || { echo "the fetched file differs or is missing: $path"; exit 2; }
done < "$man"
[ "$(find "$dl" -type f | wc -l)" = "$n" ] || { echo "the fetched folder holds other files"; exit 2; }
out=$top/gpu-work/q3native-$(date +%m%d-%H%M); [ $DRY = 1 ] && out=$(mktemp -d); mkdir -p "$out"
echo "== $(date +%H:%M:%S) the fetched folder checked: $n files equal the manifest" | tee "$out/build.txt"
load=$(g5 "sysctl -n vm.loadavg" | awk '{print $2}'); [ $DRY = 1 ] && load=0.00
echo "== the G5's load average (1 min): $load" | tee -a "$out/build.txt"
awk -v l="$load" 'BEGIN { exit !(l + 0 < 1.0) }' || { echo "the G5 is busy (load $load): stopped" | tee -a "$out/build.txt"; exit 1; }
g5 "rm -rf ~/$G/src ~/$G/out && mkdir -p ~/$G/src ~/$G/out && echo staged folder"
if [ $DRY = 1 ]; then echo "DRY copy the fetched folder and q3-native-entry.c, q3-native-load.c to g5:~/$G/src"; else
  (cd "$dl" && tar cf - .) | timeout 300 ssh $S g5 "cd ~/$G/src && tar xf -" || { echo "copy failed"; exit 1; }
  timeout 60 ssh $S g5 "cat > ~/$G/src/q3-native-entry.c" < "$here/q3-native-entry.c" || exit 1
  timeout 60 ssh $S g5 "cat > ~/$G/src/q3-native-load.c" < "$here/q3-native-load.c" || exit 1
fi
sdk="-arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk"
# -mno-fused-madd (12-29, before any hardware row): gcc on the PowerPC fuses a multiply and an add into one instruction with
# one rounding; the qvm interpreter rounds each operation by itself. Without the fusion the native modules' float results
# follow the interpreter's, so a round's pictures can be compared byte for byte with the qvm's.
cf="$sdk -O2 -fno-strict-aliasing -mno-fused-madd -DMACOS_X -Wall -Wno-four-char-constants -Wno-unknown-pragmas"
for m in cgame qagame; do
  [ $m = cgame ] && list=$CG || list=$QG
  echo "== $(date +%H:%M:%S) $m: $(echo $list | wc -w) id sources and q3-native-entry.c" | tee -a "$out/build.txt"
  g5 "cd ~/$G/src && mkdir -p ../out/$m.bundle/Contents/MacOS && gcc --version | head -1 && nice -n 10 gcc $cf -bundle -undefined error -o ../out/$m.bundle/Contents/MacOS/$m $list q3-native-entry.c > ../out/$m-warnings.txt 2>&1; echo exit \$?; echo warning lines \$(grep -c 'warning:' ../out/$m-warnings.txt); echo error lines \$(grep -c 'error:' ../out/$m-warnings.txt)" | tee -a "$out/build.txt"
done
g5 "cd ~/$G/src && gcc -arch ppc -O2 -o ../out/q3-native-load q3-native-load.c && cd ../out && for m in cgame qagame; do f=\$m.bundle/Contents/MacOS/\$m; echo \"\$m: \$(md5 -q \$f) \$(stat -f %z \$f) bytes\"; file \$f | sed 's/^[^:]*: //'; otool -L \$f | tail -n +2; nm -g \$f | grep -E ' T _+(dllEntry|vmMain)\$'; ./q3-native-load \$f; echo load exit \$?; done" | sed 's#/Users/[^/]*/#~/#g' | tee -a "$out/build.txt"
g5 "cd ~/$G/out && cat cgame-warnings.txt qagame-warnings.txt" | sed 's#/Users/[^/]*/#~/#g' > "$out/warnings.txt"
echo "== $(date +%H:%M:%S) done; the products on the G5 in ~/$G/out; the record ${out#$top/}" | tee -a "$out/build.txt"
