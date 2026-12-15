#!/bin/bash
# stall-beacon.sh (platform, 2026-12-15): the stall beacon on the Xbox and its receiver on this computer.
#
#   stall-beacon.sh [--dry] start OUTDIR    start the receiver here, copy the program (by MD5) and start it on the Xbox
#   stall-beacon.sh [--dry] stop OUTDIR     end the beacon (SIGTERM), check that nothing is left, stop the receiver
#   stall-beacon.sh [--dry] status OUTDIR   a look: the beacon's process on the Xbox, the receiver's state here
#   stall-beacon.sh [--dry] hold | resume   the beacon stops and takes up its probe and its scans (the line goes on)
#   stall-beacon.sh [--dry] pause | cont    SIGSTOP and SIGCONT to the beacon: a test of the receiver's SILENT alarm
#   stall-beacon.sh summary OUTDIR          no Xbox: counts from OUTDIR (lines, lost, late, slowest fsync, alerts)
#
# start, stop, hold, resume, pause and cont are work on the Xbox: they refuse unless $THREAD (default platform) holds the desk.
# status is a look: it refuses while another thread's claim says quiet=yes. --dry prints every Xbox command instead
# of running it and makes no connection at all.
#
# Settings (environment): BIN (the program built on the G5) and BIN_MD5 (its expected MD5; start refuses another),
# PORT (47236), INTERVAL (5), PROBE (on|off), FSYNC (10), FULL (60; 0 = never), KMEM (1|0), LOGFILE (the file whose
# size the line reports; default /var/log/system.log), NOTE_CMD (the receiver's --note-cmd: each alarm once, e.g.
# "bash <desk.sh> note platform"), THREAD, DESK,
# SSH and SCP (for a fake ssh), XHOST (xbox), RDIR (osx360-platform/stallbeacon), RTMP (/tmp).
# (Three things Tiger does differently, each seen on the Xbox on 2026-12-15: "ps -p PID" exits 0 for a process that
# does not exist, so "kill -0" asks; a background list "a && b &" keeps a shell that holds the ssh session open
# until b ends, so the start redirects the whole group; and
# ps is asked for its columns with their header and the second line is read: Tiger's ps prints an empty header
# line for "time=" and then only the first column; seen on the Xbox on 2026-12-15.)
# On the Xbox: ~/osx360-platform/stallbeacon/stallbeacon, /tmp/osx360-platform-stallbeacon.{pid,probe,err}.
# Nothing is installed, nothing starts by itself at a boot, and nothing is written outside those paths.
# This computer's address goes to the Xbox as an argument of the program and into no file here.
set -u; export LC_ALL=C
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
cmd=${1:-}; out=${2:-}
B=$(cd "$(dirname "$0")" && pwd)
find_desk() {   # the first coordination/xbox/desk.sh in a folder above this script's
  local d=$B
  while [ "$d" != / ]; do [ -x "$d/coordination/xbox/desk.sh" ] && { echo "$d/coordination/xbox/desk.sh"; return; }; d=$(dirname "$d"); done
}
DESK=${DESK:-$(find_desk)}; THREAD=${THREAD:-platform}
SSH=${SSH:-ssh}; SCP=${SCP:-scp}; XHOST=${XHOST:-xbox}
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
PORT=${PORT:-47236}; INTERVAL=${INTERVAL:-5}; PROBE=${PROBE:-on}; FSYNC=${FSYNC:-10}; FULL=${FULL:-60}; KMEM=${KMEM:-1}
RDIR=${RDIR:-osx360-platform/stallbeacon}; RTMP=${RTMP:-/tmp}
RPID=$RTMP/osx360-platform-stallbeacon.pid; RPROBE=$RTMP/osx360-platform-stallbeacon.probe; RERR=$RTMP/osx360-platform-stallbeacon.err
BIN=${BIN:-$B/stallbeacon}; BIN_MD5=${BIN_MD5:-}

