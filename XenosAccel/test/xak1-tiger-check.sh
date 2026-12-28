#!/bin/bash
# xak1-tiger-check.sh [--dry] (2026-12-28, gpusys; queue row 249): Tiger's own check of XAK1.MKE against the default's
# XL3S.MKE, under gpusys's claim on a running boot (the mkext composition rule), before XAK1 is staged. XAK1 is XL3S.MKE
# with only XenosAccel replaced (tools/host/repack_kext.py): the executable 633a9d6d (0.0.5d1, gpusys/accel-surface-log
# db78d43) and XL3S's own XenosAccel plist with only CFBundleVersion 0.0.5d1 (the surface log's key absent).
# From xal-tiger-check.sh (row 170's), only the names changed: the candidate, its MD5 and the folder.
# - Copies both archives from the G5 (~/osx360-build/gpusys) to /tmp/osx360-gpusys-xak1 on the Xbox.
# - Tiger's mkextunpack of both, every file compared, the plist diff, kextload -n -t of the old and the new XenosAccel.
# - Loads nothing, writes nothing outside /tmp/osx360-gpusys-xak1 (removed at the end), restarts nothing.
set -u
dry=${1:-}
D=$(cd "$(dirname "$0")" && pwd)/../../../../coordination/xbox/desk.sh
[ -x "$D" ] || D=${XAL_DESK:-}
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
NEW=68d2adb0d1598bb6ae4713babd69cae1; OLD=e50f827d36f222f33f2ea49710ba7617
[ -n "$D" ] && [ -x "$D" ] || { echo "XAK1 STOP: no desk script (set XAL_DESK)"; exit 1; }
st=$("$D" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "XAK1 STOP: the desk says quiet=yes"; exit 1; }
"$D" check gpusys > /dev/null 2>&1 || { echo "XAK1 STOP: gpusys does not hold the desk"; echo "$st" | head -3; exit 1; }
if [ "$dry" = --dry ]; then
  echo "DRY: desk: $(echo "$st" | head -4 | tr '\n' ' ' | cut -c1-200)"
  echo "DRY: would copy the candidate ($NEW) and XL3S ($OLD) to /tmp/osx360-gpusys-xak1, unpack both with Tiger's"
  echo "DRY: mkextunpack, compare all files, diff XenosAccel's plist, kextload -n -t both XenosAccel, remove the folder"
  exit 0
fi
$S xbox 'rm -rf /tmp/osx360-gpusys-xak1 && mkdir /tmp/osx360-gpusys-xak1' || { echo "XAK1 STOP: no answer from the Xbox"; exit 1; }
$S g5 'cat ~/osx360-build/gpusys/xak1/XAK1.MKE' | $S xbox 'cat > /tmp/osx360-gpusys-xak1/new.mkext'
$S g5 'cat ~/osx360-build/gpusys/xl3s/XL3S.MKE' | $S xbox 'cat > /tmp/osx360-gpusys-xak1/XL3S.MKE'
$S xbox "cd /tmp/osx360-gpusys-xak1 && echo \"new \$(md5 -q new.mkext) XL3S \$(md5 -q XL3S.MKE)\"" | tee /dev/stderr \
  | grep -q "new $NEW XL3S $OLD" || { echo "XAK1 STOP: the copies do not have the expected MD5s"; $S xbox 'rm -rf /tmp/osx360-gpusys-xak1'; exit 1; }
$S xbox 'bash -s' <<'EOT'
cd /tmp/osx360-gpusys-xak1 || exit 1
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
cd / && sudo rm -rf /tmp/osx360-gpusys-xak1 && echo "removed /tmp/osx360-gpusys-xak1"
EOT
