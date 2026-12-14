#!/bin/bash
# NW-1 sitting test: force each receive case of XenonEthernet and check that the link survives.
#
# Runs on the Linux host, after the Xbox booted a test profile: the default's drivers with only
# XenonEthernet replaced, keys XenonEthernetRxRestart and XenonEthernetTestKnobs on. Since
# 2026-12-14 that is nw1l (NW1L.ELF + XN1L.MKE: the default l3s's drivers, three processors PIR 0,
# 2, 4, with XenonEthernet 0.0.6d10 = 0.0.6d7's full-ring kick and receive watchdog plus main's
# packet counts). Before it nw1s (0.0.6d7 on rfsen's drivers, WANT_VER=0.0.6d7 BASE=rfsen), nw1r,
# nw1u (none run) and nw1t (0.0.6d2, WANT_VER=0.0.6d2). The desk is claimed and the stick's
# default is already back on the default profile (so that a restart after a lost link boots
# it). BASE=gdvfix gives the old judgment of P0 (recorded only).
#
# Usage: nw1-test.sh [floods] [flood-seconds]      (defaults: 3 floods of 30 s)
# Log: $XBOX_TEST_OUT/nw1-test.log (default ~/xbox-test-logs). Pass criteria: docs/network-log.md.
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
export LC_ALL=C   # awk compares decimal points, not the desktop's commas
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
state() { x "echo \"\$(date '+%F %T') nw1-test: $*\" >> ~/osx360-network/nw1/test-state.log; sync" 2>/dev/null; log "state: $*"; }
alive() { ping -c 1 -W 1 "$XBOX_IP" >/dev/null 2>&1; }

# ---- TCP transfers. nc ran at 11.2 MiB/s on 2026-11-25, but on 2026-12-06 10:25 (gdvfix, screen
# saver) the same commands moved nothing while SSH worked; the cause is not found yet. So the
# script waits until the Xbox listens, counts what arrived, and falls back to SSH ($VIA) when a
# 1 MiB check over nc fails. nc's messages go to $NCERR.
NCERR=$D/nw1-nc.err
VIA=nc
# True when the Xbox listens on TCP port $1 (tries for about 30 s).
listening() {
  local i
  for i in $(seq 1 15); do
    x "netstat -an -p tcp | grep -q '[.]$1 .*LISTEN'" 2>/dev/null && return 0
    sleep 1
  done
  return 1
}
# Upload the local file $1 to the Xbox path $2. Prints "bytes-arrived seconds".
up() {
  local t0 t1 srv
  x "killall nc 2>/dev/null; rm -f $2; true" >/dev/null 2>&1
  if [ "$VIA" = nc ]; then
    timeout 300 ssh $S xbox "nc -l -p $PUP > $2" < /dev/null &
    srv=$!
    if ! listening $PUP; then
      log "nc up: the Xbox does not listen on $PUP"; kill $srv 2>/dev/null; wait $srv 2>/dev/null; echo "0 0"; return
    fi
    t0=$(now); timeout 300 nc -N -w 30 "$XBOX_IP" "$PUP" < "$1" 2>>"$NCERR"; t1=$(now)
    sleep 1; x 'killall nc 2>/dev/null; true' >/dev/null 2>&1; wait $srv 2>/dev/null
  else
    t0=$(now); XT=300 x "cat > $2" < "$1"; t1=$(now)
  fi
  echo "$(x "wc -c < $2" | tr -d ' ') $(secs $t0 $t1)"
}
# Download the Xbox file $1 ($3 bytes) to the local file $2. Prints "bytes-arrived seconds".
down() {
  local t0 t1 srv
  rm -f "$2"
  x 'killall nc 2>/dev/null; true' >/dev/null 2>&1
  if [ "$VIA" = nc ]; then
    timeout 300 ssh $S xbox "nc -l -p $PDOWN < $1" < /dev/null > /dev/null &
    srv=$!
    if ! listening $PDOWN; then
      log "nc down: the Xbox does not listen on $PDOWN"; kill $srv 2>/dev/null; wait $srv 2>/dev/null; echo "0 0"; return
    fi
    t0=$(now); timeout 300 nc -d -w 30 "$XBOX_IP" "$PDOWN" 2>>"$NCERR" | head -c "$3" > "$2"; t1=$(now)
    sleep 1; x 'killall nc 2>/dev/null; true' >/dev/null 2>&1; wait $srv 2>/dev/null
  else
    t0=$(now); XT=300 x "cat $1" > "$2"; t1=$(now)
  fi
  echo "$(stat -c %s "$2" 2>/dev/null || echo 0) $(secs $t0 $t1)"
}
# Keeps nc when 1 MiB goes up and down intact over it, else switches $VIA to ssh.
pick_via() {
  local f=$D/nw1-1m.bin s u d
  [ -f "$f" ] || head -c 1048576 /dev/urandom > "$f"
  s=$(md5sum < "$f" | cut -d' ' -f1)
  VIA=nc
  u=$(up "$f" /tmp/osx360-network-1m.bin)
  d=$(down /tmp/osx360-network-1m.bin "$D/nw1-1m.down" 1048576)
  if [ "$(x 'md5 -q /tmp/osx360-network-1m.bin')" = "$s" ] && [ "$(md5sum < "$D/nw1-1m.down" | cut -d' ' -f1)" = "$s" ]; then
    log "transport: nc (1 MiB check: up $u, down $d as bytes and seconds)"
  else
    VIA=ssh
    log "transport: ssh, because nc failed the 1 MiB check (up $u, down $d as bytes and seconds; nc said: $(tail -3 "$NCERR" 2>/dev/null | tr '\n' ' '))"
  fi
  x 'rm -f /tmp/osx360-network-1m.bin' >/dev/null 2>&1
}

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
WANT=${WANT_VER:-0.0.6d10}
NEWEV=RxFull; [ "$WANT" = 0.0.6d2 ] && NEWEV=TestStall
if [ "$VER" != "$WANT" ] || [ -z "$(ev "$E0" TestStall)" ] || [ -z "$(ev "$E0" $NEWEV)" ] || [ "${KEYS:-0}" -ne 2 ]; then
  log "ABORT: not the test driver (want $WANT, XenonEthTestStall and XenonEth$NEWEV, both keys Yes in the registry)"
  exit 1
