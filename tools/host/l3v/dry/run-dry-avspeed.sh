#!/bin/bash
# run-dry-avspeed.sh OUTDIR (platform, 2026-12-27): the dry run of avspeed/av-speed.sh and av-speed-compare.py
# (queue row 225, V4) behind this folder's fakes: a fake Xbox per boot (make-case.py; l3v with the vector unit,
# l3t without), fake G5 binaries that print avcost's and cgbench's lines, and a fake osascript whose activate
# takes DRY_LAUNCH_<app> seconds. OUTDIR outside the repository. A case passes when the exit codes and the
# comparer's failed criteria are the ones planted.
set -u; export LC_ALL=C
D=$(cd "$(dirname "$0")" && pwd); AV=$(cd "$D/../../avspeed" && pwd); O=${1:?usage: run-dry-avspeed.sh OUTDIR}
case $(cd "$O" 2>/dev/null && pwd || echo "$O") in "$(cd "$D/../../../.." && pwd)"*) echo "OUTDIR inside the repository"; exit 2;; esac
mkdir -p "$O"; P=$O/summary.txt; : > "$P"; bad=0
export SSH=$D/bin/ssh SCP=$D/bin/scp DESK=$D/desk.sh DRY_SLEEP=0.05 DRY_CLAIM=1
note() { printf '%-6s %s\n' "$1" "$2" | tee -a "$P"; [ "$1" = ok ] || bad=$((bad+1)); }
# boot NAME [FAULT...]: a fake Xbox with fake G5 binaries (DRY_AVCOST rounds, DRY_CG factors per kind)
boot() {
  local c=$O/$cname/$1; mkdir -p "$c/g5"; python3 -I "$D/make-case.py" "$c" "${@:2}"
  cat > "$c/g5/avcost" <<'EOS'
#!/bin/bash
echo ran >> "$DRYCASE/avcost-ran"
echo "avcost: timebase 49875000 Hz, $1 words per kind, 3 rounds"
set -- ${DRY_AVCOST:-1500.0 1510.0 1495.0}; i=0
for v; do i=$((i+1)); echo "avcost: round $i: a trapped word costs $v ns more than a native one"; done
EOS
  cat > "$c/g5/cgbench" <<'EOS'
#!/bin/bash
echo "cgbench: 640x480 ARGB, timebase 49875000 Hz, $1 rounds; ms per round"
for k in fills:100 strokes:200 images:300 text:400; do
  f=$(echo ",${DRY_CG:-}," | sed -n "s/.*,${k%%:*}=\([0-9.]*\),.*/\1/p")
  awk -v n=${k%%:*} -v b=${k#*:} -v f=${f:-1} 'BEGIN { printf "cgbench: %-8s", n; split("1.5 1.00 1.02 0.98 1.01", r, " ");
    for (i = 1; i <= 5; i++) printf " %8.1f", b * r[i] * (i > 1 ? f : 1); printf "\n" }'
done
EOS
  chmod +x "$c/g5/avcost" "$c/g5/cgbench"; echo "$c"
}
# one CASE WANT_FAILED [env for l3v] -- [env for l3t] -- [l3t faults]: both runs, then the comparer
one() {
  cname=$1; local wf=$2; shift 2; local e1=() e2=() f2=()
  while [ $# -gt 0 ] && [ "$1" != -- ]; do e1+=("$1"); shift; done; shift
  while [ $# -gt 0 ] && [ "$1" != -- ]; do e2+=("$1"); shift; done; [ $# -gt 0 ] && shift; f2=("$@")
  rm -rf "$O/$cname"; local cv ct; cv=$(boot l3v); ct=$(boot l3t vec0 "${f2[@]}")
  env "${e1[@]}" DRYCASE="$cv" bash "$AV/av-speed.sh" "$O/$cname/out" l3v > "$O/$cname/run-l3v.txt" 2>&1; local x1=$?
  env "${e2[@]}" DRYCASE="$ct" bash "$AV/av-speed.sh" "$O/$cname/out" l3t > "$O/$cname/run-l3t.txt" 2>&1; local x2=$?
  [ "$cname" = trunc ] && sed -i '/END l3v$/d' "$O/$cname/out/l3v.txt"
  python3 -I "$AV/av-speed-compare.py" "$O/$cname/out/l3v.txt" "$O/$cname/out/l3t.txt" > "$O/$cname/compare.txt" 2>&1; local x3=$?
  local got; got=$(grep '^RESULT' "$O/$cname/compare.txt" | sed -n 's/.*failed: //p' | tr -d ') '); [ -z "$got" ] && got=-
  local we=0; [ "$wf" = - ] || we=1
  local ran_v ran_t; ran_v=$(cat "$cv/avcost-ran" 2>/dev/null | wc -l); ran_t=$(cat "$ct/avcost-ran" 2>/dev/null | wc -l)
  if [ "$x1$x2" = 00 ] && [ "$x3" = "$we" ] && [ "$got" = "$wf" ] && [ "$ran_v$ran_t" = 10 ]; then r=ok; else r=WRONG; fi
  note $r "$(printf '%-10s runs exit %s %s, compare exit %s, failed %s (want %s), avcost ran l3v %s l3t %s (want 1 0)' "$cname" "$x1" "$x2" "$x3" "$got" "$wf" "$ran_v" "$ran_t")"
}
# 1. without the claim: refused, no call
cname=noclaim; rm -rf "$O/$cname"; c=$(boot x); DRY_CLAIM=0 DRYCASE=$c bash "$AV/av-speed.sh" "$O/$cname/out" l3v > "$O/$cname/run.txt" 2>&1
e=$?; [ "$e" = 3 ] && [ ! -s "$c/ssh.log" ] && note ok "noclaim    exit 3, no ssh or scp call" || note WRONG "noclaim exit $e"
# 2. the passing pair, and the cases
one pass -
one edge109 - DRY_CG=images=1.09 --
one images112 C2.images DRY_CG=images=1.12 --
one launch115 C3.TextEdit DRY_LAUNCH_TextEdit=0.345 --
one spread C1 "DRY_AVCOST=1500.0 1500.0 1700.0" --
one onecpu C0 -- -- one
one kind C0 -- DRY_KIND=one --
one trunc C0
# binaries differ: the G5's cgbench changes between the two runs
cname=binaries; rm -rf "$O/$cname"; cv=$(boot l3v); ct=$(boot l3t vec0); echo '# changed' >> "$ct/g5/cgbench"
DRYCASE=$cv bash "$AV/av-speed.sh" "$O/$cname/out" l3v > /dev/null 2>&1; DRYCASE=$ct bash "$AV/av-speed.sh" "$O/$cname/out" l3t > /dev/null 2>&1
python3 -I "$AV/av-speed-compare.py" "$O/$cname/out/l3v.txt" "$O/$cname/out/l3t.txt" > "$O/$cname/compare.txt"; e=$?
[ "$e" = 1 ] && grep -q 'FAIL C0 .*binaries differ' "$O/$cname/compare.txt" && note ok "binaries   compare exit 1, C0 names the binaries" || note WRONG "binaries exit $e"
# a label twice: refused before any call
c=$O/pass/l3v; n0=$(wc -l < "$c/ssh.log"); DRYCASE=$c bash "$AV/av-speed.sh" "$O/pass/out" l3v > /dev/null 2>&1; e=$?
[ "$e" = 2 ] && [ "$(wc -l < "$c/ssh.log")" = "$n0" ] && note ok "relabel    exit 2, no call" || note WRONG "relabel exit $e"
# the passing pair's commands: the label is not sent as a command (the old x() sent it as the first word)
grep -q 'xbox state\|xbox avcost\|xbox cgbench\|xbox end' "$O/pass/l3v/ssh.log" && note WRONG "a label sent as a command" || note ok "commands   no label sent as a remote command"
grep -c 'activate' "$O/pass/l3v/osascript.log" | grep -qx 6 && note ok "apps       6 activates and $(grep -c quit "$O/pass/l3v/osascript.log") quits on l3v" || note WRONG "apps"
echo "hosts: $(cat "$O"/*/*/ssh.log | awk '{for(i=2;i<=NF;i++) if($i ~ /^(xbox|g5)(:|$)/) {sub(/:.*/,"",$i); print $i}}' | sort | uniq -c | tr -s ' ' | tr '\n' ' ')" | tee -a "$P"
echo "DRY RUN $([ $bad = 0 ] && echo PASS || echo "FAIL: $bad wrong")" | tee -a "$P"; [ $bad = 0 ]
