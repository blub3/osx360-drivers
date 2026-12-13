#!/bin/sh
# leo-kext-try2.sh (OSX360, the network thread, 2026-12-13): the DIAGNOSTIC second run of leo-kext-try.sh for
# XenonEthernet on the running Leopard (Mac OS X 10.5.8 on the Xbox 360). Changes nothing lasting: no install.
#
# In Terminal type   sudo sh   then a space, drag this file from the Finder into the window, press Return, type
# your password.
#
# RISK: if the driver misbehaves under Leopard once it starts, Leopard may panic or hang; then switch the console
#       off and on. Nothing on Leopard's disk changes.
#
# Why a second run. The first run (22:32) loaded the module, but no instance came and no line was logged. The
# likely reason [inferred from xnu-1228.15.4]: the personality kextload sent was identical to the one the lap1
# archive had put into the catalogue at boot, so IOCatalogue::addDrivers skipped it as a duplicate and started no
# matching. This run therefore:
#   a) unloads the instance-less XenonEthernet first (kextunload -b), only if kextstat shows 0 references and the
#      registry 0 XenonEthernet. The kernel then removes that bundle's personalities from the catalogue, the
#      archive's included, and unloads the module (IOCatalogue::terminateDriversForModule). Nothing uses it, so
#      this is safe [inferred]. If the unload fails, the script stops.
#   b) loads a bundle whose personality also carries IOKitDebug = 535 (0x217: attach, probe, start, match,
#      catalogue), so IOKit itself logs each step into system.log: "Matching service count = N",
#      "XenonEthernet::probe(...)", "XenonEthernet::start(...) <n>", "... failed", "XenonEthernet::init fails".
#
# What it carries, next to this script: XenonEthernet.kext 0.0.6d1, the executable unchanged from XLAP.MKE
# (2d0e31bd..., entry lap1): 7b58cbf1b8b59835ca4ca5963a500e98. Its Info.plist b4ca7fb1f3343a9ee5d064d819096b1e is
# XLAP's (9a1324e1...) with only the two lines IOKitDebug 535 added to the personality.
#
# Pass criteria (written 2026-12-13 22:45, before any run): U1 and the first run's E1 to E7.
#   U1  if XenonEthernet was loaded: kextunload exits 0 and kextstat no longer lists it (otherwise: stop)
#   E1  kextload -n -t exits 0 and says "appears to be loadable"
#   E2  kextload exits 0, and kextstat shows fish.goldfish64.osx360.XenonEthernet (0.0.6d1) exactly once within 30 s
#   E3  within 30 s more: exactly 1 XenonEthernet and 1 IOEthernetInterface in the registry, exactly 1 new enN
#   E4  within 20 s more: "ifconfig enN" says "status: active"
#   E5  within 60 s of "ipconfig set enN DHCP": an IPv4 address on enN (NODHCP=1 skips E5 and E6; lasts only
#       until the next start)
#   E6  ping -c 3 to the router that DHCP names: 3 of 3 answered
#   E7  at the end WindowServer, Finder and Dock each run exactly once
# Recorded, not judged: D1, the IOKit lines (file 54); they name the step where it stops if E3 fails.
# The driver stays loaded until the next start. No install here: an installed copy must not carry IOKitDebug.

PATH=${LEOTRY_TESTPATH:+$LEOTRY_TESTPATH:}/bin:/sbin:/usr/bin:/usr/sbin; export PATH
NAME=XenonEthernet
[ -z "$1" ] || [ "$1" = XenonEthernet ] || { echo "usage: sudo sh $0   (XenonEthernet only)"; exit 1; }
ID=fish.goldfish64.osx360.XenonEthernet; VER=0.0.6d1; CLS=XenonEthernet
EXE=7b58cbf1b8b59835ca4ca5963a500e98; PL=b4ca7fb1f3343a9ee5d064d819096b1e; P=E
INSTALL=no
HERE=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
STAMP=$(date '+%Y%m%d-%H%M%S')
WORK=${LEOTRY_TMP:-/tmp}/leo-kext-$STAMP
RAW=$WORK/raw; OUT=$WORK/leokext2-$NAME-$STAMP
PROG="$HERE/leo-kext2-progress.txt"
SLE=${LEOTRY_SLE:-/System/Library/Extensions}
SYSLOG=${LEOTRY_SYSLOG:-/var/log/system.log}
ALLPASS=yes