fi
log "desktop: $(desktop); panic.log: $(panicked && echo present || echo none)"
NCPU=$(x 'sysctl -n hw.availcpu' 2>/dev/null)
log "processors running (hw.availcpu): ${NCPU:-?}"
if [ "${BASE:-l3s}" = l3s ] && [ "$NCPU" != 3 ]; then fail "P1a processors running ${NCPU:-?} (3 wanted on l3s's drivers)"; fi
C0=$(clusters)
log "mbuf clusters in use at start: $C0"
# en3's counts (0.0.6d9 and later count them): "Ipkts Ierrs Ibytes Opkts Oerrs Obytes" of the link
# row of `netstat -inb`, named by the header, counted from the right (as nw5-test.sh).
stats() {
  x 'netstat -inb -I en3' | awk '
    NR == 1 { for (i = 1; i <= NF; i++) h[$i] = NF - i; next }
    /<Link/ { print $(NF-h["Ipkts"]), $(NF-h["Ierrs"]), $(NF-h["Ibytes"]), $(NF-h["Opkts"]), $(NF-h["Oerrs"]), $(NF-h["Obytes"]); exit }'
}
# One of stats()'s six numbers: st "$s" N (1 Ipkts, 2 Ierrs, 4 Opkts, 5 Oerrs).
st() { echo "$1" | awk -v n="$2" '{ print $n + 0 }'; }
COUNTS=no; case "$WANT" in 0.0.6d2|0.0.6d7) ;; *) COUNTS=yes ;; esac
S0=$(stats); log "en3 counts at start (Ipkts Ierrs Ibytes Opkts Oerrs Obytes): ${S0:-none}"

