#!/bin/bash
# smp6r-run.sh OUTDIR [BASE_S] [MINUTES] [ssoff]: the PC side of platform's six-processor diagnostic trial
# on a fresh rfsen boot (docs/platform-log.md, 2026-12-07 "six processors on rfsen: the diagnostic
# trial"). Run it only with the desk claimed and the owner's own words for this trial.
#   1. snapshot S0; ping every 0.2 s and a 2 s heartbeat over one SSH session, both timestamped
#   2. starts smp6r-rec.pl (root, 1 s record, fsynced) and smp6r-load.sh (loops every minute)
#   3. BASE_S seconds (default 120) on one processor, then processors 1 to 5, 2 s apart
#   4. MINUTES (default 60) with six; then snapshot S1, fetches the records, runs smp6r-check.py
# 2026-12-09 (two, then three processors; docs/platform-log.md "two, then three processors"):
#   CPUS="2"      the logical processors to start, in order (default "1 2 3 4 5"; under rfsen's
#                 thread mask 0x3F logical n is PIR n)
#   START_AV=2    hw.availcpu expected when the recorder starts (default 1): a second run on the
#                 same boot, with processors already up
#   STOP_AFTER=1  at the end (time up, not at a hang) stop the processors started by this and
#                 earlier runs, in the order given by STOP_LIST (default: CPUS reversed)
#   S0 also saves kextstat's non-Apple lines.
#   Every snapshot also has the hang watch's counters (ioreg -c XenonPE: ioreg -l stops at IODTNVRAM here; for R1 on hw16, P4).
#   The start check waits up to 15 s more for the recorder's first line (R1's first start, 21:05:55 on 12-09, failed a 3 s race).
#   RESUME=1      watch a run whose recorder and loops already run on the Xbox (the PC side was lost: the
#                 PC restarted at about 22:21 on 12-09 during R1): start nothing there, read rec.txt's last
#                 line instead of the start check; use with CPUS=none, BASE_S 0, START_AV = the running count
#   LOAD=fork-storm.sh  the load script on the Xbox in place of smp6r-load.sh (2026-12-10, the fork-storm
#                 trials); the load's lines are streamed too, into OUTDIR/load-live.txt
#   END_AT=EPOCH  the PC's time (date +%s) at which the main watch ends, instead of MINUTES after the start
# 2026-12-10 (R3, a run until 16:00; r3-start.sh): touch OUTDIR/.endnow ends the main watch early, as if
#   the time were up (records, check, STOP_AFTER's stops); during the base it is not read
# 2026-12-09 08:3x (the lead's suggestions after 08:02; the log's addendum of 08:3x):
#   CPUS=none     start no processor: a continuation on the same boot (an empty CPUS still means the default)
#   KW=1          also the KW stream: kwread.pl (root, on the Xbox in the run folder) prints Tiger's
#                 TLB-invalidate lock word every 0.5 s over its own SSH session, into OUTDIR/kw.log
#   The live copy of the recorder's lines and the KW stream restart by themselves after a lost session
#   (a long run outlives a network blip); a restart is written into run.log.
# 2026-12-27 (l3v's night, queue row 226; l3v/l3v-soak.sh): HANG_S=300 the heartbeat's silence that counts as a
#   hang (default 30, as before): the row calls a gap of 300 s a hang and judges gaps above 60 s itself
# Exit 0: the time ran out (read the check). 3: no heartbeat for HANG_S s (a hang: ask the owner for a
# photo, whether the pointer moves, then power off). 2: a start step failed (nothing more started).
export LC_ALL=C; set -u
out=${1:?usage: smp6r-run.sh OUTDIR [BASE_S] [MINUTES] [ssoff]}; base=${2:-120}; min=${3:-60}; ssmode=${4:-}
cpus=${CPUS:-1 2 3 4 5}; [ "$cpus" = none ] && cpus=; av0=${START_AV:-1}; stopafter=${STOP_AFTER:-0}; kwon=${KW:-0}
resume=${RESUME:-0}; endat=${END_AT:-}; loadscr=${LOAD:-smp6r-load.sh}; hang=${HANG_S:-30}
stoplist=${STOP_LIST:-$(echo $cpus | tr ' ' '\n' | sort -rn | tr '\n' ' ')}
nwant=$(( av0 + $(echo $cpus | wc -w) ))
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$out"; L=$out/run.log
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=5 -o ServerAliveInterval=2 -o ServerAliveCountMax=3"
R='~/osx360-platform/smp6r'
say() { echo "$(date '+%F %T') $*" >> "$L"; }
x() { timeout "${T:-30}" ssh $S xbox "$@"; }
snap() {
  T=40 x 'echo "boot $(sysctl -n kern.boottime | sed "s/.*} //") cpus $(sysctl -n hw.ncpu)/$(sysctl -n hw.availcpu) $(uptime | sed "s/.*load/load/")"
     ls /Library/Logs/panic.log 2>&1
     echo "crash logs $(ls /Library/Logs/CrashReporter ~/Library/Logs/CrashReporter 2>/dev/null | grep -c crash.log), bytes $(cat /Library/Logs/CrashReporter/*.crash.log ~/Library/Logs/CrashReporter/*.crash.log 2>/dev/null | wc -c | tr -d " ")"
     echo "pids: $(ps -axco pid,command | egrep " (WindowServer|loginwindow|Dock|Finder|SystemUIServer|ScreenSaverEngine)$" | sed "s/^ *//" | tr " \n" "= ")"
     echo "kexts: $(kextstat | grep -v com.apple | tail -n +2 | tr -s " " | cut -d" " -f7,8 | tr "\n" " ")"
     echo "hangwatch: $(ioreg -c XenonPE -w0 | grep XenonHangWatch | sed "s/^[ |]*//" | tr -d "\042" | sed "s/^XenonHangWatch//; s/ = /=/" | tr "\n" " ")"' 2>&1 \
    | while IFS= read -r l; do say "[$1] $l"; done
}
ip=$(ssh -G -o IgnoreUnknown=UseKeychain xbox | awk '$1=="hostname"{print $2}')
HB=$out/hb.log; PG=$out/ping.log; : > "$HB"
hb() { ssh $S xbox 'while :; do echo "HB $(date +%T) av=$(sysctl -n hw.availcpu)"; sleep 2; done' 2>&1 \
       | while IFS= read -r l; do echo "$(date +%s) $(date +%T) $l"; done >> "$HB"; }
