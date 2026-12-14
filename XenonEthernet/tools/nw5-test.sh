#!/bin/bash
# nw5c: XenonEthernet 0.0.6d9, the default's driver (rfsen, 0.0.6d1) with the interface's packet
# and error counts and nothing else, on XN5C.MKE (XRSN.MKE with only XenonEthernet replaced).
# One start of the test profile, about 3 minutes of checks. Criteria C1 to C6 written before the
# run: docs/network-log.md on network/nw1-rx-hardening, "2026-12-08 nw5c criteria".
# Nothing here loads a kext or can stop the link (two 10 MiB copies through SSH, as ethcheck).
#
# Usage: nw5-test.sh        Log: $XBOX_TEST_OUT/nw5-test.log (default ~/xbox-test-logs).
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
export LC_ALL=C
LOG=$D/nw5-test.log
DESK=${DESK:-$HOME/Documents/Development/osx360/coordination/xbox/desk.sh}
HEALTH=${HEALTH:-$HOME/Documents/Development/osx360/osx360-drivers/tools/host/xbox-health.sh}
WANT=${WANT_VER:-0.0.6d9}
MIB10=10485760
FLOOR=$(( (MIB10 + 1459) / 1460 ))   # 7182: the fewest full frames (1460 bytes of payload) for 10 MiB
echo "==== $(date '+%F %T') nw5-test WANT=$WANT" >> "$LOG"
$DESK check network || { log "STOP: network does not hold the desk"; exit 3; }
judge() { if [ "$2" -eq 0 ]; then log "$1 ok $3"; else fail "$1 $3"; fi; }
inr() { [ -n "$1" ] && [ "$1" -ge "$2" ] && [ "$1" -le "$3" ]; }

# en3's link row of `netstat -inb`, named by the header (counted from the right, where no
# column is ever empty): prints "Ipkts Ierrs Ibytes Opkts Oerrs Obytes".
stats() {
  x 'netstat -inb -I en3' | awk '
    NR == 1 { for (i = 1; i <= NF; i++) h[$i] = NF - i; next }
    /<Link/ { print $(NF-h["Ipkts"]), $(NF-h["Ierrs"]), $(NF-h["Ibytes"]), $(NF-h["Opkts"]), $(NF-h["Oerrs"]), $(NF-h["Obytes"]); exit }'
}
tcp() { x 'netstat -s -p tcp' | awk '/^[ \t]*[0-9]+ packets sent$/ {s=$1} /^[ \t]*[0-9]+ packets received$/ {r=$1} END {print s+0, r+0}'; }

# ---- C1: what booted.
VER=$(x 'kextstat' | sed -n 's/.*osx360\.XenonEthernet (\([^)]*\)).*/\1/p')
BOOT=$(x "grep -h 'vm_page_bootstrap' /var/log/system.log | tail -1 | sed 's/^.*kernel\\[0\\]: //'")
# Lines of this boot only, by time: lines stamped at or after kern.boottime. (The vm_page_bootstrap
# line used to mark a boot, but the default l3s loses the boot's first kernel lines: the lead,
# 2026-12-14 14:16.) Month, day and time compared as one number; no year turn in system.log's span.
thisboot() {
  x "sh -s" 2>/dev/null <<EOF
b=\$(sysctl -n kern.boottime | tail -1 | sed 's/.*sec = \([0-9]*\),.*/\1/')
k=\$(date -r "\$b" '+%m %d %H%M%S')
awk -v k="\$k" -v pat='$1' 'BEGIN { split(k, K, " "); bk = (K[1] * 100 + K[2]) * 1000000 + K[3] }
{ m = (index("JanFebMarAprMayJunJulAugSepOctNovDec", \$1) + 2) / 3; split(\$3, t, ":")
  if ((m * 100 + \$2) * 1000000 + t[1] * 10000 + t[2] * 100 + t[3] >= bk && \$0 ~ pat) n++ }
END { print n + 0 }' /var/log/system.log
EOF
}
NOBUF=$(thisboot 'No interface statistics buffer')
DT=$(desktop)
log "C1: XenonEthernet ${VER:-not loaded}; ${BOOT:-no vm_page_bootstrap line}; $DT; uptime: $(x uptime)"
[ "$VER" = "$WANT" ] && [ "${NOBUF:-1}" -eq 0 ] && [ "$DT" = "ws=1 finder=1 dock=1" ]
judge C1 $? "XenonEthernet $WANT wanted; 'No interface statistics buffer' lines ${NOBUF:-?} (0 wanted); desktop $DT"

