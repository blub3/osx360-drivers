#!/bin/bash
# NW-2 sitting test: interface statistics, cable pulls, ifconfig down/up, on the profile nw2t.
#
# Runs on the Linux host after the Xbox booted nw2t (NW2T.ELF + XN2T.MKE: the gdvfix drivers
# with only XenonEthernet 0.0.6d3, keys XenonEthernetLinkWatch and XenonEthernetStopOnDisable
# on), with the desk claimed, the stick's default already back on gdvfix and the owner at the
# console.
#
# Usage: nw2-test.sh [part]      part: all (default), pre, stats, cable, downup, idle
#   cable:  the owner pulls the Xbox's Ethernet cable, keeps it out about 5 s, plugs it back
#           and waits about 25 s; $NW2_CYCLES times (default 20). The script follows by ping
#           (nw2-cable.py); it cannot tell the owner anything while the cable is out.
#   downup: ifconfig en3 down, 5 s, up, run on the Xbox by a script left there (SSH drops with
#           the interface); $NW2_DOWNUPS times (default 5). If disable()/enable() fail, the
#           network stays down: the owner brings it back at the console (see the log's
#           recovery) or restarts into gdvfix.
# Log: $XBOX_TEST_OUT/nw2-test.log (default ~/xbox-test-logs), appended. Pass criteria:
# docs/network-log.md, "The test for the sitting (profile nw2t)".
. "$(dirname "$0")/../../tools/host/xbox-common.sh"
LOG=$D/nw2-test.log
PART=${1:-all}
CYCLES=${NW2_CYCLES:-20}
DOWNUPS=${NW2_DOWNUPS:-5}
XDIR='~/osx360-network/nw2'
echo "==== $(date '+%F %T') nw2-test.sh $PART" >> "$LOG"

# Event counts as "Name=value ..." (registry properties XenonEth<Name> of the driver).
events() {
  x 'ioreg -c XenonEthernet -w0' | sed -n 's/.*"XenonEth\([A-Z][A-Za-z]*\)" = \([0-9][0-9]*\).*/\1=\2/p' | sort | tr '\n' ' '
}
ev() { echo "$1" | tr ' ' '\n' | sed -n "s/^$2=//p"; }
evd() { echo $(( $(ev "$2" "$3") - $(ev "$1" "$3") )); }
clusters() { x 'netstat -m' | sed -n 's#^\([0-9]*\)/[0-9]* mbuf clusters in use#\1#p'; }
# en3's counts from netstat -in: "Ipkts Ierrs Opkts Oerrs Coll".
netcounts() { x 'netstat -in -I en3' | awk '$1 == "en3" && $3 ~ /Link/ { print $5, $6, $7, $8, $9; exit }'; }
nc_field() { echo "$1" | awk -v f="$2" '{ print $f }'; }
# IOLinkStatus and IOLinkSpeed of the controller, as "status=N speed=N".
linkprops() {
  x 'ioreg -c XenonEthernet -w0' | sed -n 's/.*"IOLinkStatus" = \([0-9]*\).*/status=\1/p; s/.*"IOLinkSpeed" = \([0-9]*\).*/speed=\1/p' | tr '\n' ' '
}
# A line on the Xbox before each risky step: a panic leaves no other record.
state() { x "mkdir -p $XDIR; echo \"\$(date '+%F %T') nw2-test: $*\" >> $XDIR/test-state.log" 2>/dev/null; log "state: $*"; }
alive() { ping -c 1 -W 1 "$XBOX_IP" >/dev/null 2>&1; }
# The driver's system.log lines since this boot's "Link watch is on".
bootlines() {
  x "grep 'XenonEthernet: ' /var/log/system.log | awk '/Link watch is on/ { b = \"\" } { b = b \$0 \"\\n\" } END { printf \"%s\", b }'"
}

