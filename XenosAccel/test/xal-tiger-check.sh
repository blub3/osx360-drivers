#!/bin/bash
# xal-tiger-check.sh [--dry] (2026-12-15, gpusys; after l3p-tiger-check.sh): Tiger's own check of the surface log's
# candidate archive against the default's XL3S.MKE, under gpusys's claim (decision 54). The candidate is XL3S.MKE with
# only XenosAccel replaced (repack_kext.py): the executable built from 575068e and XL3S's plist with CFBundleVersion
# 0.0.5d1, XenosAccelSurfaceLog true and XenosAccelSurfaceLogLines 1500.
# - Copies both archives from the G5 (~/osx360-build/gpusys) to /tmp/osx360-gpusys-xal on the Xbox.
# - Tiger's mkextunpack of both, every file compared, the plist diff, kextload -n -t of the old and the new XenosAccel.
# - Loads nothing, writes nothing outside /tmp/osx360-gpusys-xal (removed at the end), restarts nothing.
set -u
dry=${1:-}
D=$(cd "$(dirname "$0")" && pwd)/../../../../coordination/xbox/desk.sh
[ -x "$D" ] || D=${XAL_DESK:-}
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
NEW=9ecca2994d4e9b98f544f175ca429fe5; OLD=e50f827d36f222f33f2ea49710ba7617
[ -n "$D" ] && [ -x "$D" ] || { echo "XAL STOP: no desk script (set XAL_DESK)"; exit 1; }
st=$("$D" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "XAL STOP: the desk says quiet=yes"; exit 1; }
"$D" check gpusys > /dev/null 2>&1 || { echo "XAL STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
if [ "$dry" = --dry ]; then
  echo "DRY: desk: $(echo "$st" | head -4 | tr '\n' ' ' | cut -c1-200)"
  echo "DRY: would copy the candidate ($NEW) and XL3S ($OLD) to /tmp/osx360-gpusys-xal, unpack both with Tiger's"
  echo "DRY: mkextunpack, compare all files, diff XenosAccel's plist, kextload -n -t both XenosAccel, remove the folder"
  exit 0
fi
$S xbox 'rm -rf /tmp/osx360-gpusys-xal && mkdir /tmp/osx360-gpusys-xal' || { echo "XAL STOP: no answer from the Xbox"; exit 1; }
$S g5 'cat ~/osx360-build/gpusys/xal/candidate.mkext' | $S xbox 'cat > /tmp/osx360-gpusys-xal/new.mkext'
$S g5 'cat ~/osx360-build/gpusys/xl3s/XL3S.MKE' | $S xbox 'cat > /tmp/osx360-gpusys-xal/XL3S.MKE'
$S xbox "cd /tmp/osx360-gpusys-xal && echo \"new \$(md5 -q new.mkext) XL3S \$(md5 -q XL3S.MKE)\"" | tee /dev/stderr \
  | grep -q "new $NEW XL3S $OLD" || { echo "XAL STOP: the copies do not have the expected MD5s"; $S xbox 'rm -rf /tmp/osx360-gpusys-xal'; exit 1; }
$S xbox 'bash -s' <<'EOT'
cd /tmp/osx360-gpusys-xal || exit 1
mkdir ua un
mkextunpack -d un new.mkext > /dev/null 2>&1; echo "unpack the candidate: exit $?"
mkextunpack -d ua XL3S.MKE > /dev/null 2>&1; echo "unpack XL3S.MKE: exit $?"
(cd ua && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > a.list
(cd un && find . -type f | sort | while read f; do echo "$f $(md5 -q "$f")"; done) > n.list
echo "files: XL3S $(wc -l < a.list | tr -d ' '), candidate $(wc -l < n.list | tr -d ' '); kexts: $(ls ua | wc -l | tr -d ' ') and $(ls un | wc -l | tr -d ' ')"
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
cd / && sudo rm -rf /tmp/osx360-gpusys-xal && echo "removed /tmp/osx360-gpusys-xal"
EOT
