#!/bin/bash
# NW-3 test: the receive filter (multicast for Bonjour, promiscuous mode for tcpdump).
#
# Runs on the Linux host with the desk claimed. MODE=test (default) checks the criteria of
# docs/network-log.md (NW-3) on the test profile nw3r (rfsh1's drivers with XenonEthernet 0.0.6d8: NW-3 on NW-1's
# fixed receive code; keys XenonEthernetMulticast, XenonEthernetPromiscuous and
# XenonEthernetRxRestart on; WANT_VER for another version). MODE=before runs the same steps
# on any other driver and only records the numbers (what the console does without NW-3).
#
# Usage: [MODE=before] nw3-test.sh [pre|mcast|promisc|after|all]     (default all)
# Needs: the G5 (alias g5, Leopard's dns-sd) as the other Mac; avahi-browse on this host.
# Changes on the Xbox, all undone at the end of the part: a tcpdump in the background. For
# promisc the Xbox also sends, through BPF, ARP replies "ADDR is at 02:00:00:4e:33:01" for an
# unused address to this host (nw3-arp.pl, copied to ~/osx360-network/nw3/): this host's
# neighbour entry and the switch then send frames for that MAC to the Xbox's port.
# promisc also sends 20 UDP datagrams to a multicast group the Xbox has not joined.
# Log: $XBOX_TEST_OUT/nw3-test.log (default ~/xbox-test-logs).
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
LOG=$D/nw3-test.log
MODE=${MODE:-test}
PART=${1:-all}
G5_IP=192.168.178.71
FAKE_MAC=02:00:00:4e:33:01
WANT=${WANT_VER:-0.0.6d8}
CHECK="python3 -I $(dirname "$0")/nw3-check.py"
echo "==== $(date '+%F %T') nw3-test $PART mode=$MODE" >> "$LOG"

# A criterion: "ok" or FAIL in test mode; in before mode only the numbers.
judge() {   # judge NAME CONDITION-EXIT-STATUS TEXT
  if [ "$MODE" = before ]; then log "$1 (before) $3"
  elif [ "$2" -eq 0 ]; then log "$1 ok $3"
  else fail "$1 $3"; fi
}
reg() { x 'ioreg -c XenonEthernet -w0' | sed -n 's/.*"XenonEth\(Multicast[A-Za-z]*\|Promiscuous\)" = \(.*\)/\1=\2/p' | tr '\n' ' '; }
mcastlist() { x 'netstat -ian' | awk '/^en3 /{on=1; next} /^[a-z]/{on=0} on && NF==1 {print $1}'; }

# Starts tcpdump on the Xbox in the background: tcpstart NAME TCPDUMP-ARGUMENTS...
tcpstart() {
  local name=$1; shift
  x "sudo rm -f /tmp/nw3-$name.txt /tmp/nw3-$name.err /tmp/nw3-$name.pid;
     sudo sh -c 'echo \$\$ > /tmp/nw3-$name.pid; exec tcpdump -n -tt -l -i en3 $*' \
       > /tmp/nw3-$name.txt 2> /tmp/nw3-$name.err < /dev/null &
     sleep 2; cat /tmp/nw3-$name.err" | sed "s/^/  tcpdump $name: /" >&2
}
# Stops it and prints what it captured.
tcpstop() {
  x "sudo kill -INT \$(cat /tmp/nw3-$1.pid) 2>/dev/null; sleep 1; cat /tmp/nw3-$1.err >&2; cat /tmp/nw3-$1.txt;
     sudo rm -f /tmp/nw3-$1.txt /tmp/nw3-$1.err /tmp/nw3-$1.pid"
}

part_pre() {
  local ver lines r list n
  ver=$(x 'kextstat' | sed -n 's/.*XenonEthernet (\(.*\)).*/\1/p')
  lines=$(x "grep -c 'XenonEthernet.*\\(Multicast filter is on\\|Promiscuous mode is possible\\)' /var/log/system.log")
  r=$(reg); list=$(mcastlist); n=$(echo "$list" | grep -c .)
  log "pre: XenonEthernet $ver; key lines in system.log: $lines; registry: $r"
  log "pre: en3 multicast addresses ($n): $(echo $list)"
  [ "$ver" = "$WANT" ] && [ "$lines" -ge 2 ]; judge Q1a $? "driver $ver (want $WANT), key lines $lines"
  local out st
  out=$(echo "$list" | $CHECK hash "$r" 2>&1); st=$?; echo "$out" | tee -a "$LOG" | sed 's/^/  /' >&2
  judge Q1b $st "hash table and address count against netstat -ian"
  echo "$list" | grep -q '^1:0:5e:0:0:fb$'; judge Q1c $? "en3 joined 01:00:5e:00:00:fb (mDNS)"
}

