#!/bin/bash
# Part A of queue row 127: the network base on the default l3s (three processors, PIR 0, 2, 4;
# XenonEthernet 0.0.6d1 as booted). Recorded, not judged: this thread has measured nothing on three
# processors yet. About 5 minutes; transfers and pings only: nothing is loaded, no flood, no
# processor is stopped or started (eth-measure.sh only in its mode "now").
# Prediction, written before the run (docs/network-log.md, 2026-12-14): nc 6 to 9.5 MiB/s each way
# (one processor on rfsh1: up 9.45, down 9.63; the SMP audit measured 25 to 35 % less with two).
#
# Usage: l3s-base.sh            Runs on the Linux host while `network` holds the desk.
# Log: $XBOX_TEST_OUT/l3s-base.log (default ~/xbox-test-logs).
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
export LC_ALL=C   # awk reads and prints decimal points, not the desktop's commas
LOG=$D/l3s-base.log
DESK=${DESK:-$HOME/Documents/Development/osx360/coordination/xbox/desk.sh}
GAPS="python3 -I $(dirname "$0")/ping-gaps.py 20"
echo "==== $(date '+%F %T') l3s-base" >> "$LOG"
$DESK check network || { log "STOP: network does not hold the desk"; exit 3; }

# ---- What runs.
VER=$(x 'kextstat' | sed -n 's/.*osx360\.XenonEthernet (\([^)]*\)).*/\1/p')
NCPU=$(x 'sysctl -n hw.availcpu')
XEN=$(x 'kextstat | grep -c "osx360\.Xenos"')
log "A0: XenonEthernet ${VER:-?}; processors running ${NCPU:-?}; Xenos kexts loaded ${XEN:-?}; $(desktop); uptime: $(x uptime)"
log "A0: $($DESK state 2>&1 | tail -1)"
[ "$NCPU" = 3 ] || log "A0 NOTE: not three processors: this is not the l3s base"

# ---- A1: 20 ms ping at rest, 30 s.
ping -i 0.02 -c 1500 -W 1 "$XBOX_IP" > "$D/l3s-ping-rest.txt" 2>&1
log "A1: 20 ms ping at rest: $($GAPS < "$D/l3s-ping-rest.txt")"

# ---- A2, A3: 64 MiB up and down three times with nc, SSH once, top, a 20 ms ping beside.
ping -i 0.02 -W 1 "$XBOX_IP" > "$D/l3s-ping-load.txt" 2>&1 &
pp=$!
bash "$(dirname "$0")/../../tools/host/eth-measure.sh" now 64 3 > "$D/l3s-eth-measure.out" 2>&1
kill -INT $pp 2>/dev/null; wait $pp 2>/dev/null
grep -E 'run [0-9]+:|ssh_up|top_up|FAIL|ABORT' "$D/l3s-eth-measure.out" | sed 's/^/  /' | tee -a "$LOG" >&2
UP=$(sed -n 's/.*run [0-9]*: nc_up=\([0-9.]*\) .*/\1/p' "$D/l3s-eth-measure.out" | awk '{s+=$1; n++} END {if (n == 3) printf "%.2f", s/n}')
DN=$(sed -n 's/.*run [0-9]*: .*nc_down=\([0-9.]*\) .*/\1/p' "$D/l3s-eth-measure.out" | awk '{s+=$1; n++} END {if (n == 3) printf "%.2f", s/n}')
log "A2: nc means: up ${UP:-?}, down ${DN:-?} MiB/s (predicted 6 to 9.5; rfsh1 one processor 9.45 and 9.63)"
log "A2: $(grep -o 'ssh_up=[0-9.]* ssh_down=[0-9.]*' "$D/l3s-eth-measure.out" | tail -1) (rfsh1: 5.12 and 5.22)"
log "A3: 20 ms ping beside the transfers: $($GAPS < "$D/l3s-ping-load.txt")"

# ---- A4: SSH after the transfers.
if XT=20 x true; then log "A4: SSH works after the transfers"; else fail "A4 SSH after the transfers"; fi
log "SUMMARY l3s-base fails=$(failures)"