# ---- C2: the counts already moved at the first look (DHCP, ARP, the SSH logins of C1).
a=($(stats)); t0=($(tcp))
log "C2: en3 Ipkts ${a[0]} Ierrs ${a[1]} Ibytes ${a[2]} Opkts ${a[3]} Oerrs ${a[4]} Obytes ${a[5]}; tcp sent ${t0[0]} received ${t0[1]}"
[ "${#a[@]}" -eq 6 ] && [ "${a[0]}" -gt 0 ] && [ "${a[3]}" -gt 0 ]
judge C2 $? "Ipkts and Opkts above 0 at the first look"

# ---- C3: 10 MiB into the Xbox. C4: 10 MiB out of it. Both through SSH, as ethcheck.
f=$D/eth-check.bin; [ -f "$f" ] || head -c $MIB10 /dev/urandom > "$f"
L=$(md5sum < "$f" | cut -d' ' -f1)
up=$(XT=90 x 'cat > /tmp/osx360-nw5.bin; md5 -q /tmp/osx360-nw5.bin' < "$f" 2>/dev/null)
b=($(stats)); t1=($(tcp))
down=$(XT=90 x 'cat /tmp/osx360-nw5.bin; rm -f /tmp/osx360-nw5.bin' 2>/dev/null | md5sum | cut -d' ' -f1)
c=($(stats)); t2=($(tcp))
for k in C3 C4; do
  if [ $k = C3 ]; then p=("${a[@]}"); q=("${b[@]}"); s=("${t0[@]}"); e=("${t1[@]}"); md=$up; fi
  if [ $k = C4 ]; then p=("${b[@]}"); q=("${c[@]}"); s=("${t1[@]}"); e=("${t2[@]}"); md=$down; fi
  di=$(( q[0] - p[0] )); do_=$(( q[3] - p[3] )); dib=$(( q[2] - p[2] )); dob=$(( q[5] - p[5] ))
  log "$k: change Ipkts $di Ibytes $dib Opkts $do_ Obytes $dob; tcp sent $(( e[0] - s[0] )) received $(( e[1] - s[1] )); md5 $md (want $L)"
  if [ $k = C3 ]; then data=$di; ack=$do_; bytes=$dib; else data=$do_; ack=$di; bytes=$dob; fi
  size=$(( bytes / (data > 0 ? data : 1) ))
  inr "$data" $FLOOR 10000 && inr "$ack" 1000 10000 && inr "$size" 1000 1518 && [ "$md" = "$L" ]
  judge $k $? "data frames $data ($FLOOR to 10000), the other way $ack (1000 to 10000), bytes per data frame $size (1000 to 1518), md5 $( [ "$md" = "$L" ] && echo same || echo DIFFERS)"
done

# ---- C5: errors. Ierrs counts the frames the driver dropped, each logged once in system.log.
DROPS=$(thisboot 'Failed to (get|set) the packet')
[ "${c[1]}" -eq "${DROPS:-0}" ] && [ "${c[4]}" -eq 0 ]
judge C5 $? "Ierrs ${c[1]} (the drop lines in system.log: ${DROPS:-?}, expected 0), Oerrs ${c[4]} (0 wanted)"

# ---- C6: the health check (SSH, desktop, no panic or new crash log, 8 MiB round trip, audio).
bash "$HEALTH" --no-gpu-suite "$D/nw5-health.txt" > /dev/null 2>&1
judge C6 $? "$(tail -1 "$D/nw5-health.txt")"
n=$(awk '/^==== /{c=0} / FAIL /{c++} END{print c+0}' "$LOG")
log "SUMMARY nw5-test fails=$n"
