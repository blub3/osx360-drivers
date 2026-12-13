#!/bin/bash
# cc1-run.sh STEP [a|b]: the class-code test, without a restart (platform log, 2026-12-13, "class-code test").
# XenonClassCodeTest, loaded by hand, sets the Xenos nub's "class-code" (1414:5841) to its personality's value
# and puts the original back in stop(). Bundle a: 0x030200 (3D controller); bundle b: 0x030000 (VGA, as on the G5).
#   copy        bundles a and b to ~/osx360-platform/cc1 on the Xbox, root:wheel, MD5 checked
#   pre         the state before any load (to a log here and on the Xbox), the reporter's text as root (B0),
#               the crash-log count, and Tiger's checks of a and b (kextload -n -t; the no-load link)
#   load a|b    load one bundle; kextstat, dmesg, class-code, the reporter's text as root, the four PIDs, then
#               the health check with the crash count of `pre`
#   unload      unload; class-code back to 0x00038000
# Every step needs the platform claim and stops at the first failure ("STOP: ..."), touching nothing further.
# Dry run: PATH with a fake ssh first, DESKSH and HEALTH set to fakes (the kit in the run's notes).
set -u
D=${D:-$HOME/Documents/Development/osx360}
B=${B:-$D/session-baseline/2026-12-13-cc1}
DESKSH=${DESKSH:-$D/coordination/xbox/desk.sh}
HEALTH=${HEALTH:-$D/worktrees/drivers-lead/tools/host/xbox-health.sh}
OUT=${OUT:-$B/run}; mkdir -p "$OUT"
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
X() { $S -n xbox "$@"; }
log() { echo "$(date '+%F %T') $*" | tee -a "$OUT/run.log"; }
stop() { log "STOP: $*"; exit 1; }
XD='~/osx360-platform/cc1'
K=XenonClassCodeTest.kext
MD5EXE=7758d2c40100226fb1c22a5bfad2ac99
orig=00038000
want() { case $1 in a) echo 00030200 ;; b) echo 00030000 ;; *) stop "bundle must be a or b" ;; esac; }

$DESKSH check platform > /dev/null 2>&1 || stop "platform does not hold the Xbox"

cc() { X 'ioreg -n xenos -w0 | grep -A40 "o xenos@2" | grep -m1 "\"class-code\"" | sed "s/.*<\(.*\)>.*/\1/"'; }
nloaded() { X 'kextstat | grep -c XenonClassCodeTest'; }
pids() { X 'ps -axc -o pid,command | egrep " (WindowServer|Finder|Dock|loginwindow)$" | awk "{print \$1}" | tr "\n" " "'; }
crashes() { X 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash'; }
sp() {
  timeout 180 $S -n xbox 'sudo system_profiler SPDisplaysDataType' > "$OUT/sp-$1.txt" 2> "$OUT/sp-$1.err"; r=$?
  n=$(grep -c -E '^    [^ ].*:$' "$OUT/sp-$1.txt")
  log "reporter $1: exit $r, $(wc -l < "$OUT/sp-$1.txt") lines, $n device entries, $(wc -l < "$OUT/sp-$1.err") lines on stderr"
  grep -E '^    [^ ].*:$|Chipset Model|Type:|Bus:|VRAM|Vendor|Device ID|Resolution|Depth' "$OUT/sp-$1.txt" | sed 's/^/    | /' | tee -a "$OUT/run.log"
  [ $r = 0 ] || stop "system_profiler exit $r"
  echo "$n" > "$OUT/sp-$1.n"
}

case ${1:-} in
copy)
  for v in a b; do
    tar cf - -C "$B/$v" $K | $S xbox "mkdir -p $XD/$v && cd $XD/$v && tar xf -" || stop "copy $v"
  done
  X "sudo chown -R root:wheel $XD/a $XD/b && sudo chmod -R go-w $XD/a $XD/b" || stop "chown"
  m=$(X "md5 -q $XD/a/$K/Contents/MacOS/XenonClassCodeTest $XD/b/$K/Contents/MacOS/XenonClassCodeTest | sort -u")
  p=$(X "grep -A1 XenonClassCode\< $XD/a/$K/Contents/Info.plist $XD/b/$K/Contents/Info.plist | grep -o '<integer>[0-9]*' | tr '\n' ' '")
  log "copy: executables $m; personality values $p"
  [ "$m" = $MD5EXE ] || stop "executable MD5 $m"
  [ "$p" = "<integer>197120 <integer>196608 " ] || stop "values $p"
  ;;