mark() { echo "$(date '+%H:%M:%S') $NAME $*" >> "$PROG" 2>/dev/null; sync; }
note() { echo "$*"; echo "$*" >> "$RAW/00-steps.txt"; }
res()  { echo "$1 $2: $3"; echo "$1 $2: $3" >> "$RAW/01-result.txt"; [ "$2" = PASS ] || ALLPASS=no; }
md5of() { md5 -q "$1" 2>/dev/null || md5sum "$1" 2>/dev/null | cut -c1-32; }
count() { ioreg -w0 -c "$1" 2>/dev/null | grep -c "<class $1,"; }
desktop() { for p in WindowServer Finder Dock; do printf '%s=%s ' $p "$(ps -axco command | grep -c "^$p\$")"; done; }

# ---- 0 checks ----
[ "$(id -u)" = 0 ] || { echo "Please start it with sudo (see the first lines of this file)."; exit 1; }
V=$(sw_vers -productVersion 2>/dev/null)
case "$V" in 10.5|10.5.*) ;; *) echo "This is Mac OS X $V, not Leopard 10.5: stopped, nothing done."; exit 1 ;; esac
K0="$HERE/$NAME.kext"
[ -d "$K0" ] || { echo "$NAME.kext is not next to this script ($HERE): stopped, nothing done."; exit 1; }
[ "$(md5of "$K0/Contents/MacOS/$NAME")" = "$EXE" ] && [ "$(md5of "$K0/Contents/Info.plist")" = "$PL" ] || {
  echo "$NAME.kext on the stick is not the expected build (checksum): stopped, nothing done."; exit 1; }
LOADED=no
if kextstat | grep -q "$ID "; then
  r=$(kextstat | grep "$ID " | awk '{print $2}'); i=$(count XenonEthernet)
  if [ "$r" = 0 ] && [ "$i" = 0 ]; then LOADED=yes
  else echo "$NAME is loaded with $r references and $i instances: stopped, nothing unloaded or loaded."; kextstat | grep "$ID "; exit 1; fi
fi
mkdir -p "$RAW" "$OUT" "$WORK/k" || { echo "cannot make $WORK"; exit 1; }
L0=$(wc -l < "$SYSLOG" 2>/dev/null | tr -d ' '); [ -n "$L0" ] || L0=0
note "leo-kext-try2: $NAME $VER on Mac OS X $V, $(date)"
mark "start ($V), loaded before: $LOADED"
if [ $LOADED = yes ]; then
  kextstat | grep "$ID " > "$RAW/05-before-unload.txt"
  mark "U kextunload -b $ID (if no further line follows, Leopard stopped here)"
  kextunload -b "$ID" > "$RAW/06-unload.txt" 2>&1; rc=$?
  mark "U kextunload returned $rc"
  sleep 2
  if [ $rc = 0 ] && ! kextstat | grep -q "$ID "; then res U1 PASS "kextunload exit 0; no longer in kextstat"
  else res U1 FAIL "kextunload exit $rc; kextstat: $(kextstat | grep -c "$ID ") lines"; cat "$RAW/06-unload.txt"
    note "stopped before any new load"; ALLPASS=no; fi
else res U1 PASS "not loaded before; nothing to unload"; fi

# ---- 1 the copy in /tmp ----
cp -R "$K0" "$WORK/k/" && K="$WORK/k/$NAME.kext" && chown -R root:wheel "$K" &&
  find "$K" -type d -exec chmod 755 {} \; && find "$K" -type f -exec chmod 644 {} \; || {
  note "the copy in $WORK/k failed: stopped, nothing loaded"; exit 1; }
[ "$(md5of "$K/Contents/MacOS/$NAME")" = "$EXE" ] || { note "the copy differs from the stick: stopped"; exit 1; }
ifconfig -l > "$RAW/10-ifaces-before.txt" 2>&1
kextstat > "$RAW/11-kextstat-before.txt" 2>&1