stopall() { touch "$out/.stop"; pkill -P $hp 2>/dev/null; pkill -P ${lp:-0} 2>/dev/null; pkill -P ${kp:-0} 2>/dev/null
            pkill -P ${lp2:-0} 2>/dev/null; kill $hp $pp ${lp:-} ${kp:-} ${lp2:-} 2>/dev/null; sleep 1; }
# the recorder's lines as they are written, over the network, so the last second does not depend
# on the disk (the 21:02 hang of 2026-12-07: the SSD's last line was 6 s before the last heartbeat)
live() { local i=0; while [ ! -f "$out/.stop" ]; do
  [ $i -gt 0 ] && say "live copy: session $i ended; restarting it (the last 3 lines again)"
  ssh $S xbox "tail -n $([ $i -gt 0 ] && echo 3 || echo 0) -f $R/rec.txt" 2>&1 | while IFS= read -r l; do echo "$(date +%s) $l"; done >> "$out/rec-live.txt"
  i=$((i + 1)); sleep 3; done; }
# 2026-12-10: the load's lines too (fork-storm.sh names its bursts), into OUTDIR/load-live.txt
live2() { local i=0; while [ ! -f "$out/.stop" ]; do
  ssh $S xbox "tail -n $([ $i -gt 0 ] && echo 3 || echo 0) -f $R/load.txt" 2>&1 | while IFS= read -r l; do echo "$(date +%s) $l"; done >> "$out/load-live.txt"
  i=$((i + 1)); sleep 3; done; }
