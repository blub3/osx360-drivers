#!/bin/bash
# The network thread's 5 minutes on the gpu thread's profile rfsh1 (the screen copy in bands of
# 16 rows with interrupts on; XenonEthernet is the default's). Criteria N1 to N6:
# docs/network-log.md, "2026-12-06 17:12". Runs on the Linux host while `network` holds the desk.
#
# Usage: [FLOOD=yes] rfsh1-net.sh
#   FLOOD=yes adds N6, a paced UDP stream that can stop the default driver's receiver for good:
#   only on the owner's word in the sitting. Without it nothing here can stop the link.
# Log: $XBOX_TEST_OUT/rfsh1-net.log (default ~/xbox-test-logs).
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
export LC_ALL=C   # awk reads and prints decimal points, not the desktop's commas
LOG=$D/rfsh1-net.log
DESK=${DESK:-$HOME/Documents/Development/osx360/coordination/xbox/desk.sh}
GAPS="python3 -I $(dirname "$0")/ping-gaps.py 20"
echo "==== $(date '+%F %T') rfsh1-net FLOOD=${FLOOD:-no}" >> "$LOG"
$DESK check network || { log "STOP: network does not hold the desk"; exit 3; }

# Bases of the same screen size (docs/network-log.md): nc means in MiB/s.
#   1080p: gdvfix boot of 13:15:57, measured 13:21 to 13:24; ping not measured (about 0.7 s of 1.2 s deaf)
#   720p:  gdvfix boot of 16:37:32, measured 16:46 to 16:49; ping deaf 302 ms every 760 ms, longest 291 ms
judge() { if [ "$2" -eq 0 ]; then log "$1 ok $3"; else fail "$1 $3"; fi; }
gap_max()  { sed -n 's/.*replies at most \([0-9]*\) ms.*/\1/p'; }
gap_lost() { sed -n 's/.*sent (\([0-9]*\) lost).*/\1/p'; }
gap_win()  { sed -n 's/.*lost), \([0-9]*\) deaf windows.*/\1/p'; }

# ---- N1: what booted.
MODE=$(x "grep -h 'XenonFramebufferTest: \\(attached to\\|probe score\\)' /var/log/system.log | tail -1" | grep -o '[0-9]\{3,4\}x[0-9]\{3,4\}' | head -1)
# The kernel's own line only: other threads' greps for it are logged by sudo with the same words.
REFRESH=$(x "grep -h 'kernel\\[0\\]:.*refresh candidates' /var/log/system.log | tail -1 | sed 's/^.*kernel\\[0\\]: //' | cut -c1-160")
VER=$(x 'kextstat' | sed -n 's/.*osx360\.XenonEthernet (\([^)]*\)).*/\1/p')
log "N1: screen $MODE; XenonPE: ${REFRESH:-no refresh line}; XenonEthernet $VER; uptime: $(x uptime)"
case $MODE in
  1920x1080) BUP=4.94; BDN=4.78; PLO=6.5; PHI=8.5 ;;
  1280x720)  BUP=6.86; BDN=6.88; PLO=8.0; PHI=10.0 ;;
  *) log "STOP: screen size not read ($MODE); no base to compare with"; exit 4 ;;
esac
[ -n "$REFRESH" ]; judge N1 $? "the refresh candidates' line is in system.log for this boot"

# ---- N2: 20 ms ping at rest, 30 s.
ping -i 0.02 -c 1500 -W 1 "$XBOX_IP" > "$D/rfsh1-ping-rest.txt" 2>&1
g=$($GAPS < "$D/rfsh1-ping-rest.txt"); log "N2: at rest: $g"
m=$(echo "$g" | gap_max); l=$(echo "$g" | gap_lost)
log "N2: ring fill at the flood's 8500 frames/s for the longest reply: about $(( ${m:-999} * 85 / 10 )) of 256 descriptors"
[ "${l:-1}" -eq 0 ] && [ "${m:-999}" -le 30 ]; judge N2 $? "1500 answered, longest ${m:-?} ms (at most 30 wanted; lost ${l:-?})"