# ---- 2 the no-load test ----
mark "2 kextload -n -t"
kextload -n -t "$K" > "$RAW/20-test.txt" 2>&1; rc=$?
if [ $rc = 0 ] && grep -q "appears to be loadable" "$RAW/20-test.txt"; then
  res ${P}1 PASS "kextload -n -t exit 0, appears to be loadable"
else
  res ${P}1 FAIL "kextload -n -t exit $rc; nothing was loaded"; cat "$RAW/20-test.txt"
fi

# ---- 3 the load ----
if [ $ALLPASS = yes ]; then
  mark "3 kextload (if no further line follows, Leopard stopped here)"
  note "loading $NAME ..."
  kextload -v 1 "$K" > "$RAW/30-load.txt" 2>&1; rc=$?
  mark "3 kextload returned $rc"
  n=0; while [ $n -lt 30 ] && [ "$(kextstat | grep -c "$ID ($VER)")" != 1 ]; do sleep 1; n=$((n+1)); done
  c=$(kextstat | grep -c "$ID ($VER)")
  if [ $rc = 0 ] && [ "$c" = 1 ]; then res ${P}2 PASS "kextload exit 0; kextstat: $ID ($VER) once (after $n s)"
  else res ${P}2 FAIL "kextload exit $rc; kextstat lines for $ID ($VER): $c"; cat "$RAW/30-load.txt"; fi
fi

# ---- 4 the checks ----
IF=""
newifs() { for i in $(ifconfig -l); do case "$i" in en*) case " $(cat "$RAW/10-ifaces-before.txt") " in *" $i "*) ;; *) printf '%s ' "$i" ;; esac ;; esac; done; }
if [ $ALLPASS = yes ] && [ $P = E ]; then
  mark "4 Ethernet checks"
  n=0; while :; do
    d=$(count XenonEthernet); e=$(count IOEthernetInterface); f=$(newifs); nf=$(echo $f | wc -w | tr -d ' ')
    { [ "$d" = 1 ] && [ "$e" = 1 ] && [ "$nf" = 1 ]; } || [ $n -ge 30 ] && break
    sleep 1; n=$((n+1)); done
  if [ "$d" = 1 ] && [ "$e" = 1 ] && [ "$nf" = 1 ]; then IF=$(echo $f); res E3 PASS "XenonEthernet 1, IOEthernetInterface 1, new interface $IF (after $n s)"
  else res E3 FAIL "XenonEthernet $d, IOEthernetInterface $e, new en interfaces: ${f:-none}"; fi
fi
if [ $ALLPASS = yes ] && [ $P = E ]; then
  n=0; while [ $n -lt 20 ] && ! ifconfig "$IF" | grep -q "status: active"; do sleep 1; n=$((n+1)); done
  if ifconfig "$IF" | grep -q "status: active"; then res E4 PASS "$IF status: active (after $n s)"
  else res E4 FAIL "$IF: $(ifconfig "$IF" | grep status: | tr -d '\t')"; fi
fi
if [ $ALLPASS = yes ] && [ $P = E ]; then
  if [ -n "$NODHCP" ]; then res E5 SKIPPED "NODHCP set"; res E6 SKIPPED "NODHCP set"
  else
    mark "4 ipconfig set $IF DHCP"
    ipconfig set "$IF" DHCP > "$RAW/40-dhcp.txt" 2>&1
    n=0; A=""; while [ $n -lt 60 ]; do A=$(ipconfig getifaddr "$IF" 2>/dev/null); [ -n "$A" ] && break; sleep 1; n=$((n+1)); done
    if [ -n "$A" ]; then res E5 PASS "$IF has $A (after $n s)"
      R=$(ipconfig getoption "$IF" router 2>/dev/null)
      if [ -n "$R" ]; then ping -c 3 -t 15 "$R" > "$RAW/41-ping.txt" 2>&1; g=$(grep -c "bytes from" "$RAW/41-ping.txt")
        if [ "$g" = 3 ]; then res E6 PASS "ping $R: 3 of 3"; else res E6 FAIL "ping $R: $g of 3"; fi
      else res E6 FAIL "DHCP named no router"; fi
    else res E5 FAIL "no IPv4 address on $IF after 60 s"; res E6 FAIL "no address"; fi
  fi
