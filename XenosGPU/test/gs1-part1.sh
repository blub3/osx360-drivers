#!/bin/bash
# gs1-part1.sh: part 1 of queue row 166 (gs1, A1, decision 50): the tests on a running gs1 start, under gpusys's claim,
# after the lead's stick work and the owner's start by eject. User space only: it loads nothing, unloads nothing,
# restarts nothing, and touches neither the stick nor /System. About 5 minutes; at most about 20 (the tools' watchdogs).
#   gs1-part1.sh --dry    the plan; no connection to any machine, no desk entry
#   gs1-part1.sh --run    the tests; only in the sitting, when the lead says gs1 is up
# What --run does, in this order:
# - refuses unless the desk is free and nobody's claim says quiet=yes; looks whether platform's stallbeacon runs
#   (decision 51) and names it in the claim; claims for gpusys (desk.sh adds the state); releases at the end in every case;
# - xbox-health.sh with the GPU suite (criteria 1, 11);
# - copies gs1-submit from the G5 to /tmp/osx360-gpusys-gs1run and checks its MD5;
# - XenosGPUSubmitWords = 7680 by gs1-submit's own registry read (2; ioreg -c XenosGPU -l only as a note: it stops at
#   the IODTNVRAM entry before XenosGPU); this boot's start lines "again at frame 50" against the boot
#   before's (2, 3); vm_stat's wired pages (9);
# - gs1-submit 1000 (4, 5, 5b, 6, 7) and sudo gs1-submit --fences 5 (12), each under a watchdog, each with its window of
#   system.log ("refused a batch", "ring room:");
# - this boot's "GPU hang" and "stall" lines (8); vm_stat again (9); the project's kexts before = after;
# - removes the folder, and ends with xbox-health.sh with the GPU suite again (1, 11).
# For a test behind fakes: GS1_SSH=FAKE_SSH GS1_DESK=FAKE_DESK GS1_HEALTH=FAKE_HEALTH GS1_OUT=FOLDER gs1-part1.sh --run
set -u
mode=${1:-}
here=$(cd "$(dirname "$0")" && pwd)
top=$here; while [ "$top" != / ] && [ ! -f "$top/coordination/xbox/desk.sh" ]; do top=$(dirname "$top"); done
DESK=${GS1_DESK:-$top/coordination/xbox/desk.sh}
SSH=${GS1_SSH:-ssh}
HEALTH=${GS1_HEALTH:-$here/../../tools/host/xbox-health.sh}
OUT=${GS1_OUT:-$top/gpusys-work/gs1-part1}
S="$SSH -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
D=/tmp/osx360-gpusys-gs1run
G5=osx360-build/gpusys
TOOL=7ba5605ad321789e28e1dc8d737a8f57
BEACON=/tmp/osx360-platform-stallbeacon.pid

case $mode in
  --dry)
    echo "DRY: desk: refuse unless free and no quiet=yes; a look at $BEACON (stallbeacon, decision 51), named in the claim"
    echo "DRY: claim gpusys (desk.sh adds the state); announce, 5 s; release at the end in every case"
    echo "DRY: $HEALTH OUT (with the GPU suite): HEALTH PASS (1, 11)"
    echo "DRY: copy g5:~/$G5/gs1/gs1-submit ($TOOL) to xbox:$D"
    echo "DRY: ioreg -c XenosGPU -l: \"XenosGPUSubmitWords\" = 7680 (2); start lines [again at frame 50] of this boot and the boot before (2, 3)"
    echo "DRY: vm_stat wired; ./gs1-submit 1000 (watchdog 600 s); sudo ./gs1-submit --fences 5 (watchdog 300 s); system.log windows"
    echo "DRY: this boot's GPU hang / stall lines (8); vm_stat wired (9); kexts before = after; remove $D"
    echo "DRY: $HEALTH OUT (with the GPU suite) again: HEALTH PASS (1, 11); results in $OUT"
    exit 0;;
  --run) ;;
  *) echo "usage: gs1-part1.sh --dry | --run   (--run only in the sitting, when the lead says gs1 is up)"; exit 2;;
esac
[ -x "$HEALTH" ] || [ -f "$HEALTH" ] || { echo "GS1 STOP: no $HEALTH"; exit 1; }
st=$("$DESK" status 2>&1)
echo "$st" | grep -q 'quiet=yes' && { echo "GS1 STOP: a claim says quiet=yes"; echo "$st" | head -3; exit 1; }
echo "$st" | head -1 | grep -q '^free' || { echo "GS1 STOP: the desk is not free"; echo "$st" | head -3; exit 1; }
mkdir -p "$OUT" || exit 1
beacon=$($S xbox "p=\$(cat $BEACON 2>/dev/null); if [ -n \"\$p\" ] && ps -p \"\$p\" > /dev/null 2>&1; then echo \"stallbeacon running, pid \$p\"; else echo 'stallbeacon not running'; fi" < /dev/null 2>&1) \
  || { echo "GS1 STOP: no answer from the Xbox"; exit 1; }