say() { echo "$(date '+%F %T') $*"; }
x() {   # one command on the Xbox; --dry prints it
  if [ $DRY = 1 ]; then echo "DRY xbox: $*" >&2; return 0; fi
  timeout "${XT:-60}" $SSH $S -n "$XHOST" "$@"
}
need_claim() {
  [ -n "$DESK" ] || { echo "REFUSED: no desk script found (set DESK)"; exit 3; }
  bash "$DESK" check "$THREAD" > /dev/null 2>&1 || { echo "REFUSED: $THREAD does not hold the desk; nothing done"; exit 3; }
}
may_look() {
  [ -n "$DESK" ] || { echo "REFUSED: no desk script found (set DESK)"; exit 3; }
  bash "$DESK" check "$THREAD" > /dev/null 2>&1 && return 0
  bash "$DESK" status 2> /dev/null | grep -q '^ *quiet=yes' && { echo "REFUSED: the holder's claim says quiet=yes; no look"; exit 3; }
  return 0
}
need_out() { [ -n "$out" ] || { echo "usage: $(basename "$0") [--dry] $cmd OUTDIR"; exit 2; }; }
recv_alive() { [ -f "$out/receiver.pid" ] && kill -0 "$(cat "$out/receiver.pid")" 2> /dev/null; }

cnt() { local n; n=$(grep -c -- "$1" "$2" 2> /dev/null); echo "${n:-0}"; }
summary() {
  local f=$out/beacon.log
  [ -f "$f" ] || { echo "no beacon.log in $out"; return 1; }
  awk '
    $3 == "SB1" && $4 ~ /^n=/ {
      n = substr($4, 3) + 0; lines++
      if (have && n > last + 1) lost += n - last - 1
      if (have && n <= last) restarts++
      last = n; have = 1
      for (i = 5; i <= NF; i++) {
        if ($i ~ /^late=/) { v = substr($i, 6) + 0; if (v > maxlate) maxlate = v; if (v >= 1000) late1++ }
        if ($i ~ /^fs=/ && $i != "fs=off") { split(substr($i, 4), a, ":"); if (a[2] + 0 > maxfs) maxfs = a[2] + 0; if (a[4] + 0 > maxfl) maxfl = a[4] + 0; nfs = a[1] }
        if ($i ~ /^ff=/ && $i != "ff=off") { split(substr($i, 4), a, ":"); if (a[2] + 0 > maxff) maxff = a[2] + 0; if (a[4] + 0 > maxfl) maxfl = a[4] + 0; nff = a[1] }
        if ($i ~ /^se=/) se = substr($i, 4) + 0
        if ($i ~ /^us=/) { v = substr($i, 4) + 0; if (v > maxus) maxus = v }
        if ($i ~ /^sm=/) { split(substr($i, 4), a, ":"); if (a[3] != "idle" && a[3] != "hold" && a[4] + 0 > maxst) { maxst = a[4] + 0; stname = a[3] } }
      }
    }
    $3 == "SB1" && $4 == "START" { starts++ }
    $3 == "SB1" && $4 == "END" { ends++ }
    END {
      printf "lines=%d lost=%d starts=%d ends=%d late_max_ms=%d late_1s=%d fsyncs=%d fsync_max_ms=%.1f fullfsyncs=%d fullfsync_max_ms=%.1f in_flight_max_s=%.1f send_errors=%d uwait_max=%d step_max_s=%.1f%s\n",
        lines, lost, starts, ends, maxlate, late1, nfs, maxfs, nff, maxff, maxfl, se, maxus, maxst, (stname != "" ? "(" stname ")" : "")
    }' "$f"
  echo "alerts: $(cnt ' BEGIN ' "$out/alerts.log") begun, $(cnt ' LOST ' "$out/alerts.log") LOST, $(cnt ' DISKERR ' "$out/alerts.log") DISKERR; kernel lines: $(cnt . "$out/kernel.log")"
}

