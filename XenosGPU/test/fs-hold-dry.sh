#!/bin/bash
# fs-hold-dry.sh (2026-12-30, gpusys; row 315, decision 137): the dry run of `fs-test hold` on the G5, which has no
# XenosGPU. Run from a folder holding XenosGPU/ and libxenos/ (a copy of the branch): it builds fs-test-fake, fs-test.c
# with fake-fs-hold.c in place of libxenos/xenos_client.c, and runs each case with the program's output through a pipe
# that stamps each line with its time (as platform's pb-panic.sh does over ssh -n), then checks the exit code, the HOLD
# line, the calls the fake saw (one present only; a detach after every attach), and, in the case "ok" with the row's
# own words `hold 20`, the times: the HOLD line within 1 s of the start and the end at least 19.9 s after it (the
# stamps are the reader's, a pipe's delay after each print), and
# platform's own test (grep ' HOLD 0x0f800000$'). Nothing of it goes to the Xbox. Prints "fs-hold-dry: PASS" or FAIL.
set -u; export LC_ALL=C
[ -f XenosGPU/test/fs-test.c ] && [ -f libxenos/xenos_2d.c ] || { echo "fs-hold-dry: run it from the copy's top folder"; exit 2; }
gcc -arch ppc -mlong-double-64 -static-libgcc -mmacosx-version-min=10.4 -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
  -std=gnu99 -Wall -Wextra -O2 -I libxenos -I XenosGPU/src -I XenosGPU/test -o fs-test-fake XenosGPU/test/fs-test.c \
  XenosGPU/test/fake-fs-hold.c XenosGPU/src/XenosCommandCheck.c libxenos/xenos_2d.c libxenos/xenos_2d_probe.c \
  libxenos/xenos_cmd.c libxenos/xenos_state.c libxenos/xenos_shader.c libxenos/xenos_vertex_tests.c libxenos/xenos_bands.c \
  -framework IOKit -framework CoreFoundation 2>&1 | grep 'fs-test.c\|fake-fs-hold.c\|fs-hold.h\|error'
[ -x fs-test-fake ] || { echo "fs-hold-dry: the fake did not build"; exit 1; }
fails=0; n=0
stamp() { perl -MTime::HiRes=time -ne 'BEGIN { $| = 1 } printf "%.3f %s", time, $_'; }
# case NAME EXPECTED_EXIT HOLD(yes|no|ADDRESS) PATTERN ENV... -- ARGS...
case_() {
  local name=$1 want=$2 hold=$3 pat=$4; shift 4
  local envs=(); while [ "$1" != -- ]; do envs+=("$1"); shift; done; shift
  local out=dry-$name.out err=dry-$name.err start code ok=1 why=""
  start=$(perl -MTime::HiRes=time -e 'printf "%.3f", time')
  env "${envs[@]}" ./fs-test-fake "$@" 2> "$err" | stamp > "$out"; code=${PIPESTATUS[0]}
  [ "$code" = "$want" ] || { ok=0; why="$why exit $code, not $want;"; }
  case $hold in
    no) ! grep -q 'HOLD 0x' "$out" || { ok=0; why="$why a HOLD line;"; };;
    yes) grep -q ' HOLD 0x0f800000$' "$out" || { ok=0; why="$why no line ' HOLD 0x0f800000';"; };;
    *) grep -q " HOLD $hold\$" "$out" && ! grep -q ' HOLD 0x0f800000$' "$out" || { ok=0; why="$why not HOLD $hold alone;"; };;
  esac
  [ -z "$pat" ] || grep -q -- "$pat" "$out" || { ok=0; why="$why no '$pat';"; }
  local presents attaches detaches
  presents=$(grep -c ' present ' "$err"); attaches=$(grep -c ' attach ' "$err"); detaches=$(grep -c ' detach ' "$err")
  [ "$presents" -le 1 ] || { ok=0; why="$why $presents presents;"; }
  [ "$attaches" = "$detaches" ] || { ok=0; why="$why $attaches attaches, $detaches detaches;"; }
  if [ "$name" = ok ]; then
    local th te
    th=$(awk '/ HOLD 0x0f800000$/ { print $1; exit }' "$out"); te=$(awk 'END { print $1 }' "$out")
    awk -v s="$start" -v h="$th" -v e="$te" 'BEGIN { exit !(h != "" && h - s < 1.0 && e - h >= 19.9) }' ||
      { ok=0; why="$why times: start $start, HOLD $th, end $te;"; }
    why="$why the HOLD line $(awk -v s="$start" -v h="$th" 'BEGIN { printf "%.2f", h - s }') s after the start, the end $(awk -v h="$th" -v e="$te" 'BEGIN { printf "%.2f", e - h }') s after it;"
    [ "$presents" = 1 ] || { ok=0; why="$why not one present;"; }
  fi
  n=$((n + 1))
  if [ $ok = 1 ]; then echo "  ok:   $name: exit $code, presents $presents, attaches $attaches, detaches $detaches;$why"
  else echo "  FAIL: $name:$why"; fails=$((fails + 1)); sed 's/^/        /' "$out"; fi
}
case_ ok          0 yes          'fs-test hold: PASS'                          FAKE_CASE=ok -- hold 20
case_ presentfail 1 no           'NOT SHOWN'                                   FAKE_CASE=presentfail -- hold 3
case_ status1     1 no           'NOT SHOWN'                                   FAKE_CASE=status1 -- hold 3
case_ samenext    1 no           'NOT SHOWN'                                   FAKE_CASE=samenext -- hold 3
case_ other       0 0x1f800000   'fs-test hold: PASS'                          FAKE_CASE=other -- hold 2
case_ busy        2 no           'the screen surface is not free'              FAKE_CASE=busy -- hold 20
case_ attachfail  1 no           'hold: attach 0xe00002e2'                     FAKE_CASE=attachfail -- hold 20
case_ submitfail  1 no           'hold: submit 0xe00002c2'                     FAKE_CASE=submitfail -- hold 20
case_ lost        1 yes          'first not 2 after'                           FAKE_CASE=lost -- hold 6
case_ nodesk      1 yes          'the desktop back after -1000.0 ms'           FAKE_CASE=nodesk -- hold 2
case_ watchdog3s  2 no           'longer than the watchdog'                    FAKE_WATCHDOG=3000 -- hold 20
case_ nowatchdog  2 no           'longer than the watchdog'                    FAKE_WATCHDOG=absent -- hold 20
case_ hold24      2 no           'longer than the watchdog'                    FAKE_WATCHDOG=25000 -- hold 24
case_ notroot     2 no           'needs root'                                  FAKE_UID=501 -- hold 20
case_ nokey       2 no           'XenosGPUFullScreenTest is not true'          FAKE_NOKEY=1 -- hold 20
case_ noseconds   2 no           '1 to 60 seconds'                             FAKE_CASE=ok -- hold
case_ zero        2 no           '1 to 60 seconds'                             FAKE_CASE=ok -- hold 0
case_ sixtyone    2 no           '1 to 60 seconds'                             FAKE_WATCHDOG=30000 -- hold 61
case_ letters     2 no           '1 to 60 seconds'                             FAKE_CASE=ok -- hold abc
case_ usage       2 no           'hold SECONDS'                                FAKE_CASE=ok -- bogus
echo "fs-hold-dry: $n cases, $fails failures: $([ $fails = 0 ] && echo PASS || echo FAIL)"
[ $fails = 0 ]
