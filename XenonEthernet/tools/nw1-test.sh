#!/bin/bash
# NW-1 sitting test: force each receive case of XenonEthernet and check that the link survives.
#
# Runs on the Linux host, after the Xbox booted the test profile nw1t (NW1T.ELF + XNWT.MKE:
# the gdvfix drivers with only XenonEthernet 0.0.6d2, keys XenonEthernetRxRestart and
# XenonEthernetTestKnobs on), with the desk claimed and the stick's default already back
# on gdvfix (so that a restart after a lost link boots the default).
#
# Usage: nw1-test.sh [floods] [flood-seconds]      (defaults: 3 floods of 30 s)
# Log: $XBOX_TEST_OUT/nw1-test.log (default ~/xbox-test-logs). Pass criteria: docs/network-log.md.
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
LOG=$D/nw1-test.log
FLOODS=${1:-3}
FSECS=${2:-30}
MIB=64
BYTES=$((MIB * 1048576))
PUP=5001; PDOWN=5002; PUDP=5003
: > "$LOG"

# Event counts as "Name=value ..." (registry properties XenonEth<Name> of the driver).
events() {
  x 'ioreg -c XenonEthernet -w0' | sed -n 's/.*"XenonEth\([A-Z][A-Za-z]*\)" = \([0-9][0-9]*\).*/\1=\2/p' | sort | tr '\n' ' '
}
# One count out of an events() string.
ev() { echo "$1" | tr ' ' '\n' | sed -n "s/^$2=//p"; }
# Difference of one count between two events() strings.
evd() { echo $(( $(ev "$2" "$3") - $(ev "$1" "$3") )); }
clusters() { x 'netstat -m' | sed -n 's#^\([0-9]*\)/[0-9]* mbuf clusters in use#\1#p'; }
# A line on the Xbox before each risky step: a panic leaves no other record.
state() { x "echo \"\$(date '+%F %T') nw1-test: $*\" >> ~/osx360-network/nw1/test-state.log" 2>/dev/null; log "state: $*"; }
alive() { ping -c 1 -W 1 "$XBOX_IP" >/dev/null 2>&1; }

# UDP sender: host port seconds payload-bytes datagrams-per-second (0 = as fast as possible).
flood() {
  python3 -I -c '
import socket, sys, time
host, port, secs, size, rate = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]), int(sys.argv[4]), float(sys.argv[5])
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
data = bytes(size); n = 0; t0 = time.time(); end = t0 + secs
while time.time() < end:
    if rate:
        due = int((time.time() - t0) * rate)
        while n < due:
            try: s.sendto(data, (host, port))
            except OSError: pass
            n += 1
        time.sleep(0.001)
    else:
        for _ in range(1000):
            try: s.sendto(data, (host, port))
            except OSError: pass
            n += 1
print(n)' "$XBOX_IP" "$PUDP" "$1" "$2" "$3"
}

# ---- Pre-checks: the right driver, its keys, nothing else running.
VER=$(x 'kextstat' | sed -n 's/.*osx360\.XenonEthernet (\([^)]*\)).*/\1/p')
E0=$(events)
KEYS=$(x 'ioreg -c XenonEthernet -w0' | grep -c -e '"XenonEthernetRxRestart" = Yes' -e '"XenonEthernetTestKnobs" = Yes')
log "Xbox $XBOX_IP; XenonEthernet $VER; keys on: $KEYS of 2; uptime: $(x uptime); events: $E0"
if [ "$VER" != "0.0.6d2" ] || [ -z "$(ev "$E0" TestStall)" ] || [ "${KEYS:-0}" -ne 2 ]; then
  log "ABORT: not the nw1t test driver (want 0.0.6d2, XenonEthTestStall, both keys Yes in the registry)"
  exit 1
fi
log "desktop: $(desktop); panic.log: $(panicked && echo present || echo none)"
C0=$(clusters)
log "mbuf clusters in use at start: $C0"

# ---- P2: TCP transfers with the injected no-mbuf and failed-set cases.
state "P2 start: $MIB MiB up and down with injections"
F=$D/nw1-$MIB.bin
[ -f "$F" ] || head -c "$BYTES" /dev/urandom > "$F"
SUM=$(md5sum < "$F" | cut -d' ' -f1)
a=$(events)
x 'killall nc 2>/dev/null; rm -f /tmp/osx360-network-up.bin; true' >/dev/null 2>&1
timeout 180 ssh $S xbox "nc -l -p $PUP > /tmp/osx360-network-up.bin" &
srv=$!; sleep 2
t0=$(now); nc -N -w 30 "$XBOX_IP" "$PUP" < "$F"; t1=$(now)
wait $srv
UPSUM=$(x 'md5 -q /tmp/osx360-network-up.bin')
timeout 180 ssh $S xbox "nc -l -p $PDOWN < /tmp/osx360-network-up.bin" &
srv=$!; sleep 2
t2=$(now); DOWNSUM=$(nc -d -w 30 "$XBOX_IP" "$PDOWN" | head -c "$BYTES" | md5sum | cut -d' ' -f1); t3=$(now)
sleep 1; x 'killall nc 2>/dev/null; rm -f /tmp/osx360-network-up.bin; true' >/dev/null 2>&1; wait $srv 2>/dev/null
b=$(events)
INJ_NB=$(evd "$a" "$b" TestNoBuffer); INJ_SF=$(evd "$a" "$b" TestSetFailed)
RX_NB=$(evd "$a" "$b" RxNoBuffer); RX_SF=$(evd "$a" "$b" RxSetFailed)
log "P2: up $(secs $t0 $t1) s md5 ${UPSUM:-none}, down $(secs $t2 $t3) s md5 ${DOWNSUM:-none}, expected $SUM"
log "P2: injected no-mbuf $INJ_NB, failed-set $INJ_SF; handled RxNoBuffer +$RX_NB, RxSetFailed +$RX_SF; events: $b"
[ "$UPSUM" = "$SUM" ] || fail "P2 upload checksum"
[ "$DOWNSUM" = "$SUM" ] || fail "P2 download checksum"
[ "$INJ_NB" -ge 40 ] || fail "P2 fewer than 40 injected no-mbuf drops ($INJ_NB)"
[ "$INJ_SF" -ge 20 ] || fail "P2 fewer than 20 injected failed sets ($INJ_SF)"
[ "$RX_NB" -ge "$INJ_NB" ] || fail "P2 RxNoBuffer +$RX_NB below the injected $INJ_NB"
[ "$RX_SF" -ge "$INJ_SF" ] || fail "P2 RxSetFailed +$RX_SF below the injected $INJ_SF"