case $cmd in
start)
  need_out
  [ $DRY = 1 ] || need_claim
  [ -f "$BIN" ] || { echo "STOP: no program at $BIN (build it on the G5: see README.md)"; exit 1; }
  md5=$(md5sum < "$BIN" | cut -c1-32)
  [ -z "$BIN_MD5" ] || [ "$md5" = "$BIN_MD5" ] || { echo "STOP: the program is $md5, expected $BIN_MD5"; exit 1; }
  if [ $DRY = 1 ]; then me=ADDRESS
  else
    xa=$($SSH -G -o IgnoreUnknown=UseKeychain "$XHOST" 2> /dev/null | awk '$1 == "hostname" { print $2 }')
    x4=$(getent ahostsv4 "$xa" | awk 'NR == 1 { print $1 }')
    me=${ME:-$(ip -4 route get "${x4:-0.0.0.0}" 2> /dev/null | awk '{ for (i = 1; i < NF; i++) if ($i == "src") print $(i + 1) }' | head -1)}
    [ -n "$me" ] || { echo "STOP: no IPv4 address of this computer toward the Xbox found (set ME)"; exit 1; }
  fi
  # 1. nothing of an earlier run
  r=$(x "p=\$(cat $RPID 2> /dev/null); if [ -n \"\$p\" ] && sudo kill -0 \$p 2> /dev/null; then echo running \$p; else echo none; fi; ls $RPROBE 2> /dev/null")
  if [ $DRY = 0 ]; then
    case $r in running*) echo "STOP: a beacon is already running on the Xbox ($r); stop it first"; exit 1;; esac
    echo "$r" | grep -q "$RPROBE" && say "note: a probe file of an earlier run is on the Xbox (a beacon that ended inside a disk call leaves it)"
  fi
  # 2. the receiver here
  mkdir -p "$out"
  if recv_alive; then say "the receiver is already running (pid $(cat "$out/receiver.pid"))"
  elif [ $DRY = 1 ]; then echo "DRY here: python3 $B/stall-recv.py $out --port $PORT${NOTE_CMD:+ --note-cmd '$NOTE_CMD'}" >&2
  else
    setsid nohup python3 "$B/stall-recv.py" "$out" --port "$PORT" ${NOTE_CMD:+--note-cmd "$NOTE_CMD"} > "$out/receiver.out" 2>&1 < /dev/null &
    sleep 1
    recv_alive || { echo "STOP: the receiver did not start: $(tail -2 "$out/receiver.out")"; exit 1; }
    say "receiver started (pid $(cat "$out/receiver.pid"), UDP port $PORT)"
  fi
  # 3. the program, by MD5
  have=$(x "md5 -q $RDIR/stallbeacon 2> /dev/null")
  if [ $DRY = 1 ] || [ "$have" != "$md5" ]; then
    x "mkdir -p $RDIR" || { echo "STOP: no folder on the Xbox"; exit 1; }
    if [ $DRY = 1 ]; then echo "DRY copy: $BIN -> xbox:$RDIR/stallbeacon" >&2
    else
      $SCP -q -O $S "$BIN" "$XHOST:$RDIR/stallbeacon" || { echo "STOP: the copy failed"; exit 1; }
      have=$(x "chmod 755 $RDIR/stallbeacon && md5 -q $RDIR/stallbeacon")
      [ "$have" = "$md5" ] || { echo "STOP: the program on the Xbox is '$have', not $md5"; exit 1; }
    fi
  fi
  [ $DRY = 1 ] || say "program on the Xbox: $md5"
  # 4. start it: root for the other processes' threads and /dev/kmem; no terminal, no output file but the start's errors
  opt="-d $me -p $PORT -i $INTERVAL -P $RPID"
  [ "$PROBE" = on ] && opt="$opt -f $RPROBE -F $FSYNC -J $FULL"
  [ "$KMEM" = 1 ] && opt="$opt -k"
  [ -n "${LOGFILE:-}" ] && opt="$opt -L $LOGFILE"
  before=$(grep -c ' SB1 START ' "$out/beacon.log" 2> /dev/null); before=${before:-0}
  x "sudo sh -c '(cd / && exec nohup \$0 $opt) > /dev/null 2> $RERR < /dev/null &' \$HOME/$RDIR/stallbeacon" || { echo "STOP: the start command failed"; exit 1; }
  [ $DRY = 1 ] && { echo "DRY: would wait for START and the first line in $out/beacon.log"; exit 0; }
  ok=0
  for i in $(seq 1 $((INTERVAL * 2 + 10))); do
    sleep 1
    now=$(grep -c ' SB1 START ' "$out/beacon.log" 2> /dev/null); now=${now:-0}
    [ "$now" -gt "$before" ] && tail -5 "$out/beacon.log" | grep -q ' SB1 n=' && { ok=1; break; }
  done
  if [ $ok = 1 ]; then
    say "PASS start: $(grep ' SB1 START ' "$out/beacon.log" | tail -1 | cut -d' ' -f4-)"
    say "            $(grep ' SB1 NOTE ' "$out/beacon.log" | tail -1 | cut -d' ' -f4-)"
  else
    say "FAIL start: no line arrived in $((INTERVAL * 2 + 10)) s; the program's words: $(x "cat $RERR 2> /dev/null | head -3; p=\$(cat $RPID 2> /dev/null); [ -n \"\$p\" ] && sudo kill -0 \$p 2> /dev/null && echo \"(it runs, pid \$p: the lines do not reach this computer)\"")"
    exit 1
  fi
  ;;