# ---- P0: the base. The old screen copy (gdvfix) held interrupts off for 0.3 to 0.7 s and filled
# the ring at the flood's rate in every window (the lead's finding, 2026-12-06 16:40). rfsh1's
# copy (bands with interrupts on) is the base since 18:42: on its boot of 17:32:14 the 20 ms ping
# had a longest reply of 9 ms at rest. rfsen (the default since 2026-12-07) is rfsh1 with only
# XenonSMC changed (the sensor poll). So P0 checks that the base has rfsh1's copy: the kernel's
# refresh line, and the longest reply at rest at most 30 ms (the ring at 8500 frames/s).
# Then the floods fill the ring only on the test knob's holds (and the small flood's bursts).
# l3s (the default since 2026-12-14 10:44) has rfsen's copy too, but its boot loses the first
# kernel lines in system.log (the lead, 14:16), XenonPE's refresh line among them: there P0
# records the line if it is there and judges only the longest reply at rest.
GAPS="python3 -I $(dirname "$0")/ping-gaps.py 20"
log "screen mode of this boot: $(x "grep -h 'XenonFramebufferTest: \(attached to\|probe rejected\|probe score\)' /var/log/system.log | tail -2 | cut -c1-160" | tr '\n' ' ')"
REFRESH=$(x "grep -h 'kernel\\[0\\]:.*refresh candidates' /var/log/system.log | tail -1 | sed 's/^.*kernel\\[0\\]: //' | cut -c1-160")
log "XenonPE: ${REFRESH:-no refresh line}"
ping -i 0.02 -c 750 -W 1 "$XBOX_IP" > "$D/nw1-ping20-rest.txt" 2>&1
g=$($GAPS < "$D/nw1-ping20-rest.txt"); log "20 ms ping at rest: $g"
m=$(echo "$g" | sed -n 's/.*replies at most \([0-9]*\) ms.*/\1/p')
if [ "${BASE:-l3s}" = l3s ]; then
  [ -n "$REFRESH" ] || log "P0 XenonPE's refresh line: not shown (l3s loses the boot's first kernel lines)"
  [ "${m:-999}" -le 30 ] || fail "P0 longest reply at rest ${m:-?} ms (at most 30 wanted)"
elif [ "$BASE" = rfsen ] || [ "$BASE" = rfsh1 ]; then
  [ -n "$REFRESH" ] || fail "P0 no refresh line of XenonPE in system.log: not rfsh1's copy"
  [ "${m:-999}" -le 30 ] || fail "P0 longest reply at rest ${m:-?} ms (at most 30 wanted; rfsh1's base 9 ms)"
fi
ping -i 0.02 -W 1 "$XBOX_IP" > "$D/nw1-ping20-run.txt" 2>&1 &
PING20=$!
ping20_end() {
  kill -INT $PING20 2>/dev/null; wait $PING20 2>/dev/null
  log "20 ms ping during the run ($D/nw1-ping20-run.txt): $($GAPS < "$D/nw1-ping20-run.txt")"
}

# ---- A record on the Xbox's disk, once a second with sync, for the case that the link dies
# (2026-12-06 12:54: the link died in flood 1 and the console kept nothing we could read).
TRACE=osx360-network/nw1/trace-$(date +%m%d-%H%M).log
x "cat > osx360-network/nw1/eth-trace.sh" < "$(dirname "$0")/eth-trace.sh"
x "sudo nohup nice -n -10 sh osx360-network/nw1/eth-trace.sh 1200 \$HOME/$TRACE > /dev/null 2>&1 < /dev/null &"
sleep 3
log "trace on the Xbox: ~/$TRACE; $(x "grep 'trace start' \$HOME/$TRACE")"
trace_end() {   # stop the trace and copy it here (only while the link works)
  x "touch \$HOME/$TRACE.stop; sleep 2; cat \$HOME/$TRACE" > "$D/$(basename "$TRACE")" 2>/dev/null \
    && log "trace copied to $D/$(basename "$TRACE") ($(grep -c '^T ' "$D/$(basename "$TRACE")") samples)"
}
# Ends the run when the link does not come back: the trace stays on the Xbox.
lost() {
  fail "$1: link not back; the owner restarts the console (the default profile)"
  ping20_end
  log "trace stays on the Xbox: ~/$TRACE (it ends by itself after 1200 s); read it after the restart"
  log "SUMMARY failures=$(failures) (stopped: link lost)"
  exit 1
}
# True when the Xbox answers a ping within about $1 seconds.
answers() { local i; for i in $(seq 1 "$1"); do alive && return 0; sleep 0.5; done; return 1; }

# ---- P1b: the watchdog on a quiet link. 20 s without a command from here: in every second
# without a received frame the watchdog handles what waits and kicks the receiver, which
# libxenon does after every frame it sends. The kick must not harm a running receiver.
a=$(events)
state "P1b start: 20 s quiet; events $a"
sleep 20
answers 6 || lost "P1b (no ping within 3 s after 20 s quiet)"
XT=30 x true 2>/dev/null || lost "P1b (no SSH within 30 s after 20 s quiet)"
b=$(events)
log "P1b: RxWatchKick +$(evd "$a" "$b" RxWatchKick), RxLate +$(evd "$a" "$b" RxLate) in 20 s quiet; ping and SSH answer; events: $b"

