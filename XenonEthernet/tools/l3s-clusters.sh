#!/bin/bash
# l3s-clusters.sh: the control for row 127's P5 on the default's own XenonEthernet (0.0.6d1).
# Does the default also hold more mbuf clusters after the first traffic of a kind, and keep them?
# If yes, the hold of nw1l (350 -> 538, then flat) is the kernel's or IONetworkingFamily's; if the
# default returns to its start, the hold is 0.0.6d10's. Only traffic the default takes: no flood,
# no injection, nothing loaded, no restart, no GUI restart.
#
# Two identical rounds of: a 20 ms ping (1500 pings, 30 s), nc 64 MiB up, nc 64 MiB down, an SSH
# copy of 16 MiB up and down. "mbuf clusters in use / pool" and the mbufs in use after each kind,
# then after 60 s idle. The Xbox's trace (eth-trace.sh, on its disk since 2026-12-14) samples the
# count every second. About 4 minutes.
#
# Usage: l3s-clusters.sh [rounds] [idle-seconds]      (defaults 2 60)
# Runs on the Linux host while `network` holds the desk. Log: $XBOX_TEST_OUT/l3s-clusters.log
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
export LC_ALL=C
LOG=$D/l3s-clusters.log
ROUNDS=${1:-2}; IDLE=${2:-60}
MIB=64; BYTES=$((MIB * 1048576)); SMALL=$((16 * 1048576)); PUP=5001; PDOWN=5002
WANT=${WANT_VER:-0.0.6d1}
DESK=${DESK:-$HOME/Documents/Development/osx360/coordination/xbox/desk.sh}
echo "==== $(date '+%F %T') l3s-clusters $ROUNDS rounds, idle $IDLE s" >> "$LOG"
$DESK check network || { log "STOP: network does not hold the desk"; exit 3; }

# "in-use/pool mbufs" from netstat -m, e.g. "350/724 262".
snap() {
  x 'netstat -m' | awk '/mbufs in use/ { m = $1 } /mbuf clusters in use/ { c = $1 } END { print c, m }'
}
alive() { ping -c 1 -W 1 "$XBOX_IP" >/dev/null 2>&1; }
# Stops the run when the Xbox does not answer: nothing more on the Xbox.
check_link() {
  alive || { sleep 2; alive; } || { fail "$1: no ping; stopped, nothing more on the Xbox"; log "SUMMARY l3s-clusters failures=$(failures) (stopped)"; exit 1; }
  XT=30 x true 2>/dev/null || { fail "$1: ping answers, SSH does not (the 16:25 shape); stopped"; log "SUMMARY l3s-clusters failures=$(failures) (stopped)"; exit 1; }
}
listening() {
  local i
  for i in $(seq 1 15); do
    x "netstat -an -p tcp | grep -q '[.]$1 .*LISTEN'" 2>/dev/null && return 0
    sleep 1
  done
  return 1
}
nc_up() {   # BYTES zeros to the Xbox's /dev/null over nc; prints the bytes the Xbox counted
  local srv
  x 'killall nc 2>/dev/null; rm -f /tmp/osx360-test-nc-up.txt; true' >/dev/null 2>&1
  timeout 120 ssh $S xbox "nc -l -p $PUP | dd of=/dev/null bs=65536 2> /tmp/osx360-test-nc-up.txt" < /dev/null &
  srv=$!
  listening $PUP || { kill $srv 2>/dev/null; wait $srv 2>/dev/null; echo "not-listening"; return; }
  head -c "$BYTES" /dev/zero | timeout 120 nc -N -w 30 "$XBOX_IP" "$PUP" 2>/dev/null
  sleep 1; wait $srv 2>/dev/null
  x 'sed -n "s/^\([0-9]*\) bytes.*/\1/p" /tmp/osx360-test-nc-up.txt; rm -f /tmp/osx360-test-nc-up.txt'
}
nc_down() {   # BYTES zeros from the Xbox over nc; prints the bytes that arrived
  local srv got
  x 'killall nc 2>/dev/null; true' >/dev/null 2>&1
  timeout 120 ssh $S xbox "dd if=/dev/zero bs=65536 count=$((BYTES / 65536)) 2>/dev/null | nc -l -p $PDOWN" < /dev/null > /dev/null &
  srv=$!
  listening $PDOWN || { kill $srv 2>/dev/null; wait $srv 2>/dev/null; echo "not-listening"; return; }
  got=$(timeout 120 nc -d -w 30 "$XBOX_IP" "$PDOWN" 2>/dev/null | head -c "$BYTES" | wc -c)
  sleep 1; x 'killall nc 2>/dev/null; true' >/dev/null 2>&1; wait $srv 2>/dev/null
  echo "$got"
}

VER=$(x 'kextstat' | sed -n 's/.*osx360\.XenonEthernet (\([^)]*\)).*/\1/p')
[ "$VER" = "$WANT" ] || { log "ABORT: XenonEthernet ${VER:-?}, not $WANT"; exit 1; }
log "A0: XenonEthernet $VER; processors $(x 'sysctl -n hw.availcpu'); $(desktop); uptime: $(x uptime)"
log "A0: $($DESK state 2>&1 | tail -1)"
TRACE=osx360-network/nw1/trace-cl-$(date +%m%d-%H%M).log
x "sudo nohup nice -n -10 sh osx360-network/nw1/eth-trace.sh 600 \$HOME/$TRACE > /dev/null 2>&1 < /dev/null &"
sleep 3
log "trace on the Xbox: ~/$TRACE"
log "start: clusters/pool mbufs $(snap)"
for r in $(seq 1 "$ROUNDS"); do
  g=$(ping -i 0.02 -c 1500 -W 1 "$XBOX_IP" 2>&1 | grep -E "packets transmitted|^rtt" | tr "\n" " ")
  check_link "round $r ping"
  log "round $r after the 20 ms ping ($g): $(snap)"
  u=$(nc_up); check_link "round $r nc up"
  log "round $r after nc up ($u of $BYTES bytes): $(snap)"
  [ "$u" = "$BYTES" ] || fail "round $r nc up: $u of $BYTES bytes"
  d=$(nc_down); check_link "round $r nc down"
  log "round $r after nc down ($d of $BYTES bytes): $(snap)"
  [ "$d" = "$BYTES" ] || fail "round $r nc down: $d of $BYTES bytes"
  head -c "$SMALL" /dev/zero | XT=90 x 'cat > /dev/null'
  s=$(XT=90 x "dd if=/dev/zero bs=65536 count=$((SMALL / 65536)) 2>/dev/null" | wc -c)
  check_link "round $r ssh copy"
  log "round $r after the SSH copy (16 MiB up, $s bytes down): $(snap)"
  [ "$s" = "$SMALL" ] || fail "round $r ssh down: $s of $SMALL bytes"
done
sleep "$IDLE"
log "after $IDLE s idle: $(snap)"
check_link "the end"
x "touch \$HOME/$TRACE.stop; sleep 2; cat \$HOME/$TRACE" > "$D/$(basename "$TRACE")" 2>/dev/null \
  && log "trace copied to $D/$(basename "$TRACE") ($(grep -c '^T ' "$D/$(basename "$TRACE")") samples)"
log "SUMMARY l3s-clusters failures=$(failures)"