stop)
  need_out
  [ $DRY = 1 ] || need_claim
  r=$(XT=30 x "p=\$(cat $RPID 2> /dev/null); if [ -z \"\$p\" ] || ! sudo kill -0 \$p 2> /dev/null; then echo not-running; else
      ps -p \$p -o time,rss,vsz | awk 'NR == 2 { print \"cpu\", \$1, \"rss_kb\", \$2, \"vsz_kb\", \$3 }'
      sudo kill -TERM \$p; i=0; while sudo kill -0 \$p 2> /dev/null && [ \$i -lt 10 ]; do sleep 1; i=\$((i + 1)); done
      if sudo kill -0 \$p 2> /dev/null; then echo still-running; else echo ended after \${i}s; fi; fi
      echo left: \$(ls $RPID $RPROBE 2> /dev/null | wc -l); sudo rm -f $RERR")
  [ $DRY = 1 ] || say "beacon: $(echo "$r" | tr '\n' ';')"
  if [ $DRY = 1 ]; then echo "DRY here: wait for END, then end the receiver of $out" >&2; exit 0; fi
  for i in 1 2 3 4 5 6; do tail -3 "$out/beacon.log" 2> /dev/null | grep -q ' SB1 END ' && break; sleep 0.5; done
  if recv_alive; then kill -TERM "$(cat "$out/receiver.pid")"; sleep 1; fi
  recv_alive && say "the receiver is still running" || say "receiver stopped"
  summary
  echo "$r" | grep -q '^ended' && echo "$r" | grep -q '^left: *0$' && tail -3 "$out/beacon.log" | grep -q ' SB1 END ' \
    && say "PASS stop: ended on SIGTERM, END line received, no pid or probe file left" || { say "FAIL stop: see the lines above"; exit 1; }
  ;;
status)
  need_out
  [ $DRY = 1 ] || may_look
  r=$(XT=30 x "p=\$(cat $RPID 2> /dev/null); if [ -z \"\$p\" ] || ! sudo kill -0 \$p 2> /dev/null; then echo 'beacon: not running'; else
      echo \"beacon: pid \$p \$(ps -p \$p -o time,rss,vsz,state | awk 'NR == 2 { print \"cpu\", \$1, \"rss_kb\", \$2, \"vsz_kb\", \$3, \"state\", \$4 }') \$(top -l 1 | awk -v p=\$p '\$1 == p { print \"threads\", \$5, \"ports\", \$6 }') probe_file \$([ -e $RPROBE ] && echo yes || echo no)\"; fi")
  [ $DRY = 1 ] || { say "$r"; recv_alive && say "receiver: running (pid $(cat "$out/receiver.pid"))" || say "receiver: not running"; [ -f "$out/status.txt" ] && cat "$out/status.txt"; summary; }
  ;;
hold|resume|pause|cont)
  [ $DRY = 1 ] || need_claim
  case $cmd in hold) sig=USR1;; resume) sig=USR2;; pause) sig=STOP;; cont) sig=CONT;; esac
  r=$(x "p=\$(cat $RPID 2> /dev/null); if [ -n \"\$p\" ] && sudo kill -$sig \$p; then echo ok; else echo not-running; fi")
  [ $DRY = 1 ] || say "$cmd: $r"
  ;;
summary)
  need_out; summary
  ;;
*)
  sed -n '2,27p' "$0" | sed 's/^# \{0,1\}//'; exit 2
  ;;
esac