part_mcast() {
  local name host cap g5b g5l g5q pcb pcq inst
  name=$(x 'scutil --get ComputerName'); host=$(x 'scutil --get LocalHostName')
  log "mcast: the Xbox is \"$name\" ($host.local, $XBOX_IP)"
  tcpstart mdns -p udp port 5353
  # The other Mac browses and resolves; this host browses (avahi sends its own queries).
  g5b=$(timeout 30 ssh $S g5 "perl -e 'alarm 8; exec @ARGV' dns-sd -B _ssh._tcp local." 2>&1)
  inst=$(echo "$g5b" | awk -v n="$name" '/ Add /{ s=$0; sub(/.*_ssh\._tcp\. +/, "", s); if (s == n) print s }' | head -1)
  g5l=$(timeout 30 ssh $S g5 "perl -e 'alarm 5; exec @ARGV' dns-sd -L \"$name\" _ssh._tcp local." 2>&1 | grep -i 'can be reached')
  pcb=$(timeout 15 avahi-browse -p -r -t _ssh._tcp 2>&1 | grep '^=' | grep -F ";$XBOX_IP;" | head -2)
  # The host's own address record, which mDNSResponder always has (cached copies expire 120 s
  # after the boot's announcements, so an answer needs the Xbox to hear the query).
  g5q=$(timeout 30 ssh $S g5 "perl -e 'alarm 4; exec @ARGV' dns-sd -Q $host.local. 1 1" 2>&1 | grep -F " $XBOX_IP" | head -1)
  pcq=$(timeout 10 avahi-resolve-host-name -4 "$host.local" 2>&1 | grep -F "$XBOX_IP")
  sleep 2
  cap=$(tcpstop mdns)
  log "mcast: G5 dns-sd -B: $(echo "$g5b" | grep -c ' Add ') services, the Xbox's: ${inst:-none}"
  log "mcast: G5 dns-sd -L: ${g5l:-nothing}"
  log "mcast: G5 dns-sd -Q $host.local A: ${g5q:-nothing}"
  log "mcast: PC avahi-browse: ${pcb:-nothing}"
  log "mcast: PC avahi-resolve: ${pcq:-nothing}"
  echo "$cap" > "$D/nw3-mdns-$MODE.txt"
  local out heard
  out=$(echo "$cap" | $CHECK mdns "$XBOX_IP" "$G5_IP" 192.168.178.24 2>&1); heard=$?
  echo "$out" | tee -a "$LOG" | sed 's/^/  /' >&2
  judge Q2 $heard "mDNS frames of the G5 and of this host heard with tcpdump -p (capture in $D/nw3-mdns-$MODE.txt)"
  [ -n "$g5q" ] && [ -n "$pcq" ]; judge Q3a $? "$host.local resolved by the G5 and by this host"
  [ -n "$inst" ] && [ -n "$g5l" ] && [ -n "$pcb" ]; judge Q3b $? "the Xbox's SSH service listed and resolved by the G5 and listed by this host"
  echo "$out" | grep -q '^mdns: answer ok'; judge Q3c $? "the Xbox answered a query of another host within 1 s"
}

# The Xbox tells this host, through BPF, that address $1 is at $FAKE_MAC. Prints this
# host's neighbour entry for $1 afterwards.
fake_arp() {
  x "sudo perl osx360-network/nw3/nw3-arp.pl en3 $FAKE_MAC $1 $PCMAC $PCIP" >&2
  sleep 0.5
  ip neigh show "$1"
}
# 20 UDP datagrams from this host to multicast group $1, port 5004, 0.2 s apart.
mcast20() {
  python3 -I -c '
import socket, sys, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 1)
s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton(sys.argv[2]))
for i in range(20):
    s.sendto(b"nw3 %d" % i, (sys.argv[1], 5004))
    time.sleep(0.2)' "$1" "$PCIP"
}

