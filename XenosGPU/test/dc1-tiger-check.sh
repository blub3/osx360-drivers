#!/bin/bash
# dc1-tiger-check.sh [--dry] (2026-12-29, gpusys; the default candidate's step 3, entry dc1, decisions 116 and 117): Tiger's own
# check of XDC1.MKE against XST1.MKE (row 258's tested archive), under gpusys's claim on a running boot (the mkext
# composition rule), before XDC1 is staged. XDC1 is XST1's content with only XenosGPU's Info.plist changed (dc1-build.sh
# 25000): the five keys XenosGPUFullScreenTest, XenosGPUFullScreenUser, XenosGPURing64K and
# XenosGPUSubmitWordsFullScreenOnly true and XenosGPUFullScreenWatchdogMS 25000 (decision 117); the executable stays af75aaad.
# From st1-tiger-check.sh (4e6b7e0b, PASS at 20:59 on 12-28): the candidate, the base and T3 changed.
# - Copies both archives from the G5 (~/osx360-build/gpusys) to /tmp/osx360-gpusys-dc1tc on the Xbox.
# - Tiger's mkextunpack of both, every file compared, the plist diff, kextload -n -t of the old and the new XenosGPU,
#   and rule 9's no-load link of the new one with its dependencies resolved (kextload -n -z -a ... -s); a verdict T1
#   to T7 at the end.
# - Loads nothing, writes nothing outside /tmp/osx360-gpusys-dc1tc (removed at the end), restarts nothing.
set -u
dry=${1:-}
D=$(cd "$(dirname "$0")" && pwd)/../../../../coordination/xbox/desk.sh
[ -x "$D" ] || D=${DC1_DESK:-}
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
NEW=2ae801956421a1fcc69f4f10516b6787; OLD=eecc3c4e7a80e1003e6726d72e591a4d
[ -n "$D" ] && [ -x "$D" ] || { echo "DC1 STOP: no desk script (set DC1_DESK)"; exit 1; }
st=$("$D" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DC1 STOP: the desk says quiet=yes"; exit 1; }
"$D" check gpusys > /dev/null 2>&1 || { echo "DC1 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
if [ "$dry" = --dry ]; then
  echo "DRY: desk: $(echo "$st" | head -4 | tr '\n' ' ' | cut -c1-200)"
  echo "DRY: would copy the candidate ($NEW) and XST1 ($OLD) to /tmp/osx360-gpusys-dc1tc, unpack both with Tiger's"
  echo "DRY: mkextunpack, compare all files, diff XenosGPU's plist, kextload -n -t both XenosGPU, the link check and"
  echo "DRY: the no-load link of the new one (-n -z -a <loaded> -a XenosGPU@0x5a000000 -s), remove the folder; T1 to T7"
  exit 0
fi
$S xbox 'rm -rf /tmp/osx360-gpusys-dc1tc && mkdir /tmp/osx360-gpusys-dc1tc' || { echo "DC1 STOP: no answer from the Xbox"; exit 1; }
$S g5 'cat ~/osx360-build/gpusys/xdc1/XDC1.MKE' | $S xbox 'cat > /tmp/osx360-gpusys-dc1tc/new.mkext'
$S g5 'cat ~/osx360-build/gpusys/xst1/XST1.MKE' | $S xbox 'cat > /tmp/osx360-gpusys-dc1tc/XST1.MKE'
m=$($S xbox "cd /tmp/osx360-gpusys-dc1tc && echo \"new \$(md5 -q new.mkext) XST1 \$(md5 -q XST1.MKE)\"" < /dev/null)
echo "copies: $m"
[ "$m" = "new $NEW XST1 $OLD" ] || { echo "DC1 STOP: the copies do not have the expected MD5s"; $S xbox 'rm -rf /tmp/osx360-gpusys-dc1tc' < /dev/null; exit 1; }
out=$($S xbox 'bash -s' <<'EOT'
cd /tmp/osx360-gpusys-dc1tc || exit 1
mkdir ua un
mkextunpack -d un new.mkext > /dev/null 2>&1; echo "unpack the candidate: exit $?"
mkextunpack -d ua XST1.MKE > /dev/null 2>&1; echo "unpack XST1.MKE: exit $?"
(cd ua && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > a.list
(cd un && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > n.list
echo "files: XST1 $(wc -l < a.list | tr -d ' '), candidate $(wc -l < n.list | tr -d ' '); kexts: $(ls ua | wc -l | tr -d ' ') and $(ls un | wc -l | tr -d ' ')"
cut -d' ' -f1 a.list > a.names; cut -d' ' -f1 n.list > n.names
echo "names the same: $(cmp -s a.names n.names && echo yes || echo NO)"
echo "differing files:"; diff a.list n.list | grep '^>' | sed 's/^> /  /'
echo "plist diff:"; diff ua/XenosGPU.kext/Contents/Info.plist un/XenosGPU.kext/Contents/Info.plist | sed 's/^/  /'
echo "XenosGPU executables: old $(md5 -q ua/XenosGPU.kext/Contents/MacOS/XenosGPU) new $(md5 -q un/XenosGPU.kext/Contents/MacOS/XenosGPU)"
echo "installed Xenos kexts: $(ls -d /System/Library/Extensions/Xenos* 2>/dev/null | tr '\n' ' ')"
echo "loaded: $(kextstat 2>/dev/null | grep -i xenos | awk '{print $6, $7}' | tr '\n' ' ')"
sudo chown -R root:wheel ua/XenosGPU.kext un/XenosGPU.kext
kextload -n -t ua/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t old: /'
kextload -n -t un/XenosGPU.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t new: /'
# Rule 9: Tiger's no-load link of the changed kext with its dependencies resolved (as gs1-part0.sh has it): the loaded
# kexts' addresses given with -a, the loaded XenosGPU itself left out of them, the new one linked at 0x5a000000
# and its symbols written; nothing is loaded.
echo "== link check"
sudo kextload -n -t -z un/XenosGPU.kext 2>&1 | grep -v sudo: | tail -3 | sed 's/^/link check new: /'
id=fish.goldfish64.osx360.XenosGPU
loaded=$(kextstat | awk 'NR > 1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
others=$(echo $loaded | sed "s/ *-a $id@[^ ]*//")
echo "loaded kexts given: $(echo $others | wc -w | awk '{print $1 / 2}')"
mkdir sym
sudo kextload -n -z $others -a $id@0x5a000000 -s sym un/XenosGPU.kext > sym.out 2>&1; echo "no-load link: exit $?"
tail -3 sym.out | sed 's/^/no-load link says: /'
echo "no-load link error lines: $(grep -ci 'error\|undefined\|not valid' sym.out)"
ls -l sym | awk 'NR > 1 {print "symbol file: " $5 " " $9}'
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' | tr '\n' ' ' | sed 's/^/kexts after: /'; echo
cd / && sudo rm -rf /tmp/osx360-gpusys-dc1tc && echo "removed /tmp/osx360-gpusys-dc1tc"
EOT
)
echo "$out"
# The verdict, every line of it from the block above.
bad=0
v() { if echo "$out" | grep -qE "$2"; then echo "PASS $1"; else echo "FAIL $1"; bad=1; fi; }
v "T1 both unpacked" '^unpack the candidate: exit 0$'
v "T1 XST1 unpacked" '^unpack XST1.MKE: exit 0$'
v "T2 20 files each, the same names" '^files: XST1 20, candidate 20; '
v "T2 the names" '^names the same: yes$'
d=$(echo "$out" | sed -n '/^differing files:/,/^plist diff:/p' | grep -c '^  \./')
if [ "$d" = 1 ] && echo "$out" | grep -q "^  ./XenosGPU.kext/Contents/Info.plist 3eca84a2440ff5e924eba69dc9e43c03$"; then
  echo "PASS T3 only XenosGPU's plist differs (3eca84a2)"; else echo "FAIL T3 the differing files ($d)"; bad=1; fi
v "T3 XenosGPU's executable XST1's in both (af75aaad)" '^XenosGPU executables: old af75aaad62b3d706b0ed57ec8c5458fb new af75aaad62b3d706b0ed57ec8c5458fb$'
pa=$(echo "$out" | sed -n '/^plist diff:/,/^XenosGPU executables:/p' | grep -c '^  >'); pr=$(echo "$out" | sed -n '/^plist diff:/,/^XenosGPU executables:/p' | grep -c '^  <')
for k in XenosGPUFullScreenTest XenosGPUFullScreenUser XenosGPUFullScreenWatchdogMS XenosGPURing64K XenosGPUSubmitWordsFullScreenOnly; do
  echo "$out" | sed -n '/^plist diff:/,/^XenosGPU executables:/p' | grep -q "^  > [[:space:]]*<key>$k</key>$" || pa=x
done
if [ "$pa" = 10 ] && [ "$pr" = 0 ] && echo "$out" | grep -q '^  > [[:space:]]*<integer>25000</integer>$'; then
  echo "PASS T3 the plist: the five keys added (10 lines, the watchdog 25000), no line removed"; else echo "FAIL T3 the plist diff (added $pa, removed $pr)"; bad=1; fi
v "T4 kextload -n -t valid, the new XenosGPU" '^kextload -n -t new: .*appears to be valid'
v "T5 the link check (-n -t -z) valid" '^link check new: .*(appears to be valid|appears to be loadable|no problems)'
v "T6 the no-load link: exit 0" '^no-load link: exit 0$'
v "T6 XenosGPU's own symbol file written" '^symbol file: [0-9]+ fish\.goldfish64\.osx360\.XenosGPU\.sym$'
v "T6 no error or undefined symbol" '^no-load link error lines: 0$'
v "T7 nothing left" '^removed /tmp/osx360-gpusys-dc1tc$'
[ $bad = 0 ] && echo "dc1 tiger check: PASS" || echo "dc1 tiger check: FAIL"