beacon=$(echo "$beacon" | tail -1)
echo "$beacon" > "$OUT/beacon.txt"
"$DESK" claim gpusys "gs1 part 1 (queue row 166): health, gs1-submit 1000 and --fences 5, system.log read, health; user space only, loads nothing; $beacon (decision 51); about 5 min" | tail -1
done_=0; cleaned=0
finish() {
  [ $done_ = 1 ] && return; done_=1
  [ $cleaned = 1 ] || $S xbox "case $D in /tmp/osx360-gpusys-*) sudo rm -rf $D;; esac" < /dev/null
  "$DESK" release gpusys "gs1 part 1 done; nothing loaded or unloaded; $D removed; gs1 still running; $beacon" | tail -1
}
trap finish EXIT
tail -4 "$top/coordination/xbox/log.md" 2>/dev/null | cut -c1-200 > "$OUT/desk-before.txt"
echo "gs1 part 1 starts in 5 s (health, the tool, health; the health check says a word aloud)"
sleep 5

bash "$HEALTH" "$OUT/health-before.txt" > "$OUT/health-before.out" 2>&1; echo "health before: exit $?" | tee "$OUT/local.txt"
tail -1 "$OUT/health-before.out" | tee -a "$OUT/local.txt"

$S xbox "rm -rf $D && mkdir $D" < /dev/null || { echo "GS1 STOP: no answer from the Xbox"; exit 1; }
$S g5 "cat ~/$G5/gs1/gs1-submit" < /dev/null | $S xbox "cat > $D/gs1-submit" || { echo "GS1 STOP: copy of the tool failed"; exit 1; }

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
# Up to three tries 10 s apart: once ioreg printed "can't obtain properties" for a while after a boot (the lead, 14:41).
for a in 1 2 3; do
  ioreg -c XenosGPU -l > ioreg.txt 2>&1; e=$?
  echo "ioreg try $a: exit $e, lines $(wc -l < ioreg.txt | tr -d ' '), errors $(grep -c "can't obtain" ioreg.txt), SubmitWords lines $(grep -c '"XenosGPUSubmitWords"' ioreg.txt)"
  grep -B2 -A1 "can't obtain" ioreg.txt | head -8 | sed 's/^/ioreg error context: /'
  grep -q '"XenosGPUSubmitWords"' ioreg.txt && break
  sleep 10
done
echo "ioreg: exit $e, XenosGPU objects $(grep -c 'class XenosGPU,' ioreg.txt)"
grep '"XenosGPUSubmitWords"' ioreg.txt | sed 's/^[ |]*/ioreg property: /' | head -2
sed 's/^/ioreg raw: /' ioreg.txt | head -200
./gs1-submit --property; echo "gs1-submit --property: exit $?"
# The start lines kept and printed again at frame 50 (start and EDRAM training), of this boot and of the boot before.
# Seconds in the year from syslog's "Mmm dd hh:mm:ss" (Tiger's date has no -j; seen on the Xbox 2026-12-15 14:46).
# Not across a new year.
stamp() { awk 'BEGIN { n = split("Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", m, " "); split("0 31 59 90 120 151 181 212 243 273 304 334", d, " ")
  for (i = 1; i <= n; i++) k[m[i]] = d[i] }
  ($1 in k) { split($3, t, ":"); print (k[$1] + $2) * 86400 + t[1] * 3600 + t[2] * 60 + t[3], $0 }'; }
bootsec=$(date -r $b "+%b %d %H:%M:%S" | stamp | cut -d' ' -f1)
echo "boot in the year's seconds: $bootsec"
# A boot's group: lines less than 60 s apart. The last group is this boot's (only gs1 has the limit's line: criterion 3
# fails if the group is an older boot's), the one before it the boot before's. Not by kern.boottime: the clock may move.
grep 'XenosGPU: \[again at frame 50\]' $L | stamp | awk '{if (NR == 1 || $1 - p > 60) g++; p = $1; print g, $0}' > f50.txt
n=$(tail -1 f50.txt | cut -d' ' -f1); n=${n:-0}
start=$(awk -v n=$n '$1 == n {print $2; exit}' f50.txt); start=${start:-0}
echo "this boot's kept lines from: $start $(date -r $start)"
cut='sub(/^[0-9]+ [0-9]+ [A-Z][a-z][a-z] +[0-9]+ [0-9:]+ [^ ]+ [^ ]+ /, "")'
awk -v n=$n "\$1 == n {$cut; print \"this boot: \" \$0}" f50.txt
awk -v n=$n "\$1 == n - 1 {$cut; print \"boot before: \" \$0}" f50.txt
echo "wired before: $(vm_stat | awk '/wired/ {gsub(/\./, "", $4); print $4}')"
run() {   # run LIMIT_S NAME COMMAND...: the command under a watchdog, its system.log window kept as NAME.log
  local limit=$1 name=$2; shift 2
  local off=$(wc -c < $L | tr -d ' ')
  "$@" > $name.out 2>&1 &
  local p=$!
  ( sleep $limit; sudo kill $p 2>/dev/null && echo "WATCHDOG: $name killed after $limit s" >> $name.out ) > /dev/null 2>&1 &
  local w=$!
  wait $p; local e=$?
  kill $w 2>/dev/null
  sleep 3                                  # kernel lines reach system.log through syslogd
  local now=$(wc -c < $L | tr -d ' ')
  if [ $now -ge $off ]; then tail -c +$((off + 1)) $L | grep 'XenosGPU' > $name.log; else echo "LOG ROTATED" > $name.log; fi
  echo "== $name: exit $e"; cat $name.out; echo "== $name: system.log"; cat $name.log; echo "== $name: end"
}
t0=$(date +%s); run 600 submit ./gs1-submit 1000; echo "submit seconds: $(( $(date +%s) - t0 ))"
t0=$(date +%s); run 300 fences sudo ./gs1-submit --fences 5; echo "fences seconds: $(( $(date +%s) - t0 ))"
echo "refused lines: $(grep -c 'refused a batch' submit.log) of them $(grep -c 'refused a batch of 7680 words: reason 2 at word 7000 ' submit.log) at word 7000"
echo "ring room lines: came $(grep -c 'ring room: .*room came' fences.log), busy $(grep -c 'ring room: .*no room, busy' fences.log)"
# This boot's lines: from kern.boottime on (the kept frame-50 lines did not reach system.log on 2026-12-15).
grep -e 'XenosGPU: GPU hang' -e 'XenosGPU: stall after' $L | stamp | awk -v s=${bootsec:-0} '$1 >= s' > hangs.txt
sed 's/^/this boot hang\/stall: /' hangs.txt
echo "hang lines this boot: $(grep -c 'GPU hang' hangs.txt), stall lines this boot: $(grep -c 'stall after' hangs.txt)"
echo "hang/stall lines this boot: $(wc -l < hangs.txt | tr -d ' ')"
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

