#!/bin/bash
# The dry run of sccost-compare.py: the G5's two real outputs of 2026-12-27 18:26 and planted faults.
# Usage: tools/sccostdry/run-dry.sh   (from altivec/; it writes only into a new temporary folder)
set -u
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
cmp="python3 -I $here/../sccost-compare.py"
t=$(mktemp -d)
a=$here/g5-try1.txt
b=$here/g5-try2.txt
pass=0
fail=0

# case NAME WANT(PASS|FAIL) PATTERN TEST BASE
case_() {
	local name=$1 want=$2 pat=$3 out
	out=$($cmp "$4" "$5")
	if [[ $out == "RESULT $want"* && $out == *"$pat"* ]]; then
		pass=$((pass + 1)); echo "ok   $name: $out"
	else
		fail=$((fail + 1)); echo "BAD  $name (want $want, '$pat'): $out"
	fi
}

# scale FILE FACTOR > OUT: every R and M value times FACTOR
scale() { awk -F'\t' -v f="$2" 'BEGIN{OFS="\t"} $1=="R"||$1=="M"{$3=sprintf("%.1f",$3*f)} {print}' "$1"; }

scale "$b" 1.06 > "$t/slow6.txt"
scale "$a" 1.05 > "$t/edge.txt"
scale "$a" 1.0501 > "$t/over.txt"
awk -F'\t' 'BEGIN{OFS="\t"} $1=="M"{$3="1600.0"} {print}' "$b" > "$t/badmed.txt"
sed 's/^I\thw.ncpu\t2$/I\thw.ncpu\t3/' "$b" > "$t/ncpu.txt"
sed 's/^I\thw.vectorunit\t1$/I\thw.vectorunit\t0/' "$b" > "$t/vu.txt"
grep -v '^M' "$b" > "$t/nomed.txt"
grep -v '^R	3' "$b" > "$t/short.txt"
{ cat "$b"; echo "sccost: getppid changed in run 4"; } > "$t/junk.txt"
sed 's/^I\truns\t3$/I\truns\t2/' "$b" | grep -v '^R	3' > "$t/two.txt"

case_ real-a-b      PASS "ratio 0.9892" "$a" "$b"
case_ real-b-a      PASS "ratio 1.0110" "$b" "$a"
case_ slower6       FAIL "ratio 1.0600" "$t/slow6.txt" "$b"
case_ edge-1.05     PASS "limit 1.05" "$t/edge.txt" "$a"
case_ over-1.05     FAIL "limit 1.05" "$t/over.txt" "$a"
case_ ncpu-differs  FAIL "hw.ncpu" "$t/ncpu.txt" "$a"
case_ vu-differs    FAIL "hw.vectorunit" "$t/vu.txt" "$a"
case_ no-median     FAIL "not complete" "$t/nomed.txt" "$a"
case_ run-missing   FAIL "not complete" "$t/short.txt" "$a"
case_ stray-line    FAIL "does not write" "$t/junk.txt" "$a"
case_ two-runs      FAIL "not complete" "$t/two.txt" "$t/two.txt"
case_ median-wrong  FAIL "not its runs' median" "$t/badmed.txt" "$a"
case_ no-file       FAIL "No such file" "$t/none.txt" "$a"

echo "DRY $pass of $((pass + fail)) as designed"
[ $fail = 0 ]