# ---- P3/P4: floods that fill the ring. Large datagrams paced to about 95 Mbit/s, then one
# flood of minimum-size frames as fast as the host can send (not paced).
for i in $(seq 1 $((FLOODS + 1))); do
  if [ "$i" -le "$FLOODS" ]; then kind=large; size=1400; rate=8500; else kind=small; size=18; rate=0; fi
  a=$(events)
  state "flood $i ($kind, $FSECS s) starts; events $a"
  x 'killall nc 2>/dev/null; true' >/dev/null 2>&1
  timeout $((FSECS + 30)) ssh $S xbox "nc -u -l -p $PUDP > /dev/null" >/dev/null 2>&1 &
  srv=$!; sleep 2
  ping -i 0.2 -W 1 -w $((FSECS + 2)) "$XBOX_IP" > "$D/nw1-ping-$i.txt" 2>&1 &
  png=$!
  sent=$(flood "$FSECS" "$size" "$rate")
  tend=$(now)
  # Time until the Xbox answers a ping again, then until a command over SSH returns.
  back=""; for s in $(seq 1 120); do if alive; then back=$(secs $tend $(now)); break; fi; sleep 0.5; done
  wait $png 2>/dev/null
  sshok=""; for s in $(seq 1 6); do if XT=10 x true 2>/dev/null; then sshok=$(secs $tend $(now)); break; fi; sleep 5; done
  if [ -z "$back" ] || [ -z "$sshok" ]; then
    fail "P3 flood $i ($kind): link not back (ping ${back:-never}, ssh ${sshok:-never} s after the flood); the owner restarts the console (default gdvfix)"
    log "SUMMARY failures=$(failures) (stopped: link lost)"
    exit 1
  fi
  x 'killall nc 2>/dev/null; true' >/dev/null 2>&1; kill $srv 2>/dev/null; wait $srv 2>/dev/null
  b=$(events)
  H=$(evd "$a" "$b" RxHalt); R=$(evd "$a" "$b" RxRestart); ST=$(evd "$a" "$b" TestStall)
  loss=$(sed -n 's/.* \([0-9.]*\)% packet loss.*/\1/p' "$D/nw1-ping-$i.txt")
  ec=$(ethcheck)
  log "flood $i ($kind): sent $sent datagrams; ping back after $back s, ssh after $sshok s; ping loss during flood ${loss:-?}%; RxHalt +$H RxRestart +$R TestStall +$ST; 10 MiB check: $ec"
  [ "$R" = "$H" ] || fail "P3 flood $i: RxRestart +$R differs from RxHalt +$H"
  awk -v b="$back" 'BEGIN { exit !(b <= 5) }' || fail "P3 flood $i: ping back after $back s (more than 5)"
  awk -v s="$sshok" 'BEGIN { exit !(s <= 30) }' || fail "P3 flood $i: SSH back after $sshok s (more than 30)"
  [ "$ec" = ok ] || fail "P3 flood $i: 10 MiB check $ec"
  state "flood $i done: $b"
done
E1=$(events)
HALTS=$(evd "$E0" "$E1" RxHalt)
STALLS=$(evd "$E0" "$E1" TestStall)
log "floods: RxHalt +$HALTS, TestStall +$STALLS in all"
[ "$HALTS" -ge 1 ] || fail "P3 no receive halt was forced (RxHalt +0); the restart is untested"

# ---- P5: no mbuf leak, no panic, desktop up.
sleep 60
C1=$(clusters)
log "mbuf clusters in use after 60 s idle: $C1 (start $C0)"
[ "$C1" -le $((C0 + 32)) ] || fail "P5 mbuf clusters $C1, more than start $C0 + 32"
panicked && fail "P5 panic.log present"
d=$(desktop); log "desktop: $d"
[ "$d" = "ws=1 finder=1 dock=1" ] || fail "P5 desktop: $d"
log "system.log lines of this boot: $(x 'grep -c "XenonEthernet: " /var/log/system.log')"
x 'grep "XenonEthernet: " /var/log/system.log | tail -25' | tee -a "$LOG" >&2
log "events at the end: $(events)"
log "SUMMARY failures=$(failures)"