part_promisc() {
  local a="" c n r grp gmac gbit filter round cap pr after nm nu
  local -A m u
  # Way 1: a multicast group the Xbox has not joined, whose hash bit is not set.
  r=$(reg)
  read -r grp gmac gbit <<< "$($CHECK group "$r")"
  [ -n "$gbit" ] || { fail "Q4 no multicast group with a free hash bit (registry: $r)"; return; }
  log "promisc: way 1: group $grp ($gmac, hash bit $gbit, not set in the driver's table)"
  # Way 2: unicast to a MAC nobody has, for an unused address of this network.
  for c in 250 249 248 247; do
    if ! ping -c 2 -W 1 192.168.178.$c >/dev/null 2>&1 && ! ip neigh show 192.168.178.$c | grep -q lladdr; then
      a=192.168.178.$c; break
    fi
  done
  [ -n "$a" ] || { fail "Q4 no free address found among .247 to .250"; return; }
  PCDEV=$(ip route get "$XBOX_IP" | sed -n 's/.* dev \([^ ]*\).*/\1/p')
  PCIP=$(ip route get "$XBOX_IP" | sed -n 's/.* src \([^ ]*\).*/\1/p')
  PCMAC=$(cat /sys/class/net/"$PCDEV"/address)
  log "promisc: way 2: $a is unused; the Xbox says it is at $FAKE_MAC (to $PCIP, $PCMAC on $PCDEV)"
  x "mkdir -p osx360-network/nw3; cat > osx360-network/nw3/nw3-arp.pl" < "$(dirname "$0")/nw3-arp.pl"
  filter="ether dst $gmac or ether dst $FAKE_MAC"
  # Round p: tcpdump -p, the controller's filter must drop both. Round pr: tcpdump without
  # -p asks for promiscuous mode, both must arrive.
  for round in p pr; do
    n=$(fake_arp "$a"); log "promisc: round $round: this host's neighbour entry: ${n:-none}"
    [ $round = p ] && { echo "$n" | grep -qi "lladdr $FAKE_MAC"; judge Q4a $? "the BPF reply set this host's entry to $FAKE_MAC"; }
    if [ $round = p ]; then tcpstart $round -p "$filter"; else tcpstart $round "$filter"; pr=$(reg); fi
    mcast20 "$grp" &
    ping -c 20 -i 0.2 -W 1 "$a" >/dev/null 2>&1
    wait; sleep 2
    cap=$(tcpstop $round)
    m[$round]=$(echo "$cap" | grep -c "> $grp\.5004: UDP")
    u[$round]=$(echo "$cap" | grep -c 'ICMP echo request')
  done
  after=$(reg)
  log "promisc: with -p: multicast ${m[p]} of 20, unicast ${u[p]} of 20; without -p: multicast ${m[pr]} of 20, unicast ${u[pr]} of 20"
  log "promisc: registry during round pr: $pr; after: $after"
  [ "${m[p]}" -eq 0 ] && [ "${u[p]}" -eq 0 ]; judge Q4b $? "with -p: multicast ${m[p]}, unicast ${u[p]} of 20 (0 and 0 wanted)"
  # A switch that drops multicast for groups nobody joined delivers 0 in both rounds: way 1
  # then says nothing, and way 2 decides alone.
  [ "${u[pr]}" -ge 19 ] && { [ "${m[pr]}" -ge 19 ] || [ "${m[pr]}" -eq 0 ]; }
  judge Q4c $? "without -p: unicast ${u[pr]} of 20 (19 wanted), multicast ${m[pr]} of 20 (19 wanted, or 0 if the network does not deliver it)"
  # Only meaningful when the driver was in promiscuous mode (not on a driver without NW-3).
  [ "${m[pr]}" -eq 0 ] && [ "${u[pr]}" -ge 19 ] && echo "$pr" | grep -q 'Promiscuous=Yes' \
    && log "promisc: way 1 delivered nothing without -p while unicast arrived: the network drops multicast for groups nobody joined; way 2 decides"
  echo "$pr" | grep -q 'Promiscuous=Yes' && echo "$after" | grep -q 'Promiscuous=No'
  judge Q4d $? "XenonEthPromiscuous Yes during round pr, No after"
  x "arp -an | grep -c '($a)'" | grep -qx 0; judge Q4e $? "the Xbox keeps no ARP entry for $a"
}

part_after() {
  local r list panic
  r=$(reg); list=$(mcastlist)
  panic=$(x 'ls /Library/Logs/panic.log 2>/dev/null | wc -l' | tr -d ' ')
  log "after: registry: $r; panic.log files: $panic"
  local out h
  out=$(echo "$list" | $CHECK hash "$r" 2>&1); h=$?; echo "$out" >> "$LOG"
  [ "$h" -eq 0 ] && [ "$panic" -eq 0 ] && x true; judge Q5 $? "hash still right, no panic.log, SSH works"
}

case $PART in
  pre) part_pre ;; mcast) part_mcast ;; promisc) part_promisc ;; after) part_after ;;
  all) part_pre; part_mcast; part_promisc; part_after ;;
  *) echo "unknown part $PART" >&2; exit 2 ;;
esac
n=$(awk '/^==== /{c=0} / FAIL /{c++} END{print c+0}' "$LOG")
log "SUMMARY nw3-test $PART mode=$MODE fails=$n"
[ "$MODE" = before ] || [ "$n" -eq 0 ]