# ---- P2: TCP transfers with the injected no-mbuf and failed-set cases.
state "P2 start: $MIB MiB up and down with injections"
F=$D/nw1-$MIB.bin
[ -f "$F" ] || head -c "$BYTES" /dev/urandom > "$F"
SUM=$(md5sum < "$F" | cut -d' ' -f1)
pick_via
a=$(events)
U=$(up "$F" /tmp/osx360-network-up.bin)
UPSUM=$(x 'md5 -q /tmp/osx360-network-up.bin')
DN=$(down /tmp/osx360-network-up.bin "$D/nw1-down.bin" "$BYTES")
DOWNSUM=$(md5sum < "$D/nw1-down.bin" | cut -d' ' -f1)
x 'rm -f /tmp/osx360-network-up.bin' >/dev/null 2>&1; rm -f "$D/nw1-down.bin"
b=$(events)
INJ_NB=$(evd "$a" "$b" TestNoBuffer); INJ_SF=$(evd "$a" "$b" TestSetFailed)
RX_NB=$(evd "$a" "$b" RxNoBuffer); RX_SF=$(evd "$a" "$b" RxSetFailed)
log "P2 over $VIA: up ${U% *} bytes in ${U#* } s md5 ${UPSUM:-none}, down ${DN% *} bytes in ${DN#* } s md5 ${DOWNSUM:-none}, expected $SUM"
log "P2: injected no-mbuf $INJ_NB, failed-set $INJ_SF; handled RxNoBuffer +$RX_NB, RxSetFailed +$RX_SF; events: $b"
[ "$UPSUM" = "$SUM" ] || fail "P2 upload checksum"
[ "$DOWNSUM" = "$SUM" ] || fail "P2 download checksum"
[ "$INJ_NB" -ge 40 ] || fail "P2 fewer than 40 injected no-mbuf drops ($INJ_NB)"
[ "$INJ_SF" -ge 20 ] || fail "P2 fewer than 20 injected failed sets ($INJ_SF)"
[ "$RX_NB" -ge "$INJ_NB" ] || fail "P2 RxNoBuffer +$RX_NB below the injected $INJ_NB"
[ "$RX_SF" -ge "$INJ_SF" ] || fail "P2 RxSetFailed +$RX_SF below the injected $INJ_SF"
if [ $COUNTS = yes ]; then
  # P7a/P7b: 64 MiB each way is at least 46,345 full frames (1448 bytes of TCP data each); a
  # dropped frame (no mbuf, or a replaced frame whose set failed) is an input error.
  S2=$(stats)
  dI=$(( $(st "$S2" 1) - $(st "$S0" 1) )); dO=$(( $(st "$S2" 4) - $(st "$S0" 4) ))
  dIE=$(( $(st "$S2" 2) - $(st "$S0" 2) )); dOE=$(( $(st "$S2" 5) - $(st "$S0" 5) ))
  log "P7 counts over P0 to P2: Ipkts +$dI, Opkts +$dO, Ierrs +$dIE, Oerrs +$dOE (RxNoBuffer +$RX_NB, RxSetFailed +$RX_SF in P2); now: $S2"
  [ "$dI" -ge 44000 ] || fail "P7a Ipkts +$dI over the transfers (at least 44000 wanted)"
  [ "$dO" -ge 44000 ] || fail "P7a Opkts +$dO over the transfers (at least 44000 wanted)"
  [ "$dIE" -ge "$RX_NB" ] && [ "$dIE" -le $((RX_NB + RX_SF + 20)) ] || fail "P7b Ierrs +$dIE outside RxNoBuffer +$RX_NB to RxNoBuffer + RxSetFailed + 20"
