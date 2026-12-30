#!/bin/bash
# fi2-tiger-check.sh [--dry]   (2026-12-30, gpusys; the lead's order of 01:51, item (3)): Tiger's own check of the two
# flip-key archives rebased on pb3's archive (G5 ~/osx360-build/gpusys/fi2/XFP0.MKE 803d93b2 and XFP1.MKE 8f55ad76, made
# by fi2-build.sh and compared by fi2-g5-check.sh) against pb3's archive (G5 fi2/XPB3.MKE 47cca0a9, platform's), under
# gpusys's claim on a running boot (the mkext composition rule), before either is staged. fi1-tiger-check.sh with the
# names, the G5 folder and the base changed (XenosGPU's plists and executable are XFI0's and XFI1's, byte for byte):
# - Copies the three archives from the G5 to /tmp/osx360-gpusys-fi2tc on the Xbox.
# - Tiger's mkextunpack of all three, every file compared (XFP0 against XPB3: only XenosGPU's plist and executable;
#   XFP1 against XFP0: only XenosGPU's plist), the plist diffs (CFBundleVersion 0.0.6d15 -> 0.0.6d16; the key
#   XenosGPUFullScreenFlipIdle true added), kextload -n -t of the old XenosGPU and of both new ones, and rule 9's no-load
#   link of the new executable with its dependencies resolved (kextload -n -z -a ... -s); T1 to T7. The link resolves
#   against the kexts the running boot has loaded: on dc2's boot its XenonPlatform, on a pb3 boot 0.0.5d34.
# - Loads nothing, writes nothing outside /tmp/osx360-gpusys-fi2tc (removed at the end), restarts nothing.
# Only on the lead's word. FI2_DESK and FI2_SSH replace the desk script and ssh (dry runs behind fakes).
set -u; export LC_ALL=C
dry=${1:-}
case $dry in ''|--dry) ;; *) echo "usage: fi2-tiger-check.sh [--dry]"; exit 2;; esac
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
D=${FI2_DESK:-$top/coordination/xbox/desk.sh}
S="${FI2_SSH:-ssh} -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
N0=803d93b21dec6d691245b6c551fbec00; N1=8f55ad76a2fe15c5fcd65c1076eef1c4; OLD=47cca0a9d5efdb7460740af7e8690d0e
P0=4ead6305eac31db86ddb9efe4c9bb1c1; P1=c6cc4a6683ba53d1f3ed35f7f90f3a60; E=57540a3d7967e85e27fc93f1fdaa87b8
T=/tmp/osx360-gpusys-fi2tc
[ -x "$D" ] || { echo "FI2 STOP: no desk script (set FI2_DESK)"; exit 1; }
st=$("$D" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "FI2 STOP: the desk says quiet=yes"; exit 1; }
"$D" check gpusys > /dev/null 2>&1 || { echo "FI2 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
if [ "$dry" = --dry ]; then
  echo "DRY: desk: $(echo "$st" | head -4 | tr '\n' ' ' | cut -c1-200)"
  echo "DRY: would copy XFP0.MKE ($N0) and XFP1.MKE ($N1) from G5 fi2/ and XPB3.MKE ($OLD) from G5 fi2/ to $T,"
  echo "DRY: unpack all three with Tiger's mkextunpack, compare all files, diff XenosGPU's plists, kextload -n -t the old and"
  echo "DRY: both new XenosGPU, the link check and the no-load link of the new one (-n -z -a <loaded> -a XenosGPU@0x5a000000 -s),"
  echo "DRY: remove the folder; T1 to T7"
  exit 0
fi
$S xbox "rm -rf $T && mkdir $T" < /dev/null || { echo "FI2 STOP: no answer from the Xbox"; exit 1; }
$S g5 "cat ~/osx360-build/gpusys/fi2/XFP0.MKE" < /dev/null | $S xbox "cat > $T/x0.mkext"
$S g5 "cat ~/osx360-build/gpusys/fi2/XFP1.MKE" < /dev/null | $S xbox "cat > $T/x1.mkext"
$S g5 "cat ~/osx360-build/gpusys/fi2/XPB3.MKE" < /dev/null | $S xbox "cat > $T/base.mkext"
m=$($S xbox "cd $T && echo \"x0 \$(md5 -q x0.mkext) x1 \$(md5 -q x1.mkext) base \$(md5 -q base.mkext)\"" < /dev/null)
echo "copies: $m"
[ "$m" = "x0 $N0 x1 $N1 base $OLD" ] || { echo "FI2 STOP: the copies do not have the expected MD5s"; $S xbox "rm -rf $T" < /dev/null; exit 1; }
out=$($S xbox 'bash -s' <<'EOT'
cd /tmp/osx360-gpusys-fi2tc || exit 1
mkdir ua u0 u1
mkextunpack -d u0 x0.mkext > /dev/null 2>&1; echo "unpack XFP0: exit $?"
mkextunpack -d u1 x1.mkext > /dev/null 2>&1; echo "unpack XFP1: exit $?"
mkextunpack -d ua base.mkext > /dev/null 2>&1; echo "unpack the base: exit $?"
for t in ua u0 u1; do (cd $t && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $t.list; cut -d' ' -f1 $t.list > $t.names; done
echo "files: base $(wc -l < ua.list | tr -d ' '), XFP0 $(wc -l < u0.list | tr -d ' '), XFP1 $(wc -l < u1.list | tr -d ' '); kexts: $(ls ua | wc -l | tr -d ' '), $(ls u0 | wc -l | tr -d ' ') and $(ls u1 | wc -l | tr -d ' ')"
echo "names the same: $(cmp -s ua.names u0.names && cmp -s ua.names u1.names && echo yes || echo NO)"
echo "XFP0 against the base:"; diff ua.list u0.list | grep '^>' | sed 's/^> /  /'
echo "XFP1 against XFP0:"; diff u0.list u1.list | grep '^>' | sed 's/^> /  /'
echo "plist diff, the base against XFP0:"; diff ua/XenosGPU.kext/Contents/Info.plist u0/XenosGPU.kext/Contents/Info.plist | sed 's/^/  /'
echo "plist diff, XFP0 against XFP1:"; diff u0/XenosGPU.kext/Contents/Info.plist u1/XenosGPU.kext/Contents/Info.plist | sed 's/^/  /'
echo "XenosGPU executables: old $(md5 -q ua/XenosGPU.kext/Contents/MacOS/XenosGPU) new $(md5 -q u0/XenosGPU.kext/Contents/MacOS/XenosGPU) $(md5 -q u1/XenosGPU.kext/Contents/MacOS/XenosGPU)"
echo "installed Xenos kexts: $(ls -d /System/Library/Extensions/Xenos* 2>/dev/null | tr '\n' ' ')"
echo "loaded: $(kextstat 2>/dev/null | grep -i xenos | awk '{print $6, $7}' | tr '\n' ' ')"
sudo chown -R root:wheel ua/XenosGPU.kext u0/XenosGPU.kext u1/XenosGPU.kext
kextload -n -t ua/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t old: /'
kextload -n -t u0/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t XFP0: /'
kextload -n -t u1/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t XFP1: /'
# Rule 9: Tiger's no-load link of the changed kext with its dependencies resolved (as gs1-part0.sh has it): the loaded
# kexts' addresses given with -a, XenosGPU itself (loaded at 0.0.6d15) left out of them, the new one linked at 0x5a000000
# and its symbols written; nothing is loaded. One executable serves both archives.
echo "== link check"
sudo kextload -n -t -z u0/XenosGPU.kext 2>&1 | grep -v sudo: | tail -3 | sed 's/^/link check new: /'
id=fish.goldfish64.osx360.XenosGPU
loaded=$(kextstat | awk 'NR > 1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
others=$(echo $loaded | sed "s/ *-a $id@[^ ]*//")
echo "loaded kexts given: $(echo $others | wc -w | awk '{print $1 / 2}')"
mkdir sym
sudo kextload -n -z $others -a $id@0x5a000000 -s sym u0/XenosGPU.kext > sym.out 2>&1; echo "no-load link: exit $?"
tail -3 sym.out | sed 's/^/no-load link says: /'
echo "no-load link error lines: $(grep -ci 'error\|undefined\|not valid' sym.out)"
ls -l sym | awk 'NR > 1 {print "symbol file: " $5 " " $9}'
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' | tr '\n' ' ' | sed 's/^/kexts after: /'; echo
cd / && sudo rm -rf /tmp/osx360-gpusys-fi2tc && echo "removed /tmp/osx360-gpusys-fi2tc"
EOT
)
echo "$out"
# The verdict, every line of it from the block above.
bad=0
v() { if echo "$out" | grep -qE "$2"; then echo "PASS $1"; else echo "FAIL $1"; bad=1; fi; }
v "T1 XFP0 unpacked" '^unpack XFP0: exit 0$'
v "T1 XFP1 unpacked" '^unpack XFP1: exit 0$'
v "T1 the base unpacked" '^unpack the base: exit 0$'
v "T2 20 files each" '^files: base 20, XFP0 20, XFP1 20; '
v "T2 the names" '^names the same: yes$'
a=$(echo "$out" | sed -n '/^XFP0 against the base:/,/^XFP1 against XFP0:/p' | grep '^  \./' | sort)
want=$(printf '  ./XenosGPU.kext/Contents/Info.plist %s\n  ./XenosGPU.kext/Contents/MacOS/XenosGPU %s' "$P0" "$E" | sort)
[ "$a" = "$want" ] && echo "PASS T3 XFP0 against the base: only XenosGPU's plist ($P0) and executable ($E)" || { echo "FAIL T3 XFP0 against the base"; bad=1; }
b=$(echo "$out" | sed -n '/^XFP1 against XFP0:/,/^plist diff, the base/p' | grep '^  \./')
[ "$b" = "  ./XenosGPU.kext/Contents/Info.plist $P1" ] && echo "PASS T3 XFP1 against XFP0: only XenosGPU's plist ($P1)" || { echo "FAIL T3 XFP1 against XFP0"; bad=1; }
pd=$(echo "$out" | sed -n '/^plist diff, the base against XFP0:/,/^plist diff, XFP0 against XFP1:/p')
if [ "$(echo "$pd" | grep -c '^  [<>]')" = 2 ] && echo "$pd" | grep -q '^  < [[:space:]]*<string>0\.0\.6d15</string>$' && echo "$pd" | grep -q '^  > [[:space:]]*<string>0\.0\.6d16</string>$'; then
  echo "PASS T3 XFP0's plist: only CFBundleVersion 0.0.6d15 -> 0.0.6d16"; else echo "FAIL T3 XFP0's plist diff"; bad=1; fi
pk=$(echo "$out" | sed -n '/^plist diff, XFP0 against XFP1:/,/^XenosGPU executables:/p')
if [ "$(echo "$pk" | grep -c '^  [<>]')" = 2 ] && [ "$(echo "$pk" | grep -c '^  <')" = 0 ] && echo "$pk" | grep -q '^  > [[:space:]]*<key>XenosGPUFullScreenFlipIdle</key>$' && echo "$pk" | grep -q '^  > [[:space:]]*<true/>$'; then
  echo "PASS T3 XFP1's plist: only the key XenosGPUFullScreenFlipIdle true added"; else echo "FAIL T3 XFP1's plist diff"; bad=1; fi
v "T4 kextload -n -t valid, XFP0's XenosGPU" '^kextload -n -t XFP0: .*appears to be valid'
v "T4 kextload -n -t valid, XFP1's XenosGPU" '^kextload -n -t XFP1: .*appears to be valid'
v "T5 the link check (-n -t -z) valid" '^link check new: .*(appears to be valid|appears to be loadable|no problems)'
v "T6 the no-load link: exit 0" '^no-load link: exit 0$'
v "T6 XenosGPU's own symbol file written" '^symbol file: [0-9]+ fish\.goldfish64\.osx360\.XenosGPU\.sym$'
v "T6 no error or undefined symbol" '^no-load link error lines: 0$'
v "T7 nothing left" '^removed /tmp/osx360-gpusys-fi2tc$'
[ $bad = 0 ] && echo "fi2 tiger check: PASS" || echo "fi2 tiger check: FAIL"
exit $bad
