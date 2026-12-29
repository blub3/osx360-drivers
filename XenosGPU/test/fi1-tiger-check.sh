#!/bin/bash
# fi1-tiger-check.sh [--dry]   (2026-12-29, gpusys; decision 135 (2)): Tiger's own check of the two test archives of
# XenosGPU 0.0.6d16 (G5 ~/osx360-build/gpusys/fi1/XFI0.MKE 4b41c478 and XFI1.MKE cb619a54, made by fi1-build.sh and
# compared by fi1-g5-check.sh) against dc2's archive (G5 dc4/XDC2.MKE 4b0ddf8b), under gpusys's claim on a running boot
# (the mkext composition rule), before either is staged. From dc4-tiger-check.sh (row 277's, PASS), with XenosGPU as the
# changed kext:
# - Copies the three archives from the G5 to /tmp/osx360-gpusys-fi1tc on the Xbox.
# - Tiger's mkextunpack of all three, every file compared (XFI0 against XDC2: only XenosGPU's plist and executable;
#   XFI1 against XFI0: only XenosGPU's plist), the plist diffs (CFBundleVersion 0.0.6d15 -> 0.0.6d16; the key
#   XenosGPUFullScreenFlipIdle true added), kextload -n -t of the old XenosGPU and of both new ones, and rule 9's no-load
#   link of the new executable with its dependencies resolved (kextload -n -z -a ... -s); T1 to T7.
# - Loads nothing, writes nothing outside /tmp/osx360-gpusys-fi1tc (removed at the end), restarts nothing.
# Only on the lead's word, after row 311. FI1_DESK and FI1_SSH replace the desk script and ssh (dry runs behind fakes).
set -u
dry=${1:-}
case $dry in ''|--dry) ;; *) echo "usage: fi1-tiger-check.sh [--dry]"; exit 2;; esac
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
D=${FI1_DESK:-$top/coordination/xbox/desk.sh}
S="${FI1_SSH:-ssh} -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
N0=4b41c47878e3f79780119b8a7948a32e; N1=cb619a541f038901363d7637d9fb9535; OLD=4b0ddf8bb0b2d9393b06b758fbbde69e
P0=4ead6305eac31db86ddb9efe4c9bb1c1; P1=c6cc4a6683ba53d1f3ed35f7f90f3a60; E=57540a3d7967e85e27fc93f1fdaa87b8
T=/tmp/osx360-gpusys-fi1tc
[ -x "$D" ] || { echo "FI1 STOP: no desk script (set FI1_DESK)"; exit 1; }
st=$("$D" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "FI1 STOP: the desk says quiet=yes"; exit 1; }
"$D" check gpusys > /dev/null 2>&1 || { echo "FI1 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
if [ "$dry" = --dry ]; then
  echo "DRY: desk: $(echo "$st" | head -4 | tr '\n' ' ' | cut -c1-200)"
  echo "DRY: would copy XFI0.MKE ($N0) and XFI1.MKE ($N1) from G5 fi1/ and XDC2.MKE ($OLD) from G5 dc4/ to $T,"
  echo "DRY: unpack all three with Tiger's mkextunpack, compare all files, diff XenosGPU's plists, kextload -n -t the old and"
  echo "DRY: both new XenosGPU, the link check and the no-load link of the new one (-n -z -a <loaded> -a XenosGPU@0x5a000000 -s),"
  echo "DRY: remove the folder; T1 to T7"
  exit 0
fi
$S xbox "rm -rf $T && mkdir $T" < /dev/null || { echo "FI1 STOP: no answer from the Xbox"; exit 1; }
$S g5 "cat ~/osx360-build/gpusys/fi1/XFI0.MKE" < /dev/null | $S xbox "cat > $T/x0.mkext"
$S g5 "cat ~/osx360-build/gpusys/fi1/XFI1.MKE" < /dev/null | $S xbox "cat > $T/x1.mkext"
$S g5 "cat ~/osx360-build/gpusys/dc4/XDC2.MKE" < /dev/null | $S xbox "cat > $T/base.mkext"
m=$($S xbox "cd $T && echo \"x0 \$(md5 -q x0.mkext) x1 \$(md5 -q x1.mkext) base \$(md5 -q base.mkext)\"" < /dev/null)
echo "copies: $m"
[ "$m" = "x0 $N0 x1 $N1 base $OLD" ] || { echo "FI1 STOP: the copies do not have the expected MD5s"; $S xbox "rm -rf $T" < /dev/null; exit 1; }
out=$($S xbox 'bash -s' <<'EOT'
cd /tmp/osx360-gpusys-fi1tc || exit 1
mkdir ua u0 u1
mkextunpack -d u0 x0.mkext > /dev/null 2>&1; echo "unpack XFI0: exit $?"
mkextunpack -d u1 x1.mkext > /dev/null 2>&1; echo "unpack XFI1: exit $?"
mkextunpack -d ua base.mkext > /dev/null 2>&1; echo "unpack the base: exit $?"
for t in ua u0 u1; do (cd $t && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > $t.list; cut -d' ' -f1 $t.list > $t.names; done
echo "files: base $(wc -l < ua.list | tr -d ' '), XFI0 $(wc -l < u0.list | tr -d ' '), XFI1 $(wc -l < u1.list | tr -d ' '); kexts: $(ls ua | wc -l | tr -d ' '), $(ls u0 | wc -l | tr -d ' ') and $(ls u1 | wc -l | tr -d ' ')"
echo "names the same: $(cmp -s ua.names u0.names && cmp -s ua.names u1.names && echo yes || echo NO)"
echo "XFI0 against the base:"; diff ua.list u0.list | grep '^>' | sed 's/^> /  /'
echo "XFI1 against XFI0:"; diff u0.list u1.list | grep '^>' | sed 's/^> /  /'
echo "plist diff, the base against XFI0:"; diff ua/XenosGPU.kext/Contents/Info.plist u0/XenosGPU.kext/Contents/Info.plist | sed 's/^/  /'
echo "plist diff, XFI0 against XFI1:"; diff u0/XenosGPU.kext/Contents/Info.plist u1/XenosGPU.kext/Contents/Info.plist | sed 's/^/  /'
echo "XenosGPU executables: old $(md5 -q ua/XenosGPU.kext/Contents/MacOS/XenosGPU) new $(md5 -q u0/XenosGPU.kext/Contents/MacOS/XenosGPU) $(md5 -q u1/XenosGPU.kext/Contents/MacOS/XenosGPU)"
echo "installed Xenos kexts: $(ls -d /System/Library/Extensions/Xenos* 2>/dev/null | tr '\n' ' ')"
echo "loaded: $(kextstat 2>/dev/null | grep -i xenos | awk '{print $6, $7}' | tr '\n' ' ')"
sudo chown -R root:wheel ua/XenosGPU.kext u0/XenosGPU.kext u1/XenosGPU.kext
kextload -n -t ua/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t old: /'
kextload -n -t u0/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t XFI0: /'
kextload -n -t u1/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t XFI1: /'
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
cd / && sudo rm -rf /tmp/osx360-gpusys-fi1tc && echo "removed /tmp/osx360-gpusys-fi1tc"
EOT
)
echo "$out"
# The verdict, every line of it from the block above.
bad=0
v() { if echo "$out" | grep -qE "$2"; then echo "PASS $1"; else echo "FAIL $1"; bad=1; fi; }
v "T1 XFI0 unpacked" '^unpack XFI0: exit 0$'
v "T1 XFI1 unpacked" '^unpack XFI1: exit 0$'
v "T1 the base unpacked" '^unpack the base: exit 0$'
v "T2 20 files each" '^files: base 20, XFI0 20, XFI1 20; '
v "T2 the names" '^names the same: yes$'
a=$(echo "$out" | sed -n '/^XFI0 against the base:/,/^XFI1 against XFI0:/p' | grep '^  \./' | sort)
want=$(printf '  ./XenosGPU.kext/Contents/Info.plist %s\n  ./XenosGPU.kext/Contents/MacOS/XenosGPU %s' "$P0" "$E" | sort)
[ "$a" = "$want" ] && echo "PASS T3 XFI0 against the base: only XenosGPU's plist ($P0) and executable ($E)" || { echo "FAIL T3 XFI0 against the base"; bad=1; }
b=$(echo "$out" | sed -n '/^XFI1 against XFI0:/,/^plist diff, the base/p' | grep '^  \./')
[ "$b" = "  ./XenosGPU.kext/Contents/Info.plist $P1" ] && echo "PASS T3 XFI1 against XFI0: only XenosGPU's plist ($P1)" || { echo "FAIL T3 XFI1 against XFI0"; bad=1; }
pd=$(echo "$out" | sed -n '/^plist diff, the base against XFI0:/,/^plist diff, XFI0 against XFI1:/p')
if [ "$(echo "$pd" | grep -c '^  [<>]')" = 2 ] && echo "$pd" | grep -q '^  < [[:space:]]*<string>0\.0\.6d15</string>$' && echo "$pd" | grep -q '^  > [[:space:]]*<string>0\.0\.6d16</string>$'; then
  echo "PASS T3 XFI0's plist: only CFBundleVersion 0.0.6d15 -> 0.0.6d16"; else echo "FAIL T3 XFI0's plist diff"; bad=1; fi
pk=$(echo "$out" | sed -n '/^plist diff, XFI0 against XFI1:/,/^XenosGPU executables:/p')
if [ "$(echo "$pk" | grep -c '^  [<>]')" = 2 ] && [ "$(echo "$pk" | grep -c '^  <')" = 0 ] && echo "$pk" | grep -q '^  > [[:space:]]*<key>XenosGPUFullScreenFlipIdle</key>$' && echo "$pk" | grep -q '^  > [[:space:]]*<true/>$'; then
  echo "PASS T3 XFI1's plist: only the key XenosGPUFullScreenFlipIdle true added"; else echo "FAIL T3 XFI1's plist diff"; bad=1; fi
v "T4 kextload -n -t valid, XFI0's XenosGPU" '^kextload -n -t XFI0: .*appears to be valid'
v "T4 kextload -n -t valid, XFI1's XenosGPU" '^kextload -n -t XFI1: .*appears to be valid'
v "T5 the link check (-n -t -z) valid" '^link check new: .*(appears to be valid|appears to be loadable|no problems)'
v "T6 the no-load link: exit 0" '^no-load link: exit 0$'
v "T6 XenosGPU's own symbol file written" '^symbol file: [0-9]+ fish\.goldfish64\.osx360\.XenosGPU\.sym$'
v "T6 no error or undefined symbol" '^no-load link error lines: 0$'
v "T7 nothing left" '^removed /tmp/osx360-gpusys-fi1tc$'
[ $bad = 0 ] && echo "fi1 tiger check: PASS" || echo "fi1 tiger check: FAIL"
exit $bad
