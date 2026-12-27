#!/bin/bash
# run-dry-soak.sh OUTDIR (platform, 2026-12-27): the dry run of l3v-soak.sh (queue row 226) behind this folder's
# fakes, with the REAL runner (smp6r-run.sh, frozen by the soak), storm-av.sh and fork-storm.sh running on this PC in
# a fake Xbox home; fakes for the recorder, the KW reader, cgbench and avmig (the latter printing the G5's reference
# from 7aa788b), ping, and a fake ssh that can stand for a hung Xbox. The night is scaled: 2 min of main watch,
# looks every 30 s, SC-1 every 3 s, base 5 s, a hang after 20 s, a heartbeat gap limit of 15 s. The cases run side
# by side (about 4 min); each plants one event at a time after the start and must end with the exit code and the
# failed criteria named. OUTDIR outside the repository.
set -u; export LC_ALL=C
D=$(cd "$(dirname "$0")" && pwd); L3V=$(cd "$D/.." && pwd); O=${1:?usage: run-dry-soak.sh OUTDIR}
case $(cd "$O" 2>/dev/null && pwd || echo "$O") in "$(cd "$D/../../../.." && pwd)"*) echo "OUTDIR inside the repository"; exit 2;; esac
mkdir -p "$O"; P=$O/summary.txt; : > "$P"
export PATH=$D/bin:$PATH SSH=$D/bin/ssh-soak SCP=$D/bin/scp DESK=$D/desk.sh HEALTH=$D/health.sh DRY_CLAIM=1
export G5_CGBENCH=fake/cgbench G5_AVMIG=fake/avmig LOOK_S=30 SC1_S=3 BASE_S=5 MIN_WATCH_S=60 HANG_S=20 HB_GAP_MAX=15
git -C "$L3V" show 7aa788b:altivec/avmig/reference/g5-t6-n20000.txt > "$O/avmig-ref.txt" || exit 2
# the fake G5 binaries (one pair for all cases; their MD5s are the ones the soak wants)
mkdir -p "$O/g5"
cat > "$O/g5/cgbench" <<'EOS'
#!/bin/bash
/bin/sleep 2; echo "cgbench: 640x480 ARGB, timebase 49875000 Hz, $1 rounds; ms per round"
for k in fills strokes images text; do echo "cgbench: $k 150.0 100.0 102.0 98.0 101.0"; done
EOS
cat > "$O/g5/avmig" <<EOS
#!/bin/bash
/bin/sleep 3
if [ -f "\$DRYCASE/avmig-bad" ]; then grep -v '^E' "$O/avmig-ref.txt"; printf 'S\t3.00 s\t40000 iterations/s\n'
  printf 'E\t1\tmismatches 2 (registers 2, vscr 0) in 120000 iterations\n'; exit 1; fi