pre() {
  local ver keys lines
  ver=$(x 'kextstat' | sed -n 's/.*osx360\.XenonEthernet (\([^)]*\)).*/\1/p')
  keys=$(x 'ioreg -c XenonEthernet -w0' | grep -c -e '"XenonEthernetLinkWatch" = Yes' -e '"XenonEthernetStopOnDisable" = Yes')
  E0=$(events)
  log "Xbox $XBOX_IP; XenonEthernet $ver; keys on: $keys of 2; uptime: $(x uptime); events: $E0"
  if [ "$ver" != "0.0.6d3" ] || [ "${keys:-0}" -ne 2 ] || [ -z "$(ev "$E0" Enable)" ]; then
    log "ABORT: not the nw2t test driver (want 0.0.6d3, both keys Yes, XenonEthEnable in the registry)"
    exit 1
  fi
  lines=$(bootlines)
  echo "$lines" | tee -a "$LOG" >&2
  echo "$lines" | grep -q 'Stop on disable is on' || fail "Q1 no 'Stop on disable is on' line in this boot"
  echo "$lines" | grep -q 'Enabled (1)' || fail "Q1 no 'Enabled (1)' line in this boot"
  echo "$lines" | grep -q 'Link up (1): ' || fail "Q1 no 'Link up (1)' line in this boot"
  log "Q1: link $(linkprops); en3 counts (Ipkts Ierrs Opkts Oerrs Coll): $(netcounts); desktop: $(desktop); panic.log: $(panicked && echo present || echo none)"
  [ "$(linkprops | sed -n 's/.*status=\([0-9]*\).*/\1/p')" = 3 ] || fail "Q1 IOLinkStatus is not 3 (valid and active)"
}

stats() {
  local a b ec
  a=$(netcounts)
  ec=$(ethcheck)
  b=$(netcounts)
  log "Q2: en3 counts before: $a; after a 10 MiB round trip over SSH ($ec): $b"
  [ "$ec" = ok ] || fail "Q2 10 MiB check: $ec"
  [ "$(nc_field "$a" 1)" -gt 0 ] 2>/dev/null || fail "Q2 Ipkts was 0 before the transfer"
  [ $(( $(nc_field "$b" 1) - $(nc_field "$a" 1) )) -ge 7000 ] || fail "Q2 Ipkts rose by less than 7000"
  [ $(( $(nc_field "$b" 3) - $(nc_field "$a" 3) )) -ge 7000 ] || fail "Q2 Opkts rose by less than 7000"
  [ "$(nc_field "$b" 2)" = "$(nc_field "$a" 2)" ] || fail "Q2 Ierrs rose (no drop was expected)"
  [ "$(nc_field "$b" 4)" = "$(nc_field "$a" 4)" ] || fail "Q2 Oerrs rose (no drop was expected)"
}

cable() {
  local a b rc dn up
  a=$(events)
  state "cable: $CYCLES cycles start; events $a"
  log "cable: the owner pulls the cable, about 5 s out, plugs it back, about 25 s in; $CYCLES times"
  python3 -I "$(dirname "$0")/nw2-cable.py" "$XBOX_IP" "$CYCLES" $((CYCLES * 60 + 120)) ssh $S xbox 2>&1 | tee -a "$LOG" >&2
  rc=${PIPESTATUS[0]}
  if ! XT=30 x true 2>/dev/null; then
    fail "Q3 no SSH after the cable cycles; the owner checks the cable, then restarts into gdvfix if it stays out"
    return
  fi
  b=$(events)
  state "cable done; events $b"
  dn=$(evd "$a" "$b" LinkDown); up=$(evd "$a" "$b" LinkUp)
  log "Q3: LinkDown +$dn LinkUp +$up LinkIrq +$(evd "$a" "$b" LinkIrq) LinkWatchFound +$(evd "$a" "$b" LinkWatchFound) TxKick +$(evd "$a" "$b" TxKick); link $(linkprops); 10 MiB check: $(ethcheck)"
  [ "$rc" = 0 ] || fail "Q3 nw2-cable.py reports failures (CYCLE lines above)"
  [ "$dn" -ge "$CYCLES" ] && [ "$up" = "$dn" ] || fail "Q3 LinkDown +$dn and LinkUp +$up: want equal and at least $CYCLES"
}

