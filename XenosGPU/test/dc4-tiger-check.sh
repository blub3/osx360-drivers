#!/bin/bash
# dc4-tiger-check.sh NAME.MKE MD5 BASE.MKE BASE_MD5 [--dry] (2026-12-29, gpusys; the default candidate's step 4): Tiger's own
# check of the step-4 archive (G5 ~/osx360-build/gpusys/dc4/NAME, made by dc4-build.sh) against its base (step 3's tested
# archive, G5 ~/osx360-build/gpusys/<base>/BASE, XDC1.MKE 2ae80195 as row 274 has it), under gpusys's claim on a running
# boot (the mkext composition rule), before the archive is staged. From xak1-tiger-check.sh (row 249's, PASS): the
# candidate and the base given as arguments (their names and MD5s), T3 now also checking the plist diff (only
# CFBundleVersion 0.0.5 -> 0.0.5d1) and the plist's MD5 (XAK1's 1bdb6181).
# - Copies both archives from the G5 to /tmp/osx360-gpusys-dc4tc on the Xbox.
# - Tiger's mkextunpack of both, every file compared, the plist diff, kextload -n -t of the old and the new XenosAccel,
#   and rule 9's no-load link of the new one with its dependencies resolved (kextload -n -z -a ... -s); T1 to T7.
# - Loads nothing, writes nothing outside /tmp/osx360-gpusys-dc4tc (removed at the end), restarts nothing.
set -u
NAME=${1:-}; NEW=${2:-}; BNAME=${3:-}; OLD=${4:-}; dry=${5:-}
echo "$NAME" | grep -qE '^[A-Z0-9]{1,8}\.MKE$' && echo "$BNAME" | grep -qE '^[A-Z0-9]{1,8}\.MKE$' && echo "$NEW $OLD" | grep -qE '^[0-9a-f]{32} [0-9a-f]{32}$' ||
  { echo "usage: dc4-tiger-check.sh NAME.MKE MD5 BASE.MKE BASE_MD5 [--dry]   (the candidate in G5 dc4/, the base in G5 <base>/)"; exit 2; }