# ---- N3, N4, N5: 64 MiB up and down three times with nc, SSH once, a 20 ms ping beside.
ping -i 0.02 -W 1 "$XBOX_IP" > "$D/rfsh1-ping-load.txt" 2>&1 &
pp=$!
bash "$(dirname "$0")/../../tools/host/eth-measure.sh" now 64 3 > "$D/rfsh1-eth-measure.out" 2>&1
kill -INT $pp 2>/dev/null; wait $pp 2>/dev/null
grep -E 'run [0-9]+:|ssh_up|top_up|FAIL' "$D/rfsh1-eth-measure.out" | sed 's/^/  /' | tee -a "$LOG" >&2
UP=$(sed -n 's/.*run [0-9]*: nc_up=\([0-9.]*\) .*/\1/p' "$D/rfsh1-eth-measure.out" | awk '{s+=$1; n++} END {if (n == 3) printf "%.2f", s/n}')
DN=$(sed -n 's/.*run [0-9]*: .*nc_down=\([0-9.]*\) .*/\1/p' "$D/rfsh1-eth-measure.out" | awk '{s+=$1; n++} END {if (n == 3) printf "%.2f", s/n}')
log "N3: nc means: up ${UP:-?}, down ${DN:-?} MiB/s; base ($MODE) up $BUP, down $BDN; predicted $PLO to $PHI"
awk -v u="$UP" -v d="$DN" -v bu="$BUP" -v bd="$BDN" 'BEGIN { exit !(u != "" && d != "" && u >= 0.95 * bu && d >= 0.95 * bd) }'
judge N3a $? "no regression: each way at least 0.95 of the base"
awk -v u="$UP" -v d="$DN" -v lo="$PLO" 'BEGIN { exit !(u != "" && d != "" && u >= lo && d >= lo) }' \
  && log "N3b the prediction holds: both ways at least $PLO MiB/s" \
  || log "N3b the prediction does not hold: both ways at least $PLO MiB/s wanted (recorded, not a fail)"
g=$($GAPS < "$D/rfsh1-ping-load.txt"); log "N4: beside the transfers: $g"
m=$(echo "$g" | gap_max); l=$(echo "$g" | gap_lost); w=$(echo "$g" | gap_win)
log "N4: ring fill at 8500 frames/s for the longest reply: about $(( ${m:-999} * 85 / 10 )) of 256 descriptors"
[ "${l:-1}" -eq 0 ] && [ "${m:-999}" -le 30 ] && [ "${w:-1}" -eq 0 ]
judge N4 $? "all answered (lost ${l:-?}), longest ${m:-?} ms (at most 30 wanted), windows over 50 ms: ${w:-?} (0 wanted)"
XT=20 x true; judge N5 $? "SSH works after the transfers; $(grep -o 'ssh_up=[0-9.]* ssh_down=[0-9.]*' "$D/rfsh1-eth-measure.out")"

# ---- N6 (FLOOD=yes only): 10 s of 1400-byte UDP datagrams paced at 8500/s, as nw1t's large flood.
if [ "${FLOOD:-no}" = yes ]; then
  log "N6: the stream starts (10 s, 8500/s); the default driver cannot restart a stopped receiver"
  x "echo \"\$(date '+%F %T') rfsh1-net: N6 stream starts\" >> ~/osx360-network/rfsh1-state.log; sync" 2>/dev/null
  ping -i 0.02 -W 1 -w 12 "$XBOX_IP" > "$D/rfsh1-ping-flood.txt" 2>&1 &
  pp=$!
  sent=$(python3 -I -c '
import socket, sys, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); data = bytes(1400); n = 0
t0 = time.time(); end = t0 + 10
while time.time() < end:
    due = int((time.time() - t0) * 8500)
    while n < due:
        try: s.sendto(data, (sys.argv[1], 5003))
        except OSError: pass
        n += 1
    time.sleep(0.001)
print(n)' "$XBOX_IP")
  tend=$(now)
  back=""; for i in $(seq 1 20); do if ping -c 1 -W 1 "$XBOX_IP" >/dev/null 2>&1; then back=$(secs $tend $(now)); break; fi; sleep 0.25; done
  wait $pp 2>/dev/null
  sshok=""; for i in 1 2 3 4 5 6; do if XT=10 x true 2>/dev/null; then sshok=$(secs $tend $(now)); break; fi; sleep 5; done
  log "N6: $sent datagrams; during the stream: $($GAPS < "$D/rfsh1-ping-flood.txt")"
  if [ -z "$back" ] || [ -z "$sshok" ]; then
    fail "N6 link not back (ping ${back:-never}, SSH ${sshok:-never}): the receiver stopped; the owner starts the console by hand (default gdvfix)"
  else
    ec=$(ethcheck)
    awk -v b="$back" -v s="$sshok" 'BEGIN { exit !(b <= 5 && s <= 30) }' && [ "$ec" = ok ]
    judge N6 $? "ping back after $back s (5 wanted), SSH after $sshok s (30 wanted), 10 MiB check $ec"
  fi
else
  log "N6 not run (FLOOD=yes only on the owner's word)"
fi
n=$(awk '/^==== /{c=0} / FAIL /{c++} END{print c+0}' "$LOG")
log "SUMMARY rfsh1-net fails=$n"