fi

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
    fail "P3 flood $i ($kind): link not back (ping ${back:-never}, ssh ${sshok:-never} s after the flood); the owner restarts the console (the default profile)"
    log "trace stays on the Xbox: ~/$TRACE (it ends by itself after 1200 s); read it after the restart"
    ping20_end
    log "SUMMARY failures=$(failures) (stopped: link lost)"
    exit 1
  fi
  x 'killall nc 2>/dev/null; true' >/dev/null 2>&1; kill $srv 2>/dev/null; wait $srv 2>/dev/null
  b=$(events)
  H=$(evd "$a" "$b" RxHalt); R=$(evd "$a" "$b" RxRestart); ST=$(evd "$a" "$b" TestStall)
  FU=$(evd "$a" "$b" RxFull); LA=$(evd "$a" "$b" RxLate); WK=$(evd "$a" "$b" RxWatchKick)
  loss=$(sed -n 's/.* \([0-9.]*\)% packet loss.*/\1/p' "$D/nw1-ping-$i.txt")
  ec=$(ethcheck)
  log "flood $i ($kind): sent $sent datagrams; ping back after $back s, ssh after $sshok s; ping loss during flood ${loss:-?}%; RxHalt +$H RxRestart +$R RxFull +$FU RxLate +$LA RxWatchKick +$WK TestStall +$ST; 10 MiB check: $ec"
  [ "$R" = "$H" ] || fail "P3 flood $i: RxRestart +$R differs from RxHalt +$H"
  awk -v b="$back" 'BEGIN { exit !(b <= 5) }' || fail "P3 flood $i: ping back after $back s (more than 5)"
  awk -v s="$sshok" 'BEGIN { exit !(s <= 30) }' || fail "P3 flood $i: SSH back after $sshok s (more than 30)"
  [ "$ec" = ok ] || fail "P3 flood $i: 10 MiB check $ec"
  state "flood $i done: $b"
done
E1=$(events)
HALTS=$(evd "$E0" "$E1" RxHalt)
STALLS=$(evd "$E0" "$E1" TestStall)
if [ "$WANT" = 0.0.6d2 ]; then
  log "floods: RxHalt +$HALTS, TestStall +$STALLS in all"
  [ "$HALTS" -ge 1 ] || fail "P3 no receive halt was forced (RxHalt +0); the restart is untested"
else
  # 2026-12-06 nw1t: a full ring stopped the receiver with no RxHalt. 0.0.6d7 kicks it.
  FULLS=$(evd "$E0" "$E1" RxFull)
  log "floods: RxHalt +$HALTS, RxFull +$FULLS, TestStall +$STALLS in all"
  [ "$FULLS" -ge 1 ] || fail "P3 no full ring was handled (RxFull +0); the full-ring kick is untested"
fi

# ---- P5: no mbuf leak, no panic, desktop up.
sleep 60
C1=$(clusters)
log "mbuf clusters in use after 60 s idle: $C1 (start $C0)"
[ "$C1" -le $((C0 + 32)) ] || fail "P5 mbuf clusters $C1, more than start $C0 + 32"
if [ "$WANT" != 0.0.6d2 ]; then
  # The 60 s were quiet: the watchdog kicked in its idle seconds. Reception must still work.
  ec=$(ethcheck)
  E2=$(events)
  log "P5: 10 MiB check after 60 s idle: $ec; RxWatchKick +$(evd "$E1" "$E2" RxWatchKick) in it, $(ev "$E2" RxWatchKick) in all; RxLate $(ev "$E2" RxLate) in all"
  [ "$ec" = ok ] || fail "P5 10 MiB check after 60 s idle: $ec"
  [ "$(ev "$E2" RxWatchKick)" -ge 1 ] || fail "P5 the watchdog never kicked (RxWatchKick 0): the idle kick is untested"
fi
panicked && fail "P5 panic.log present"
d=$(desktop); log "desktop: $d"
[ "$d" = "ws=1 finder=1 dock=1" ] || fail "P5 desktop: $d"
log "system.log lines of this boot: $(x 'grep -c "XenonEthernet: " /var/log/system.log')"
x 'grep "XenonEthernet: " /var/log/system.log | tail -25' | tee -a "$LOG" >&2
E3=$(events)
log "events at the end: $E3"
if [ $COUNTS = yes ]; then
  S3=$(stats); dOE=$(( $(st "$S3" 5) - $(st "$S0" 5) ))
  log "P7c en3 counts at the end: $S3 (Oerrs +$dOE over the run)"
  [ "$dOE" = 0 ] || fail "P7c Oerrs +$dOE over the run (0 wanted: no frame failed to map)"
fi
[ -n "$(ev "$E3" IntStatusSeen)" ] && log "interrupt status bits seen: $(printf '0x%X' "$(ev "$E3" IntStatusSeen)")"
trace_end
ping20_end
log "SUMMARY failures=$(failures)"
