#!/bin/bash
# gs1-part1b.sh: part 1b of queue row 166 (decision 52): on the running gs1 boot of 2026-12-15 14:40:50, no restart, under
# gpusys's claim, after gpu's row 167. User space only: it loads nothing, unloads nothing, restarts nothing, and touches
# neither the stick nor /System. About 2 minutes; at most about 15 (the watchdogs).
#   gs1-part1b.sh --dry    the plan; no connection to any machine, no desk entry
#   gs1-part1b.sh --run    the tests
# What --run does, in this order:
# - refuses unless the desk is free and nobody's claim says quiet=yes, and unless the Xbox still runs the boot of
#   14:40:50 (kern.boottime 1797342050); looks whether platform's stallbeacon runs (decision 51) and names it in the claim;
#   claims for gpusys; releases at the end in every case;
# - xbox-health.sh with the GPU suite (1, 11);
# - copies gs1-submit (with --sizes) from the G5 to /tmp/osx360-gpusys-gs1b and checks its MD5;
# - XenosGPUSubmitWords by the tool's own read (2); vm_stat's wired pages;
# - six windows, each under a watchdog, each with its window of system.log (stall and hang lines counted per window):
#   T1 to T4 gs1-submit --sizes N 200 for N = 4608, 5120, 5632, 6144 (the timing);
#   L gs1-submit --sizes 4096 1000 (the load at 4,096 words only); C gs1-submit --sizes 7680 1000 (the control: part 1's
#   size, the same count);
# - this boot's hang and stall lines; wired pages again; the project's kexts before = after;
# - removes the folder, and ends with xbox-health.sh with the GPU suite again (1, 11).
# For a test behind fakes: GS1_SSH=FAKE_SSH GS1_DESK=FAKE_DESK GS1_HEALTH=FAKE_HEALTH GS1_OUT=FOLDER gs1-part1b.sh --run
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${GS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${GS1_SSH:-ssh}
HEALTH=${GS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
OUT=${GS1_OUT:-$top/gpusys-work/gs1-part1b}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-gs1b
G5=osx360-build/gpusys
TOOL=a1af15fc5d66ce253ba938ce300c460e
BOOT=1797342050
BEACON=/tmp/osx360-platform-stallbeacon.pid

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; the Xbox's kern.boottime must be $BOOT (the gs1 boot of 14:40:50)"
    echo "DRY: a look at $BEACON (stallbeacon, decision 51), named in the claim; claim gpusys; announce, 5 s; release at the end"
    echo "DRY: $HEALTH OUT (with the GPU suite): HEALTH PASS (1, 11)"
    echo "DRY: copy g5:~/$G5/gs1/gs1-submit-1b ($TOOL) to xbox:$D; gs1-submit --property (2); vm_stat wired"
    echo "DRY: T1..T4 gs1-submit --sizes N 200, N = 4608 5120 5632 6144; L --sizes 4096 1000; C --sizes 7680 1000"
    echo "DRY: each under a watchdog (120 s), each with its system.log window: stall and hang lines counted"
    echo "DRY: this boot's hang/stall lines; vm_stat wired; kexts before = after; remove $D"
    echo "DRY: $HEALTH OUT (with the GPU suite) again: HEALTH PASS (1, 11); results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: gs1-part1b.sh --dry | --run"; exit 2;;
esac
[ -x "$HEALTH" ] || [ -f "$HEALTH" ] || { echo "GS1B STOP: no $HEALTH"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "GS1B STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "GS1B STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
look=$($S xbox "sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/'; p=\$(cat $BEACON 2>/dev/null); if [ -n \"\$p\" ] && ps -p \"\$p\" > /dev/null 2>&1; then echo \"stallbeacon running, pid \$p\"; else echo 'stallbeacon not running'; fi" < /dev/null 2>&1) \
  || { echo "GS1B STOP: no answer from the Xbox"; exit 1; }
boot=$(echo "$look" | head -1); beacon=$(echo "$look" | tail -1)
echo "boot $boot; $beacon" > "$OUT/look.txt"
[ "$boot" = "$BOOT" ] || { echo "GS1B STOP: the Xbox runs another boot ($boot, not $BOOT): part 1b is for the gs1 boot of 14:40:50"; exit 1; }
"$DESK" claim gpusys "gs1 part 1b (queue row 166, decision 52): health, gs1-submit --sizes (timing 4608..6144 x 200, load 4096 x 1000, control 7680 x 1000), system.log read, health; user space only, loads nothing; $beacon (decision 51); about 2 min" | tail -1
done_=0; cleaned=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  [ $cleaned = 1 ] || $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "gs1 part 1b done; nothing loaded or unloaded; $D removed; gs1 still running; $beacon" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"
echo "gs1 part 1b starts in 5 s (health, the tool, health; the health check says a word aloud)"
sleep 5

bash "$HEALTH" "$OUT/health-before.txt" > "$OUT/health-before.out" 2>&1; echo "health before: exit $?" | tee "$OUT/local.txt"
tail -1 "$OUT/health-before.out" | tee -a "$OUT/local.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "GS1B STOP: no answer from the Xbox"; exit 1; }
$S g5 "cat ~/$G5/gs1/gs1-submit-1b" < /dev/null | $S xbox "cat > $D/gs1-submit" || { echo "GS1B STOP: copy of the tool failed"; exit 1; }

{ printf 'D=%s\n' "$D"; cat <<'EOT'
set -u
cd "$D" || { echo "REMOTE STOP: no $D"; exit 1; }
L=/var/log/system.log
echo "uptime: $(uptime)"
b=$(sysctl -n kern.boottime | sed 's/.*sec = \([0-9]*\).*/\1/')
echo "boot: $b $(date -r $b)"
echo "tool: $(md5 -q gs1-submit)"
chmod 755 gs1-submit
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-before.txt
./gs1-submit --property; echo "gs1-submit --property: exit $?"
# Seconds in the year from syslog's "Mmm dd hh:mm:ss" (Tiger's date has no -j). Not across a new year.
stamp() { awk 'BEGIN { n = split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", m, " "); split("0 31 59 90 120 151 181 212 243 273 304 334", d, " ")
  for (i = 1; i <= n; i++) k[m[i]] = d[i] }
  ($1 in k) { split($3, t, ":"); print (k[$1] + $2) * 86400 + t[1] * 3600 + t[2] * 60 + t[3], $0 }'; }
bootsec=$(date -r $b "+%b %d %H:%M:%S" | stamp | cut -d' ' -f1)
echo "wired before: $(vm_stat | awk '/wired/ {gsub(/\./, "", $4); print $4}')"
run() {   # run LIMIT_S NAME COMMAND...: the command under a watchdog, its system.log window kept as NAME.log
  local limit=$1 name=$2; shift 2
  local off=$(wc -c < $L | tr -d ' ') t0=$(date +%s)
  "$@" > $name.out 2>&1 &
  local p=$!
  ( sleep $limit; kill $p 2>/dev/null && echo "WATCHDOG: $name killed after $limit s" >> $name.out ) > /dev/null 2>&1 &
  local w=$!
  wait $p; local e=$?
  kill $w 2>/dev/null; wait $w 2>/dev/null
  local t1=$(date +%s)
  sleep 3                                  # kernel lines reach system.log through syslogd
  local now=$(wc -c < $L | tr -d ' ')
  if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' > $name.log; else echo "LOG ROTATED" > $name.log; fi
  echo "== $name: exit $e, $((t1 - t0)) s"; cat $name.out
  echo "== $name: stall lines $(grep -c 'XenosGPU: stall after' $name.log), hang lines $(grep -c 'XenosGPU: GPU hang' $name.log)"
  grep -e 'XenosGPU: stall after' -e 'XenosGPU: GPU hang' $name.log | sed "s/^/$name line: /"
  echo "== $name: end"
}
run 120 T4608 ./gs1-submit --sizes 4608 200
run 120 T5120 ./gs1-submit --sizes 5120 200
run 120 T5632 ./gs1-submit --sizes 5632 200
run 120 T6144 ./gs1-submit --sizes 6144 200
run 120 L4096 ./gs1-submit --sizes 4096 1000
run 120 C7680 ./gs1-submit --sizes 7680 1000
grep -e 'XenosGPU: GPU hang' -e 'XenosGPU: stall after' $L | stamp | awk -v s=${bootsec:-0} '$1 >= s' > hangs.txt
echo "hang lines this boot: $(grep -c 'GPU hang' hangs.txt), stall lines this boot: $(grep -c 'stall after' hangs.txt)"
echo "wired after: $(vm_stat | awk '/wired/ {gsub(/\./, "", $4); print $4}')"
kextstat | awk '/fish.goldfish64.osx360/ {print $6, $7}' > kexts-after.txt
if cmp -s kexts-before.txt kexts-after.txt; then echo "kexts: same before and after ($(wc -l < kexts-after.txt | tr -d ' '))"
else echo "kexts: DIFFERENT before and after"; diff kexts-before.txt kexts-after.txt; fi
EOT
} | $S xbox 'bash -s' > "$OUT/check.txt" 2>&1
cat "$OUT/check.txt"
$S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null && cleaned=1

bash "$HEALTH" "$OUT/health-after.txt" > "$OUT/health-after.out" 2>&1; echo "health after: exit $?" | tee -a "$OUT/local.txt"
tail -1 "$OUT/health-after.out" | tee -a "$OUT/local.txt"

f=$OUT/check.txt; l=$OUT/local.txt
r=PASS; c() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; r=FAIL; fi; }
win() { sed -n "/^== $1: exit/,/^== $1: end/p" $f; }   # one window's lines
echo "== criteria"
c "1/11 health with the GPU suite before" "grep -q '^health before: exit 0\$' $l && grep -q 'HEALTH PASS' $OUT/health-before.out"
c "0 the tool's copy by MD5" "grep -q '^tool: $TOOL\$' $f"
c "B this boot is the gs1 boot of 14:40:50" "grep -q '^boot: $BOOT ' $f"
c "2 XenosGPUSubmitWords = 7680 by the tool's own read" "grep -q '^XenosGPUSubmitWords = 7680\$' $f"
for w in T4608:4608:200 T5120:5120:200 T5632:5632:200 T6144:6144:200 L4096:4096:1000 C7680:7680:1000; do
  n=${w%%:*}; rest=${w#*:}; size=${rest%%:*}; count=${rest#*:}
  c "$n: $count of $count at $size words, completed within 100 ms, lost 0, no watchdog" \
    "win $n | grep -q '^== $n: exit 0, ' && win $n | grep -q '^PASS 1b: $size words: $count accepted, $count completed within 100 ms, of $count, lost 0\$' && ! win $n | grep -q '^WATCHDOG'"
done
m=$(win T6144 | sed -n 's/^  submit to the wait.s return, us: .* median \([0-9.]*\) .*/\1/p')
c "R 6144 words' median within 5 % of part 1's 3453.5 us (3280.8 to 3626.2): ${m:-none}" \
  "[ -n '$m' ] && awk 'BEGIN { exit !($m >= 3280.8 && $m <= 3626.2) }'"
c "8 no GPU hang line this boot" "grep -q '^hang lines this boot: 0,' $f"
c "9 wired pages before and after recorded" "grep -q '^wired before: [0-9]' $f && grep -q '^wired after: [0-9]' $f"
c "nothing loaded or unloaded" "grep -q '^kexts: same before and after' $f"
c "1/11 health with the GPU suite after" "grep -q '^health after: exit 0\$' $l && grep -q 'HEALTH PASS' $OUT/health-after.out"
echo "gs1 part 1b: $r" | tee -a "$f"
echo "== recorded (read by the rules written before the run)"
for n in T4608 T5120 T5632 T6144 L4096 C7680; do
  win $n | grep -e '^== '"$n"': exit' -e 'words: ' -e '  submit to' -e '  the submit call' -e "  the kernel's wait" -e '  frames ' -e '^== '"$n"': stall'
done
grep -e '^hang lines this boot' -e '^wired' $f
finish
[ $r = PASS ]
