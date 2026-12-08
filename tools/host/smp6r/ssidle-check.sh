#!/bin/bash
# ssidle-check.sh OUTDIR [MINUTES]: does ssidle keep Tiger's screen saver off? ONE processor only (platform,
# 2026-12-08; criteria I1 to I6 in docs/platform-log.md, written before the run). Needs the desk claimed.
#   1. refuses unless hw.availcpu is 1; copies ssidle (G5 build 09e17605..., the 10.4 SDK) G5 -> PC -> Xbox, checks the MD5
#   2. starts smp6r-rec.pl WITHOUT ssoff (1 s lines with ss=0|1; nothing is killed) and ssidle MINUTES ua 30
#      as the console user; if the first round shows no reset (idle after > 1000 ms), ssidle is stopped and
#      started once more with "mouse" (I1)
#   3. one look a minute: ssidle's last round, ss=1 lines so far, processors, ScreenSaverEngine
#   4. at the end: fetches ssidle.txt and the record, judges I1 to I5, runs xbox-health.sh --no-gpu-suite (I6)
# Exit 0 PASS, 1 FAIL, 2 a start step failed.
export LC_ALL=C; set -u
out=${1:?usage: ssidle-check.sh OUTDIR [MINUTES]}; min=${2:-30}
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$out"; L=$out/check.log
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
R='osx360-platform/smp6r'; want=09e17605eaf23656444d641655bcdae7
say() { echo "$(date '+%F %T') $*" | tee -a "$L"; }
x() { timeout 40 ssh $S xbox "$@"; }
av=$(x 'sysctl -n hw.availcpu'); [ "$av" = 1 ] || { say "FAIL: hw.availcpu is '$av', not 1: nothing started"; exit 2; }
tmp=$(mktemp -d)
scp -q $S g5:osx360-build/platform/smp6r/ssidle "$tmp/" && [ "$(md5sum < "$tmp/ssidle" | cut -c1-32)" = $want ] \
  || { say "FAIL: ssidle from the G5 missing or not $want"; rm -rf "$tmp"; exit 2; }
scp -q $S "$tmp/ssidle" "$here/smp6r-rec.pl" "xbox:$R/" || { say "FAIL: copy to the Xbox"; rm -rf "$tmp"; exit 2; }
rm -rf "$tmp"
say "GO: one processor, ssidle $min min (ua, 30 s), recorder without kills; $(x "md5 -r $R/ssidle $R/smp6r-rec.pl | cut -c1-8 | tr '\n' ' '; sysctl -n kern.boottime | sed 's/.*} //'; ps -axco command | grep -c '^ScreenSaverEngine\$'")"
x "cd $R && rm -f chk-rec.txt ssidle.txt ssidle.err && (sudo nohup perl smp6r-rec.pl chk-rec.txt $(( min + 3 )) > chk-rec.err 2>&1 &) && (nohup ./ssidle $min ua 30 > ssidle.txt 2> ssidle.err &) && sleep 3 && cat ssidle.txt ssidle.err" \
  | while IFS= read -r l; do say "[start] $l"; done
first=$(x "sed -n 2p $R/ssidle.txt")
case "$first" in
  *rc=0\ idle_ms*) after=${first##*-> } ;;
  *) after=999999 ;;
esac
if [ "$after" -gt 1000 ] 2>/dev/null || [ -z "$after" ]; then
  say "I1: ua did not reset the idle time ('$first'); one try with mouse"
  x "cd $R && killall ssidle; sleep 1; mv ssidle.txt ssidle-ua.txt; (nohup ./ssidle $min mouse 30 > ssidle.txt 2> ssidle.err &) && sleep 3 && cat ssidle.txt ssidle.err" \
    | while IFS= read -r l; do say "[mouse] $l"; done
fi
t0=$(date +%s)
while [ $(( $(date +%s) - t0 )) -lt $(( min * 60 + 20 )) ]; do
  sleep 60
  say "look: $(x "cd $R; tail -1 ssidle.txt; echo ss1=\$(grep -c 'ss=1' chk-rec.txt) lines=\$(grep -c ' av=' chk-rec.txt) av=\$(sysctl -n hw.availcpu) sse=\$(ps -axco command | grep -c '^ScreenSaverEngine\$')" 2>&1 | tr '\n' ' ')"
done
for f in ssidle.txt chk-rec.txt; do scp -q $S "xbox:$R/$f" "$out/" || say "FAIL: fetch $f"; done
x "test -f $R/ssidle-ua.txt" && scp -q $S "xbox:$R/ssidle-ua.txt" "$out/"
r=$(awk '/ idle_ms /{n++; split($0,a,"rc="); rc=a[2]+0; b=$(NF-2)+0; af=$NF+0; if(n==1){first=$1; b0=b}
          if(rc!=0||af>1000)bad++; if(n>1&&b>32000)late++; last=$1}
         END{printf "%d %d %d %s %d %s", n, bad+0, late+0, first, b0, last}' "$out/ssidle.txt")
set -- $r; rounds=$1; bad=$2; late=$3; first=${4:-}; b0=${5:-0}; last=${6:-}
tos() { echo "$1" | awk -F: '{print $1*3600+$2*60+$3}'; }
ss1=$(grep -c 'ss=1' "$out/chk-rec.txt"); lines=$(grep -c ' av=' "$out/chk-rec.txt"); notone=$(grep ' av=' "$out/chk-rec.txt" | grep -vc ' av=1 ')
cover=0; [ -n "$first" ] && [ -n "$last" ] && cover=$(( $(tos "$last") - ($(tos "$first") - b0 / 1000) ))
say "rounds $rounds, rounds without a reset $bad, gaps over 32 s $late; last other input about $(( b0 / 1000 )) s before $first; covered $cover s after it; record $lines lines, ss=1 $ss1, not av=1 $notone"
v=PASS
[ "$rounds" -ge 2 ] && [ "$bad" -eq 0 ] || { say "I1/I2 FAIL"; v=FAIL; }
[ "$late" -eq 0 ] || { say "I2 FAIL: a round came over 32 s after the one before"; v=FAIL; }
[ "$ss1" -eq 0 ] || { say "I3 FAIL: ScreenSaverEngine seen in $ss1 lines, first $(grep -m1 'ss=1' "$out/chk-rec.txt" | cut -c1-8)"; v=FAIL; }
[ "$cover" -ge 1500 ] || { say "I4 FAIL: covered only $cover s after the last other input"; v=FAIL; }
[ "$notone" -eq 0 ] && [ "$lines" -ge $(( min * 60 * 99 / 100 )) ] || { say "I5 FAIL"; v=FAIL; }
HEALTH=${HEALTH:-$here/../xbox-health.sh}   # the repository's tools/host/xbox-health.sh (main's copy if this branch lacks it)
[ -x "$HEALTH" ] || HEALTH=$here/../../../../../osx360-drivers/tools/host/xbox-health.sh
"$HEALTH" --no-gpu-suite "$out/health.txt" > "$out/health.out" 2>&1
h=$(grep -h -o 'HEALTH [A-Z]*.*' "$out/health.out" "$out/health.txt" 2>/dev/null | tail -1)
say "I6: ${h:-no health result}"; case "$h" in "HEALTH PASS"*) ;; *) v=FAIL ;; esac
say "VERDICT $v"
[ $v = PASS ]
