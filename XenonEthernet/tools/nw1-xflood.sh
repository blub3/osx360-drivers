#!/bin/bash
# nw1-xflood.sh: row 127's extra floods on the same nw1l boot (the lead's yes of 2026-12-14 21:0x):
# does each small flood leave more mbuf clusters in use (a leak per flood) or not (a bounded hold)?
# For each of N floods (default 2): clusters and pool before, P4's small flood (18-byte datagrams
# as fast as the host can send, the same generator), ping and SSH back, IDLE s quiet, clusters
# again. Then a 10 MiB check. The trace (eth-trace.sh, already on the Xbox) samples every second.
# Usage: nw1-xflood.sh [floods] [flood-seconds] [idle-seconds]   (defaults 2 30 60)
# Runs on the Linux host while `network` holds the desk. Log: $XBOX_TEST_OUT/nw1-xflood.log
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
export LC_ALL=C
LOG=$D/nw1-xflood.log
N=${1:-2}; FSECS=${2:-30}; IDLE=${3:-60}; PUDP=5003
DESK=${DESK:-$HOME/Documents/Development/osx360/coordination/xbox/desk.sh}
echo "==== $(date '+%F %T') nw1-xflood $N x $FSECS s, idle $IDLE s" >> "$LOG"
$DESK check network || { log "STOP: network does not hold the desk"; exit 3; }
clusters() { x 'netstat -m' | sed -n 's#^\([0-9]*/[0-9]*\) mbuf clusters in use.*#\1#p'; }
events() { x 'ioreg -c XenonEthernet -w0' | sed -n 's/.*"XenonEth\(RxFull\|RxNoBuffer\|RxSetFailed\|RxHalt\|RxRestart\|TestStall\)" = \([0-9][0-9]*\).*/\1=\2/p' | sort | tr '\n' ' '; }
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
VER=$(x 'kextstat' | sed -n 's/.*osx360\.XenonEthernet (\([^)]*\)).*/\1/p')
[ "$VER" = 0.0.6d10 ] || { log "ABORT: XenonEthernet ${VER:-?}, not 0.0.6d10"; exit 1; }
TRACE=osx360-network/nw1/trace-xf-$(date +%m%d-%H%M).log
x "sudo nohup nice -n -10 sh osx360-network/nw1/eth-trace.sh 600 \$HOME/$TRACE > /dev/null 2>&1 < /dev/null &"
sleep 3
log "XenonEthernet $VER; uptime: $(x uptime); trace ~/$TRACE"
log "before: clusters $(clusters); events $(events)"
for i in $(seq 1 "$N"); do
  x "echo \"\$(date '+%F %T') nw1-xflood: flood $i starts\" >> ~/osx360-network/nw1/test-state.log; sync" 2>/dev/null
  x 'killall nc 2>/dev/null; true' >/dev/null 2>&1
  timeout $((FSECS + 30)) ssh $S xbox "nc -u -l -p $PUDP > /dev/null" >/dev/null 2>&1 &
  srv=$!; sleep 2
  sent=$(flood "$FSECS" 18 0)
  tend=$(now)
  back=""; for s in $(seq 1 120); do if alive; then back=$(secs $tend $(now)); break; fi; sleep 0.5; done
  sshok=""; for s in $(seq 1 6); do if XT=10 x true 2>/dev/null; then sshok=$(secs $tend $(now)); break; fi; sleep 5; done
  if [ -z "$back" ] || [ -z "$sshok" ]; then
    fail "flood $i: link not back (ping ${back:-never}, ssh ${sshok:-never} s after the flood)"
    log "trace stays on the Xbox: ~/$TRACE; SUMMARY failures=$(failures) (stopped: link lost)"; exit 1
  fi
  x 'killall nc 2>/dev/null; true' >/dev/null 2>&1; kill $srv 2>/dev/null; wait $srv 2>/dev/null
  log "flood $i: sent $sent datagrams of 18 bytes in $FSECS s; ping back after $back s, ssh after $sshok s; clusters right after $(clusters)"
  sleep "$IDLE"
  log "after flood $i and $IDLE s idle: clusters $(clusters); events $(events)"
done
log "10 MiB check: $(ethcheck)"
alive && log "ping answers" || fail "no ping at the end"
XT=20 x true && log "SSH works" || fail "no SSH at the end"
x "touch \$HOME/$TRACE.stop; sleep 2; cat \$HOME/$TRACE" > "$D/$(basename "$TRACE")" 2>/dev/null \
  && log "trace copied to $D/$(basename "$TRACE") ($(grep -c '^T ' "$D/$(basename "$TRACE")") samples)"
log "SUMMARY nw1-xflood failures=$(failures)"