fi
if [ $ALLPASS = yes ] && [ $P = A ]; then
  mark "4 sound checks"
  n=0; while :; do
    d=$(count XenonAudioDevice); e=$(ioreg -w0 -r -c XenonAudioDevice 2>/dev/null | grep -c "<class [A-Za-z0-9_]*Engine,")
    { [ "$d" = 1 ] && [ "$e" -ge 1 ]; } || [ $n -ge 30 ] && break
    sleep 1; n=$((n+1)); done
  if [ "$d" = 1 ] && [ "$e" -ge 1 ]; then res A3 PASS "XenonAudioDevice 1, audio engines below it $e (after $n s)"
  else res A3 FAIL "XenonAudioDevice $d, audio engines below it $e"; fi
fi
s=$(desktop)
case "$s" in "WindowServer=1 Finder=1 Dock=1 ") res ${P}$( [ $P = E ] && echo 7 || echo 4 ) PASS "$s" ;;
  *) res ${P}$( [ $P = E ] && echo 7 || echo 4 ) FAIL "$s" ;; esac
mark "4 checks done: all passed = $ALLPASS"

# ---- 5 the install (optional) ----
if [ $ALLPASS = yes ] && [ "$INSTALL" != no ]; then
  echo
  echo "All checks passed. Install $NAME on this disk, so that it can be loaded after the next start too?"
  printf 'Type y and Return to install, or only Return to leave the disk as it is: '
  if [ -n "$LEOTRY_ANSWER" ]; then ans=$LEOTRY_ANSWER; else read ans < /dev/tty; fi
  if [ "$ans" = y ] || [ "$ans" = Y ]; then
    if [ -e "$SLE/$NAME.kext" ]; then note "install refused: $SLE/$NAME.kext exists already; nothing changed"
    else
      mark "5 install into $SLE"
      cp -R "$K" "$SLE/" && chown -R root:wheel "$SLE/$NAME.kext" &&
        find "$SLE/$NAME.kext" -type d -exec chmod 755 {} \; && find "$SLE/$NAME.kext" -type f -exec chmod 644 {} \; &&
        touch "$SLE" && [ "$(md5of "$SLE/$NAME.kext/Contents/MacOS/$NAME")" = "$EXE" ] &&
        note "INSTALLED: $SLE/$NAME.kext (root:wheel, 755/644), folder touched." ||
        note "install FAILED part way: check $SLE/$NAME.kext"
      note "Load it after a start with:  sudo kextload $SLE/$NAME.kext"
      note "Way back:  sudo rm -rf $SLE/$NAME.kext ; sudo touch $SLE"
    fi
  else note "not installed: Leopard's disk is unchanged"; fi
else note "no install offered (all passed = $ALLPASS, INSTALL=${INSTALL:-asked})"; fi

# ---- 6 the record ----
mark "6 record"
{ kextstat | grep -i -E "Xenon|Xenos|IONetworking|IOAudio|OSvKern|AudioIPC"; } > "$RAW/50-kextstat-after.txt" 2>&1
ioreg -w0 -l -r -c "$CLS" > "$RAW/51-ioreg-driver.txt" 2>&1
[ $P = E ] && ioreg -w0 -l -r -c IOEthernetInterface > "$RAW/52-ioreg-interface.txt" 2>&1
[ $P = A ] && ioreg -w0 -c IOAudioEngine > "$RAW/52-ioreg-engines.txt" 2>&1
{ ifconfig -a; echo; netstat -rn; echo; netstat -inb; [ -n "$IF" ] && { echo; ipconfig getpacket "$IF"; }; } > "$RAW/53-network.txt" 2>&1
tail -n +$((L0 + 1)) "$SYSLOG" 2>&1 | grep -v handleFramebufferTimer | tail -400 > "$RAW/54-log-lines.txt"
dmesg 2>&1 | grep -v handleFramebufferTimer | tail -200 > "$RAW/55-dmesg.txt"
ps -axco pid,command > "$RAW/56-processes.txt" 2>&1