# Criterion 2's comparison: the kinds of this boot's kept lines (numbers made #) are the boot before's plus the new one.
norm() { sed -e 's/0x[0-9a-fA-F]*/#/g' -e 's/[0-9][0-9.]*/#/g' | sort -u; }
f=$OUT/check.txt
sed -n 's/^this boot: //p' $f | grep -v 'command submission: up to' | norm > "$OUT/kinds-this.txt"
sed -n 's/^boot before: //p' $f | norm > "$OUT/kinds-before.txt"
r=PASS; c() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; r=FAIL; fi; }
l=$OUT/local.txt
echo "== criteria"
c "1/11 health with the GPU suite before" "grep -q '^health before: exit 0\$' $l && grep -q 'HEALTH PASS' $OUT/health-before.out"
c "0 the tool's copy by MD5" "grep -q '^tool: $TOOL\$' $f"
c "2 XenosGPUSubmitWords = 7680 by the tool's own registry read" "grep -q '^XenosGPUSubmitWords = 7680\$' $f && grep -q '^gs1-submit --property: exit 0\$' $f"
# ioreg only as a note: Tiger's ioreg stops at the IODTNVRAM entry before XenosGPU (gpu 2026-12-13; part 1, 14:44).
echo "  note ioreg: $(grep -c '^ioreg property: "XenosGPUSubmitWords" = 7680$' $f) property lines; $(grep '^ioreg: exit' $f | head -1)"
c "2 the kept start lines as the boot before's (numbers aside), all kept" "[ -s $OUT/kinds-before.txt ] && cmp -s $OUT/kinds-this.txt $OUT/kinds-before.txt && ! grep -q 'start lines not kept' $f"
c "3 the start line of the limit" "grep -q '^this boot: .*command submission: up to 7680 words (display state 165 ring words)\$' $f"
c "4-7 gs1-submit 1000: PASS" "grep -q '^== submit: exit 0\$' $f && sed -n '/^== submit: exit/,/^== submit: system.log/p' $f | grep -q '^gs1-submit: PASS\$' && ! grep -q '^WATCHDOG' $f"
c "5b one refusal line, at word 7000" "grep -q '^refused lines: 1 of them 1 at word 7000\$' $f"
c "12 gs1-submit --fences 5: PASS, 6 rounds" "grep -q '^== fences: exit 0\$' $f && [ \$(sed -n '/^== fences: exit/,/^== fences: system.log/p' $f | grep -c '^PASS 12: round') = 6 ] && sed -n '/^== fences: exit/,/^== fences: system.log/p' $f | grep -q '^gs1-submit: PASS\$'"
c "12 the full ring reached (a 'room came' line), no 'no room, busy'" "grep -q '^ring room lines: came [1-9][0-9]*, busy 0\$' $f"
c "8 no GPU hang and no stall line this boot" "grep -q '^hang/stall lines this boot: 0\$' $f"
c "9 wired pages before and after recorded" "grep -q '^wired before: [0-9]' $f && grep -q '^wired after: [0-9]' $f"
c "nothing loaded or unloaded" "grep -q '^kexts: same before and after' $f"
c "1/11 health with the GPU suite after" "grep -q '^health after: exit 0\$' $l && grep -q 'HEALTH PASS' $OUT/health-after.out"
echo "gs1 part 1: $r" | tee -a "$f"
grep -e '^submit seconds' -e '^fences seconds' -e '^wired' -e '^round 0' -e 'PASS 12: round 0' $f
finish
[ $r = PASS ]