# the KW stream: the TLB-invalidate lock word every 0.5 s from a second reader process (kwread.pl), by network
kw() { local i=0; while [ ! -f "$out/.stop" ]; do
  [ $i -gt 0 ] && say "KW stream: session $i ended; restarting it"
  ssh $S xbox "cd $R && sudo perl kwread.pl 0.5 $(( min + 30 ))" 2>&1 | while IFS= read -r l; do echo "$(date +%s.%N | cut -c1-14) $l"; done >> "$out/kw.log"
  i=$((i + 1)); sleep 3; done; }
summary() {
  say "SUMMARY heartbeats $(grep -c ' HB ' "$HB"), longest heartbeat gap $(awk -v n=$(date +%s) '/ HB [0-9]/{if(p&&$1-p>g)g=$1-p;p=$1}END{if(p&&n-p>g)g=n-p;print g+0}' "$HB") s (up to now);" \
      "ping: $(grep -c 'bytes from' "$PG") replies, longest reply gap $(awk -F'[][]' '/bytes from/{t=$2+0;if(p&&t-p>g)g=t-p;p=t}END{printf "%.1f",g}' "$PG") s;" \
      "stalls $(grep -c '^.* STALL' "$L")$([ "$kwon" = 1 ] && awk '/ KW [0-9]/{n++; if($4!="0"){h++; r++; if(r>m)m=r} else r=0} END{printf "; KW: %d reads, %d not 0, longest run not 0: %d", n, h, m}' "$out/kw.log")"
}
# watch SECONDS: returns 0 when the time is up, 3 at a hang (no heartbeat for HANG_S s, default 30)
watch() {
  local end=$(( $(date +%s) + $1 )) now age t miss=0 lr=0 main=${2:-}
  while [ $(date +%s) -lt $end ]; do
    sleep 2; now=$(date +%s)
    [ -n "$main" ] && [ -f "$out/.endnow" ] && { say "END NOW at $(date +%T): asked for by OUTDIR/.endnow"; return 0; }
    # only real heartbeat lines count: ssh's own errors land in the same file (the 21:02 hang of
    # 2026-12-07 was taken for 73 recovered stalls because of them)
    t=$(grep ' HB [0-9]' "$HB" | tail -1 | cut -d' ' -f1); [ -z "$t" ] && t=$t0; age=$((now - t))
    if [ $age -lt 10 ]; then
      [ $miss -gt 0 ] && say "STALL recovered after a heartbeat gap of $miss s or more"; miss=0; continue
    fi
    if ! kill -0 $hp 2>/dev/null && [ $((now - lr)) -ge 20 ]; then
      say "heartbeat session ended (age $age s); restarting it"; hb & hp=$!; lr=$now
    fi
    miss=$age
    say "MISS: no heartbeat for $age s; last: $(tail -1 "$HB" | cut -d' ' -f2-); last ping reply: $(grep 'bytes from' "$PG" | tail -1 | cut -c1-80)$([ "$kwon" = 1 ] && echo "; last KW: $(grep ' KW [0-9]' "$out/kw.log" | tail -1)")"
    if [ $age -ge $hang ]; then
      say "STOP: no heartbeat for $age s at $(date +%T): a hang. Pings still answered in the last 10 s: $(awk -F'[][]' -v n=$now '/bytes from/{if($2+0>n-10)c++}END{print c+0}' "$PG")"
      return 3
    fi
  done
  return 0
}
t0=$(date +%s)
rm -f "$out/.stop"
say "GO: base ${base} s with $av0 processor(s), then start logical ${cpus:-none} (to $nwant), then ${min} min; ${ssmode:-screen saver as set}; stop after: $stopafter (${stoplist}); KW stream: $kwon; a hang after $hang s without a heartbeat; xbox at $ip"
snap S0
ping -D -O -i 0.2 "$ip" > "$PG" 2>&1 & pp=$!
hb & hp=$!
if [ "$resume" = 1 ]; then
T=30 x "cd $R && logger -t platform-smp6r 'PC-side watchers resume; the recorder and loops untouched' && grep -v -e '^VM' -e '^TEMP' rec.txt | tail -1 && tail -1 load.txt" 2>&1 \
  | while IFS= read -r l; do say "[resume] $l"; done