BDIR=$(echo "${BNAME%.MKE}" | tr 'A-Z' 'a-z')
D=$(cd "$(dirname "$0")" && pwd)/../../../../coordination/xbox/desk.sh
[ -x "$D" ] || D=${DC4_DESK:-}
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
[ -n "$D" ] && [ -x "$D" ] || { echo "DC4 STOP: no desk script (set DC4_DESK)"; exit 1; }
st=$("$D" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "DC4 STOP: the desk says quiet=yes"; exit 1; }
"$D" check gpusys > /dev/null 2>&1 || { echo "DC4 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
if [ "$dry" = --dry ]; then
  echo "DRY: desk: $(echo "$st" | head -4 | tr '\n' ' ' | cut -c1-200)"
  echo "DRY: would copy the candidate $NAME ($NEW, G5 dc4/) and the base $BNAME ($OLD, G5 $BDIR/) to /tmp/osx360-gpusys-dc4tc, unpack both with Tiger's"
  echo "DRY: mkextunpack, compare all files, diff XenosAccel's plist, kextload -n -t both XenosAccel, the link check and"
  echo "DRY: the no-load link of the new one (-n -z -a <loaded> -a XenosAccel@0x5a000000 -s), remove the folder; T1 to T7"
  exit 0
fi
$S xbox 'rm -rf /tmp/osx360-gpusys-dc4tc && mkdir /tmp/osx360-gpusys-dc4tc' || { echo "DC4 STOP: no answer from the Xbox"; exit 1; }
$S g5 "cat ~/osx360-build/gpusys/dc4/$NAME" | $S xbox 'cat > /tmp/osx360-gpusys-dc4tc/new.mkext'
$S g5 "cat ~/osx360-build/gpusys/$BDIR/$BNAME" | $S xbox 'cat > /tmp/osx360-gpusys-dc4tc/base.mkext'
m=$($S xbox "cd /tmp/osx360-gpusys-dc4tc && echo \"new \$(md5 -q new.mkext) base \$(md5 -q base.mkext)\"" < /dev/null)
echo "copies: $m"
[ "$m" = "new $NEW base $OLD" ] || { echo "DC4 STOP: the copies do not have the expected MD5s"; $S xbox 'rm -rf /tmp/osx360-gpusys-dc4tc' < /dev/null; exit 1; }
out=$($S xbox 'bash -s' <<'EOT'
cd /tmp/osx360-gpusys-dc4tc || exit 1
mkdir ua un
mkextunpack -d un new.mkext > /dev/null 2>&1; echo "unpack the candidate: exit $?"
mkextunpack -d ua base.mkext > /dev/null 2>&1; echo "unpack the base: exit $?"
(cd ua && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > a.list
(cd un && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > n.list
echo "files: base $(wc -l < a.list | tr -d ' '), candidate $(wc -l < n.list | tr -d ' '); kexts: $(ls ua | wc -l | tr -d ' ') and $(ls un | wc -l | tr -d ' ')"
cut -d' ' -f1 a.list > a.names; cut -d' ' -f1 n.list > n.names
echo "names the same: $(cmp -s a.names n.names && echo yes || echo NO)"
echo "differing files:"; diff a.list n.list | grep '^>' | sed 's/^> /  /'
echo "plist diff:"; diff ua/XenosAccel.kext/Contents/Info.plist un/XenosAccel.kext/Contents/Info.plist | sed 's/^/  /'
echo "XenosAccel executables: old $(md5 -q ua/XenosAccel.kext/Contents/MacOS/XenosAccel) new $(md5 -q un/XenosAccel.kext/Contents/MacOS/XenosAccel)"
echo "installed Xenos kexts: $(ls -d /System/Library/Extensions/Xenos* 2>/dev/null | tr '\n' ' ')"
echo "loaded: $(kextstat 2>/dev/null | grep -i xenos | awk '{print $6, $7}' | tr '\n' ' ')"
sudo chown -R root:wheel ua/XenosAccel.kext un/XenosAccel.kext
kextload -n -t ua/XenosAccel.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t old: /'
kextload -n -t un/XenosAccel.kext 2>&1 | tail -3 | sed 's/^/kextload -n -t new: /'
# Rule 9: Tiger's no-load link of the changed kext with its dependencies resolved (as gs1-part0.sh has it): the loaded
# kexts' addresses given with -a, XenosAccel itself (loaded at 0.0.5) left out of them, the new one linked at 0x5a000000
# and its symbols written; nothing is loaded.
echo "== link check"
sudo kextload -n -t -z un/XenosAccel.kext 2>&1 | grep -v sudo: | tail -3 | sed 's/^/link check new: /'
id=fish.goldfish64.osx360.XenosAccel
loaded=$(kextstat | awk 'NR > 1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
others=$(echo $loaded | sed "s/ *-a $id@[^ ]*//")
echo "loaded kexts given: $(echo $others | wc -w | awk '{print $1 / 2}')"
mkdir sym
sudo kextload -n -z $others -a $id@0x5a000000 -s sym un/XenosAccel.kext > sym.out 2>&1; echo "no-load link: exit $?"
tail -3 sym.out | sed 's/^/no-load link says: /'
echo "no-load link error lines: $(grep -ci 'error\|undefined\|not valid' sym.out)"
ls -l sym | awk 'NR > 1 {print "symbol file: " $5 " " $9}'
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' | tr '\n' ' ' | sed 's/^/kexts after: /'; echo
cd / && sudo rm -rf /tmp/osx360-gpusys-dc4tc && echo "removed /tmp/osx360-gpusys-dc4tc"
EOT
)
echo "$out"
# The verdict, every line of it from the block above.
bad=0
v() { if echo "$out" | grep -qE "$2"; then echo "PASS $1"; else echo "FAIL $1"; bad=1; fi; }
v "T1 both unpacked" '^unpack the candidate: exit 0$'
v "T1 the base unpacked" '^unpack the base: exit 0$'
v "T2 20 files each, the same names" '^files: base 20, candidate 20; '
v "T2 the names" '^names the same: yes$'
d=$(echo "$out" | sed -n '/^differing files:/,/^plist diff:/p' | grep -c '^  \./')
if [ "$d" = 2 ] && echo "$out" | grep -q "^  ./XenosAccel.kext/Contents/Info.plist 1bdb61815d1e92ee4c35e08bf35cfaed$" && echo "$out" | grep -q '^  ./XenosAccel.kext/Contents/MacOS/XenosAccel 633a9d6d0deb443a008b0c8fef4f1916$'; then
  echo "PASS T3 only XenosAccel's plist (1bdb6181) and executable (633a9d6d) differ"; else echo "FAIL T3 the differing files ($d)"; bad=1; fi
pd=$(echo "$out" | sed -n '/^plist diff:/,/^XenosAccel executables:/p')
if [ "$(echo "$pd" | grep -c '^  [<>]')" = 2 ] && echo "$pd" | grep -q '^  < [[:space:]]*<string>0\.0\.5</string>$' && echo "$pd" | grep -q '^  > [[:space:]]*<string>0\.0\.5d1</string>$'; then
  echo "PASS T3 the plist: only CFBundleVersion 0.0.5 -> 0.0.5d1"; else echo "FAIL T3 the plist diff"; bad=1; fi
v "T4 kextload -n -t valid, the new XenosAccel" '^kextload -n -t new: .*appears to be valid'
v "T5 the link check (-n -t -z) valid" '^link check new: .*(appears to be valid|appears to be loadable|no problems)'
v "T6 the no-load link: exit 0" '^no-load link: exit 0$'
v "T6 XenosAccel's own symbol file written" '^symbol file: [0-9]+ fish\.goldfish64\.osx360\.XenosAccel\.sym$'
v "T6 no error or undefined symbol" '^no-load link error lines: 0$'
v "T7 nothing left" '^removed /tmp/osx360-gpusys-dc4tc$'
[ $bad = 0 ] && echo "dc4 tiger check: PASS" || echo "dc4 tiger check: FAIL"