pre)
  [ "$(nloaded)" = 0 ] || stop "XenonClassCodeTest is loaded already"
  c=$(cc); log "pre: class-code <$c>"; [ "$c" = $orig ] || stop "class-code $c before any load"
  X 'date; uptime; sysctl -n hw.availcpu; kextstat | grep -v com.apple | awk "NR>1 {print \$6, \$7}"' | sed 's/^/    | /' | tee -a "$OUT/run.log"
  pids > "$OUT/pids-pre.txt"; log "PIDs (WindowServer, Finder, Dock, loginwindow): $(cat "$OUT/pids-pre.txt")"
  [ "$(wc -w < "$OUT/pids-pre.txt")" -ge 4 ] || stop "fewer than four of the processes"
  sp pre
  n=$(crashes); echo "$n" > "$OUT/crashes"; log "crash logs: $n"
  X "logger -t osx360-platform 'cc1 pre: class-code $c, crash logs $n, pids $(cat "$OUT/pids-pre.txt")'; sync"
  X "cd $XD && for v in a b; do sudo kextload -n -t -z \$v/$K < /dev/null > valid-\$v.out 2>&1; echo \"valid \$v: exit \$?\"; tail -1 valid-\$v.out; done" | tee "$OUT/valid.txt" | tee -a "$OUT/run.log"
  [ "$(grep -c 'exit 0$' "$OUT/valid.txt")" = 2 ] || stop "kextload -n -t"
  ks=$(X 'kextstat')
  A=$(echo "$ks" | awk 'NR>1 && $3 != "0x0" {printf " -a %s@%s", $6, $3}')
  # the kext itself is not loaded: give it the first page after the highest loaded kext
  E=$(echo "$ks" | python3 -I -c 'import sys; e=max(int(l.split()[2],16)+int(l.split()[3],16) for l in sys.stdin.read().splitlines()[1:] if l.split()[2]!="0x0"); print(hex((e+0xfff)&~0xfff))')
  A="$A -a fish.goldfish64.osx360.XenonClassCodeTest@$E"; log "link: the test kext at $E"
  X "cd $XD && t=\$(date +%H%M%S) && for v in a b; do mkdir sym-\$v-\$t && sudo kextload -n -z -s sym-\$v-\$t $A \$v/$K < /dev/null > link-\$v.out 2>&1; echo \"link \$v: exit \$?\"; tail -1 link-\$v.out; done" | tee "$OUT/link.txt" | tee -a "$OUT/run.log"
  [ "$(grep -c 'exit 0$' "$OUT/link.txt")" = 2 ] || stop "no-load link"
  log "pre PASS"
  ;;
load)
  v=${2:-}; w=$(want "$v")
  [ -s "$OUT/crashes" ] || stop "run pre first"
  [ "$(nloaded)" = 0 ] || stop "XenonClassCodeTest is loaded already"
  c=$(cc); [ "$c" = $orig ] || stop "class-code $c before the load"
  X "logger -t osx360-platform 'cc1: loading bundle $v (class-code $w)'; sync"
  log "load $v (class-code $w)"
  X "sudo kextload -v $XD/$v/$K" > "$OUT/load-$v.txt" 2>&1; r=$?
  log "kextload exit $r: $(tail -1 "$OUT/load-$v.txt")"
  [ $r = 0 ] || stop "kextload exit $r"
  sleep 3
  k=$(nloaded); log "kextstat lines: $k"; [ "$k" = 1 ] || stop "kextstat $k"
  X 'sudo dmesg | grep XenonClassCodeTest | tail -2' | sed 's/^/    | /' | tee -a "$OUT/run.log"
  c=$(cc); log "class-code now <$c>"; [ "$c" = "$w" ] || stop "class-code $c, wanted $w"
  X 'ioreg -n xenos -w0 | grep -A60 "o xenos@2" | grep "+-o" | head -7 | cut -c1-90' | sed 's/^/    | /' | tee -a "$OUT/run.log"
  sp "$v"; [ "$(cat "$OUT/sp-$v.n")" -ge 1 ] || stop "no device entry"
  p=$(pids); log "PIDs now: $p"; [ "$p" = "$(cat "$OUT/pids-pre.txt")" ] || stop "PIDs changed"
  g=--no-gpu-suite; [ "$(X 'kextstat | grep -c XenosGPU')" = 0 ] || g=
  log "health ($([ -n "$g" ] && echo without || echo with) the GPU suite, crash logs before: $(cat "$OUT/crashes"))"
  $HEALTH $g --crashes "$(cat "$OUT/crashes")" "$OUT/health-$v.txt" > "$OUT/health-$v.out" 2>&1; r=$?
  log "$(tail -1 "$OUT/health-$v.out") (exit $r)"
  [ $r = 0 ] || stop "health"
  log "load $v PASS"
  ;;
unload)
  [ "$(nloaded)" = 1 ] || stop "nothing to unload"
  v=$(cc)
  X "sudo kextunload $XD/a/$K" > "$OUT/unload.txt" 2>&1; r=$?
  log "kextunload exit $r: $(tail -1 "$OUT/unload.txt")"
  sleep 2
  k=$(nloaded); c=$(cc); log "after unload: kextstat lines $k, class-code <$c> (was <$v>)"
  X 'sudo dmesg | grep XenonClassCodeTest | tail -1' | sed 's/^/    | /' | tee -a "$OUT/run.log"
  [ $r = 0 ] && [ "$k" = 0 ] && [ "$c" = $orig ] || stop "unload"
  log "unload PASS"
  ;;
*) sed -n 2,13p "$0"; exit 2 ;;
esac