downup() {
  local i a b c0 c1 t0 lost back sshok
  x "mkdir -p $XDIR; cat > $XDIR/downup.sh" <<'EOF'
#!/bin/sh
# Run as root, detached from SSH: after 2 s (so the SSH command that started it can end),
# en3 down for 5 s, then up; each step logged first to $1.
sleep 2
echo "$(date '+%F %T') downup: en3 down" >> "$1"
ifconfig en3 down
sleep 5
echo "$(date '+%F %T') downup: en3 up" >> "$1"
ifconfig en3 up
sleep 5
echo "$(date '+%F %T') downup: after: $(ifconfig en3 | grep 'inet ' | head -1)" >> "$1"
EOF
  c0=$(clusters)
  log "Q4: mbuf clusters in use at the start: $c0; en3: $(x 'ifconfig en3 | grep "inet "')"
  for i in $(seq 1 "$DOWNUPS"); do
    a=$(events)
    state "down/up $i of $DOWNUPS starts; events $a"
    x "sudo nohup sh $XDIR/downup.sh \$HOME/osx360-network/nw2/test-state.log > /dev/null 2>&1 < /dev/null &" >/dev/null 2>&1
    t0=$(now)
    lost=""; for s in $(seq 1 40); do if ! alive; then lost=$(secs $t0 $(now)); break; fi; sleep 0.25; done
    back=""; for s in $(seq 1 130); do if alive; then back=$(secs $t0 $(now)); break; fi; sleep 0.5; done
    sshok=""; for s in $(seq 1 12); do if XT=10 x true 2>/dev/null; then sshok=$(secs $t0 $(now)); break; fi; sleep 5; done
    if [ -z "$back" ] || [ -z "$sshok" ]; then
      fail "Q4 down/up $i: network not back (ping ${back:-never}, SSH ${sshok:-never} s after the command); recovery at the console: Terminal, 'sudo ifconfig en3 up', else restart into gdvfix"
      return
    fi
    b=$(events)
    log "Q4 down/up $i: no ping from ${lost:-never} s, ping back at $back s, SSH at $sshok s after the command (down about 2 s, up about 7 s after it); Stop +$(evd "$a" "$b" Stop) Enable +$(evd "$a" "$b" Enable) LinkUp +$(evd "$a" "$b" LinkUp); link $(linkprops)"
    [ -n "$lost" ] || fail "Q4 down/up $i: the ping never stopped (was the interface taken down?)"
    awk -v b="$back" 'BEGIN { exit !(b <= 37) }' || fail "Q4 down/up $i: ping back $back s after the command (more than 7 + 30)"
    awk -v s="$sshok" 'BEGIN { exit !(s <= 67) }' || fail "Q4 down/up $i: SSH back $sshok s after the command (more than 7 + 60)"
    [ "$(evd "$a" "$b" Stop)" = 1 ] && [ "$(evd "$a" "$b" Enable)" = 1 ] || fail "Q4 down/up $i: Stop and Enable should rise by 1 each"
    state "down/up $i done; events $b"
  done
  c1=$(clusters)
  log "Q4: mbuf clusters in use after $DOWNUPS down/ups: $c1 (start $c0; without the freeing about $((DOWNUPS * 256)) more); 10 MiB check: $(ethcheck)"
  [ "$c1" -le $((c0 + 32)) ] || fail "Q4 mbuf clusters $c1, more than start $c0 + 32"
  x "grep 'XenonEthernet: Disabled (' /var/log/system.log | tail -$DOWNUPS; tail -$((DOWNUPS * 4)) $XDIR/test-state.log" | tee -a "$LOG" >&2
}

idle() {
  local c0 c1 d
  c0=$(clusters); sleep 60; c1=$(clusters)
  log "Q5: mbuf clusters in use $c0, after 60 s idle $c1; en3 counts: $(netcounts); events: $(events)"
  [ "$c1" -le $((c0 + 32)) ] || fail "Q5 mbuf clusters grew by more than 32 while idle"
  panicked && fail "Q5 panic.log present"
  d=$(desktop); log "Q5 desktop: $d"
  [ "$d" = "ws=1 finder=1 dock=1" ] || fail "Q5 desktop: $d"
  bootlines | tail -12 | tee -a "$LOG" >&2
}

case "$PART" in
  pre) pre ;;
  stats) stats ;;
  cable) cable ;;
  downup) downup ;;
  idle) idle ;;
  all) pre; stats; cable; downup; idle ;;
  *) echo "usage: $0 [all|pre|stats|cable|downup|idle]" >&2; exit 2 ;;
esac
log "SUMMARY $PART failures=$(awk '/^==== / { n = 0 } / FAIL / { n++ } END { print n + 0 }' "$LOG")"