# remove names, hardware addresses and serial numbers (the rules of leo-collect.sh 5240d89e)
ME=$(id -un); CON=$(stat -f%Su /dev/console 2>/dev/null); [ -n "$CON" ] || CON=$ME
esc() { printf '%s' "$1" | sed 's/[][\.*^$/]/\\&/g'; }
SED=$WORK/clean.sed; : > "$SED"
add() { [ -n "$1" ] && [ ${#1} -ge 3 ] && echo "s/$(esc "$1")/$2/g" >> "$SED"; }
addc() { add "$1" "$2"; add "$(printf '%s' "$1" | tr 'A-Z' 'a-z')" "$2"; add "$(printf '%s' "$1" | tr 'a-z' 'A-Z')" "$2"; }
addc "$(hostname 2>/dev/null)" '<host>'
addc "$(hostname -s 2>/dev/null)" '<host>'
add "$(scutil --get ComputerName 2>/dev/null)" '<computer>'
addc "$(scutil --get LocalHostName 2>/dev/null)" '<host>'
REAL=$(dscl . -read "/Users/$CON" RealName 2>/dev/null | sed 's/^RealName: *//' | tr '\n' ' ' | sed 's/^ *//;s/ *$//')
add "$REAL" '<name>'
for w in $REAL; do [ ${#w} -ge 4 ] && addc "$w" '<name>'; done
[ "$CON" != root ] && add "$CON" '<user>'
[ "$ME" != root ] && [ "$ME" != "$CON" ] && add "$ME" '<user>'
cat >> "$SED" <<'EOF'
s/\([0-9a-fA-F]\{1,2\}:\)\{5\}[0-9a-fA-F]\{1,2\}/<hw-address>/g
s/\([Ss]erial[ -]*[Nn]umber[^:=]*[:=] *\).*/\1<removed>/
s/\("IOPlatformSerialNumber" = \).*/\1<removed>/
s/\("USB Serial Number" = \).*/\1<removed>/
s/\("Serial Number" = \).*/\1<removed>/
s/\("IOMACAddress" = \).*/\1<removed>/
s/\(UUID[^:=]*[:=] *\)[0-9A-Fa-f-]\{36\}/\1<uuid>/g
s/[A-Za-z0-9._'-]*<name>[A-Za-z0-9._'-]*/<name>/g
EOF
SEDLOG=$WORK/cleanlog.sed
cat > "$SEDLOG" <<'EOF'
s/\([A-Z][a-z][a-z] [ 0-9][0-9] [0-9][0-9]:[0-9][0-9]:[0-9][0-9] \)[^ ][^ ]* /\1<host> /
EOF
( cd "$RAW" && find . -type f | while read f; do
    case "$f" in
      ./54-*|./55-*) LC_ALL=C sed -f "$SEDLOG" -f "$SED" "$f" > "$OUT/$f" 2>/dev/null || : > "$OUT/$f" ;;
      *) LC_ALL=C sed -f "$SED" "$f" > "$OUT/$f" 2>/dev/null || : > "$OUT/$f" ;;
    esac
  done )
TGZ=leokext2-$NAME-$STAMP.tgz
( cd "$WORK" && tar czf "$TGZ" "leokext2-$NAME-$STAMP" ) || { echo "tar failed; the files are in $OUT"; exit 1; }
SUM=$(md5of "$WORK/$TGZ")
cp "$WORK/$TGZ" "${LEOTRY_SHARED:-/Users/Shared}/" 2>/dev/null
ONSTICK=no
if cp "$WORK/$TGZ" "$HERE/$TGZ" 2>/dev/null; then sync; [ "$(md5of "$HERE/$TGZ")" = "$SUM" ] && ONSTICK=yes; fi
mark "done: all passed = $ALLPASS, record $TGZ on the stick = $ONSTICK"
rm -rf "$RAW"
echo
echo "=================================================================="
cat "$OUT/01-result.txt"
[ -n "$A" ] && echo "Address: $A on $IF"
echo "All passed: $ALLPASS.  Record: $TGZ ($SUM) on the stick: $ONSTICK, a copy in /Users/Shared"
[ $ONSTICK = yes ] && echo "Now eject the stick in the Finder, then pull it out."
echo "The driver stays loaded until the next start. The copy in $WORK/k is not needed after it."
echo "=================================================================="