grep -q "\[resume\] [0-9][0-9]:.* av=$av0 " "$L" || { say "FAIL: the recorder's last line has no av=$av0; nothing done"; summary; stopall; exit 2; }
else
T=30 x "mkdir -p $R && cd $R && rm -f rec.txt load.txt && logger -t platform-smp6r 'recorder and loops start' && (sudo nohup perl smp6r-rec.pl rec.txt $(( (base + min * 60) / 60 + 8 )) $ssmode > rec.err 2>&1 &) && (nohup sh $loadscr load.txt $(( (base + min * 60) / 60 + 5 )) > load.err 2>&1 &) && sleep 3 && for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do grep -q ' av=' rec.txt && break; sleep 1; done; grep -v -e '^VM' -e '^TEMP' rec.txt | tail -1 && tail -1 load.txt" 2>&1 \
  | while IFS= read -r l; do say "[start] $l"; done
grep -q "\[start\] [0-9][0-9]:.* av=$av0 " "$L" || { say "FAIL: the recorder wrote no line with av=$av0; nothing more started"; summary; stopall; exit 2; }
fi
live & lp=$!
live2 & lp2=$!
if [ "$kwon" = 1 ]; then kw & kp=$!; sleep 3; say "KW: $(head -1 "$out/kw.log" | cut -d' ' -f2-) first read: $(grep ' KW [0-9]' "$out/kw.log" | head -1 | cut -d' ' -f2-)"; fi
watch "$base" || { summary; stopall; exit 3; }
k=$av0
for n in $cpus; do
  k=$((k + 1))
  say "BEFORE start $n"
  T=90 x "logger -t platform-smp6r 'before start of processor $n'; sync; sudo ./xenon-cpu-start $n 2>&1 | grep -i IOCPUState; echo avail=\$(sysctl -n hw.availcpu)" 2>&1 \
    | while IFS= read -r l; do say "[start $n] $l"; done
  grep -q "\[start $n\] avail=$k\$" "$L" || { say "FAIL: processor $n did not come up; no further processor started"; summary; stopall; exit 2; }
  sleep 2
done
say "$nwant RUNNING at $(date +%T) (SIX running when 6)"
snap S6
if [ -n "$endat" ]; then left=$(( endat - $(date +%s) )); [ $left -lt 0 ] && left=0; say "the main watch ends at $(date -d @$endat +%T) ($left s from now)"; else left=$(( min * 60 )); fi
watch $left main || { summary; stopall; exit 3; }
say "TIME UP: ${min} min with $nwant"
snap S1
T=60 x "cd $R && cat rec.txt" > "$out/rec.txt" 2>/dev/null
T=60 x "cd $R && cat load.txt" > "$out/load.txt" 2>/dev/null
T=60 x "grep 'handleFramebufferTimer' /var/log/system.log | tail -400 | cut -c1-15" > "$out/copy-lines.txt" 2>/dev/null
summary; stopall
python3 -I "$here/smp6r-check.py" "$out" "$nwant" >> "$L" 2>&1
if [ "$stopafter" = 1 ]; then
  for n in $stoplist; do
    T=60 x "logger -t platform-smp6r 'before stop of processor $n'; sync; sudo ./xenon-cpu-start $n stop 2>&1 | grep -i IOCPUState; sleep 2; echo avail=\$(sysctl -n hw.availcpu)" 2>&1 \
      | while IFS= read -r l; do say "[stop $n] $l"; done
  done
  snap S2
fi
say "END (the recorder and the loops end by themselves; base state needs a shutdown and an eject start)"
exit 0