cat "$O/avmig-ref.txt" | sed '\$d'; printf 'S\t3.00 s\t40000 iterations/s\n'; tail -1 "$O/avmig-ref.txt"
EOS
chmod +x "$O/g5/cgbench" "$O/g5/avmig"
export WANT_CGBENCH=$(md5sum < "$O/g5/cgbench" | cut -c1-32) WANT_AVMIG=$(md5sum < "$O/g5/avmig" | cut -c1-32)
# soakcase NAME WANT_EXIT WANT_FAILED AT EVENT [ENV...] [-- FAULT...]: a fresh case, the soak in the background,
# the counters stepped every 5 s (the emulator at work), EVENT at AT s after the main watch began; then checks
soakcase() {
  [ -n "${ONLY:-}" ] && [[ " $ONLY " != *" $1 "* ]] && return   # ONLY='pass hang': those cases alone
  local n=$1 we=$2 wf=$3 at=$4 ev=$5; shift 5; local env=() fl=()
  while [ $# -gt 0 ] && [ "$1" != -- ]; do env+=("$1"); shift; done; [ $# -gt 0 ] && shift; fl=("$@")
  local C=$O/$n; rm -rf "$C"; mkdir -p "$C/g5"; cp "$O/g5/cgbench" "$O/g5/avmig" "$C/g5/"
  python3 -I "$D/make-case.py" "$C" "${fl[@]}"
  ( export DRYCASE=$C; t0=$(date +%s)
    ( while [ ! -f "$C/done" ]; do python3 -I "$D/make-case.py" "$C" step soak; /bin/sleep 5; done ) &
    sp=$!
    ( while [ ! -f "$C/done" ] && ! grep -q 'RUNNING at' "$C/out/run.log" 2>/dev/null; do /bin/sleep 1; done
      [ "$ev" = - ] && exit 0; /bin/sleep "$at"; echo "$(date +%s) EVENT $ev" >> "$C/events.txt"
      case $ev in
        dead) : > "$C/dead";;
        blip) : > "$C/dead"; /bin/sleep 25; rm -f "$C/dead";;
        smcsilent) : > "$C/smc-silent";;
        avmigbad) : > "$C/avmig-bad";;
        endnow) touch "$C/out/.endnow";;
        *) python3 -I "$D/make-case.py" "$C" add $ev;;
      esac ) &
    env OWNER_WORDS="dry run (no owner's words: fakes only)" "${env[@]}" bash "$L3V/l3v-soak.sh" "$C/out" +2 > "$C/soak.txt" 2>&1
    echo $? > "$C/soak.exit"; : > "$C/done"; : > "$C/stopdry"; wait $sp 2>/dev/null
    # tidy this case's processes on this PC (a hang case leaves its loads running, as the Xbox would)
    touch "$C/home/osx360-platform/smp6r/stopnow" 2>/dev/null
    kill $(cat "$C/home/osx360-platform/smp6r/storm.pids" 2>/dev/null) 2>/dev/null
    /bin/sleep 8; DRYCASE=$C "$D/fakebin/killall" cgbench avmig 2>/dev/null
    judge "$n" "$we" "$wf" ) &
}
judge() {
  local n=$1 we=$2 wf=$3 C=$O/$1 e got r=ok why=
  e=$(cat "$C/soak.exit"); got=$(grep '^RESULT' "$C/out/verdict.txt" 2>/dev/null | sed -n 's/.*failed: //p' | tr -d ') ')
  [ -z "$got" ] && got=-; [ -f "$C/out/verdict.txt" ] || got=none
  [ "$e" = "$we" ] && [ "$got" = "$wf" ] || { r=WRONG; why="exit $e (want $we), failed $got (want $wf)"; }
  case $n in
    pass) grep -q '\[kill\] left 0 0$' "$C/out/soak.log" || { r=WRONG; why="$why; loads not all gone"; }
          grep -q 'ANNOUNCED' "$C/desk-notes.txt" && grep -q 'soak END' "$C/desk-notes.txt" || { r=WRONG; why="$why; desk notes"; };;
    mismatch|hot|warm|smcsilent|illegal|crash|avmigbad)
          grep -q ' STOP: ' "$C/out/soak.log" && grep -q '\[kill\] left 0 0$' "$C/out/soak.log" && grep -q 'END NOW' "$C/out/run.log" \
            || { r=WRONG; why="$why; no STOP, loads left or no END NOW"; };;
    hang) local tx last; tx=$(stat -c %Y "$C/out/exit.code" 2>/dev/null || echo 0)
          last=$(grep ' SOAK$' "$C/ssh.log" | tail -1 | cut -d' ' -f1)
          grep -q 'soak HANG' "$C/desk-notes.txt" && [ "${last:-0}" -le "$tx" ] && grep -q 'STOP: no heartbeat' "$C/out/run.log" \
            || { r=WRONG; why="$why; hang: note, or a soak call after the runner's stop (last $last, exit.code $tx)"; };;
    noclaim|nowords) [ ! -s "$C/ssh.log" ] || { r=WRONG; why="$why; Xbox or G5 calls made"; };;
    md5) ! grep -q 'xbox' "$C/ssh.log" 2>/dev/null || { r=WRONG; why="$why; Xbox calls made"; };;
    b1|earlier) [ ! -f "$C/out/run.log" ] && grep -q 'check failed' "$C/desk-notes.txt" || { r=WRONG; why="$why; started, or no note"; };;
  esac
  printf '%-6s %-10s exit %s, failed %s%s\n' "$r" "$n" "$e" "$got" "${why:+  <- $why}" >> "$P"
}
# refusals before any call
soakcase noclaim 3 none 0 - DRY_CLAIM=0
soakcase nowords 2 none 0 - OWNER_WORDS=
soakcase md5 2 none 0 - WANT_AVMIG=00000000000000000000000000000000
# start checks that fail: nothing started
soakcase b1 2 none 0 - -- vec0
soakcase earlier 2 none 0 - -- earlier
# the night as it should be, and the lead's early end
soakcase pass 0 - 0 -
soakcase endnow 1 N1 40 endnow
# breaks during the night: STOP, the loads killed, the run ends as at its end
soakcase mismatch 1 N1,N2 40 mismatch
soakcase hot 1 N1,N2,N3 40 hot
soakcase warm 1 N1,N3 40 warm
soakcase smcsilent 1 N1,N3 30 smcsilent
soakcase illegal 1 N1,N2 40 illegal
soakcase crash 1 N1,N2 40 crash
soakcase avmigbad 1 N1,N4 20 avmigbad
# a hang: the runner stops at 20 s without a heartbeat; the soak notes it and calls the Xbox no more
soakcase hang 3 none 40 dead
# a network blip of 25 s, the hang limit 90 s: the night runs on, N1 fails on the gap
soakcase blip 1 N1 40 blip HANG_S=90
wait
sort "$P" -o "$P"
bad=$(grep -vc '^ok' "$P")
echo "DRY RUN $([ "$bad" = 0 ] && echo PASS || echo "FAIL: $bad wrong") ($(grep -c '^ok' "$P") of $(wc -l < "$P") as designed)" | tee -a "$P"
cat "$P"; [ "$bad" = 0 ]
