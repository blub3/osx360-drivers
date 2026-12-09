#!/bin/bash
# tiger-check.sh TEST.MKE BASE.MKE WORKDIR: Tiger's own checks of a composed archive, on the Xbox.
# Loads nothing and writes only into WORKDIR (the stick's BASE.MKE is only read):
#   1. mkextunpack of both archives; every kext compared with diff -r (plist and executable);
#   2. kextload -n -t -z of TEST's XenonEthernet (no load: is it valid, are its dependencies there);
#   3. the no-load link check: kextload -n -z -s WORKDIR/sym with the load addresses of the running
#      IONetworkingFamily, IOPCIFamily and XenonEthernet from kextstat; every import must resolve.
# Prints one line per step and "TIGER-CHECK ok" or "TIGER-CHECK FAIL: ...". Runs with Tiger's bash 2.05.
T=$1; B=$2; W=$3
K=fish.goldfish64.osx360.XenonEthernet
bad=""
rm -rf "$W/t" "$W/b" "$W/sym"; mkdir -p "$W/t" "$W/b" "$W/sym" || exit 2
echo "test $(basename "$T") $(md5 -q "$T"); base $(basename "$B") $(md5 -q "$B")"
mkextunpack -d "$W/t" "$T" > "$W/unpack-t.txt" 2>&1 || bad="$bad mkextunpack-test"
mkextunpack -d "$W/b" "$B" > "$W/unpack-b.txt" 2>&1 || bad="$bad mkextunpack-base"
echo "kexts: test $(ls "$W/t" | wc -l | tr -d ' '), base $(ls "$W/b" | wc -l | tr -d ' ')"
for k in $(ls "$W/b"); do
  if [ ! -d "$W/t/$k" ]; then echo "  $k: missing in test"; bad="$bad missing-$k"; continue; fi
  if diff -r -q "$W/b/$k" "$W/t/$k" > /dev/null 2>&1; then echo "  $k: identical"
  else echo "  $k: DIFFERS"; [ "$k" = XenonEthernet.kext ] || bad="$bad differs-$k"; fi
done
X="$W/t/XenonEthernet.kext"
echo "XenonEthernet $(defaults read "$X/Contents/Info" CFBundleVersion 2>/dev/null), executable $(md5 -q "$X/Contents/MacOS/XenonEthernet")"
out=$(sudo kextload -n -t -z "$X" < /dev/null 2>&1); rc=$?
echo "kextload -n -t -z: exit $rc: $(echo "$out" | tail -1)"
[ $rc -eq 0 ] || bad="$bad kextload-t"
addr() { kextstat | awk -v id="$1" '$6 == id {print $3; exit}'; }
an=$(addr com.apple.iokit.IONetworkingFamily); ap=$(addr com.apple.iokit.IOPCIFamily); ax=$(addr $K)
out=$(sudo kextload -n -z -s "$W/sym" -a com.apple.iokit.IONetworkingFamily@$an \
  -a com.apple.iokit.IOPCIFamily@$ap -a $K@$ax "$X" < /dev/null 2>&1); rc=$?
und=$(echo "$out" | grep -c -i 'undefined')
echo "kextload -n -z -s (IONetworkingFamily $an, IOPCIFamily $ap, XenonEthernet $ax): exit $rc, lines naming undefined symbols $und, symbol files $(ls "$W/sym" | wc -l | tr -d ' ')"
echo "$out" > "$W/link.txt"
[ $rc -eq 0 ] && [ "$und" -eq 0 ] || bad="$bad link"
if [ -z "$bad" ]; then echo "TIGER-CHECK ok"; else echo "TIGER-CHECK FAIL:$bad"; fi
