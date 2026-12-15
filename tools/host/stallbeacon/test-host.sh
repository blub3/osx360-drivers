#!/bin/bash
# test-host.sh (platform, 2026-12-15): the host tests of stallbeacon, stall-recv.py and stall-beacon.sh.
# No Xbox and no G5: the sender is built with its fake machine layer (SB_FAKE), the control script runs
# behind a fake ssh, a fake scp and a fake desk.
# Use: test-host.sh WORKDIR   (a folder that does not exist yet; the test makes it and removes nothing)
set -u; export LC_ALL=C
B=$(cd "$(dirname "$0")" && pwd); T=${1:?usage: test-host.sh WORKDIR}
[ -e "$T" ] && { echo "$T exists already: name a new folder"; exit 2; }
mkdir -p "$T" || exit 2; T=$(cd "$T" && pwd)
pass=0; fail=0
ok() { pass=$((pass + 1)); echo "PASS $*"; }
no() { fail=$((fail + 1)); echo "FAIL $*"; }
check() { local name=$1; shift; if "$@" > /dev/null 2>&1; then ok "$name"; else no "$name"; fi; }
has() { grep -q -- "$2" "$1"; }
hasnt() { ! grep -q -- "$2" "$1"; }
FB=$T/stallbeacon-fake; RECV="python3 $B/stall-recv.py"

# ---- 1. build, with every warning an error -------------------------------------------------------
gcc -std=gnu99 -O2 -Wall -Wextra -Werror -pthread -o "$FB" "$B/stallbeacon.c" 2> "$T/build.err" \
  && ok "1 build (fake layer, -Wall -Wextra -Werror)" || { no "1 build: $(head -3 "$T/build.err")"; exit 1; }

# ---- 2. the kernel message ring reader --------------------------------------------------------------
cat > "$T/ring-test.c" <<'EOC'
#include <stdio.h>
#include <string.h>
int sb_ring_new(const char *ring, int size, int last, int bufx, char *out, int max, int *lost);
static int bad;
static void t(const char *name, int got_n, int want_n, int got_lost, int want_lost, const char *got, const char *want) {
  int okk = got_n == want_n && got_lost == want_lost && (want_n <= 0 || !memcmp(got, want, (size_t)want_n));
  if (!okk) { bad++; printf("ring case '%s': n %d (want %d) lost %d (want %d)\n", name, got_n, want_n, got_lost, want_lost); }
}
int main(void) {
  char ring[10]; memcpy(ring, "0123456789", 10); char out[16]; int lost, n;
  n = sb_ring_new(ring, 10, 3, 3, out, 16, &lost);  t("nothing new", n, 0, lost, 0, out, "");
  n = sb_ring_new(ring, 10, 2, 6, out, 16, &lost);  t("plain", n, 4, lost, 0, out, "2345");
  n = sb_ring_new(ring, 10, 8, 3, out, 16, &lost);  t("wrap", n, 5, lost, 0, out, "89012");
  n = sb_ring_new(ring, 10, 4, 3, out, 16, &lost);  t("nearly full turn", n, 9, lost, 0, out, "456789012");
  n = sb_ring_new(ring, 10, 8, 6, out, 4, &lost);   t("more than fits: newest kept", n, 4, lost, 4, out, "2345");
  n = sb_ring_new(ring, 10, 9, 0, out, 16, &lost);  t("wrap at the last byte", n, 1, lost, 0, out, "9");
  n = sb_ring_new(ring, 10, 10, 3, out, 16, &lost); t("last out of range", n, -1, lost, 0, out, "");
  n = sb_ring_new(ring, 10, 3, 12, out, 16, &lost); t("bufx out of range", n, -1, lost, 0, out, "");
  n = sb_ring_new(ring, 0, 0, 0, out, 16, &lost);   t("no ring", n, -1, lost, 0, out, "");
  printf("ring cases failed: %d\n", bad); return bad != 0;
}
EOC
gcc -std=gnu99 -O2 -Wall -Wextra -Werror -pthread -Dmain=sb_main -c -o "$T/sb.o" "$B/stallbeacon.c" \
  && gcc -std=gnu99 -Wall -Werror -c -o "$T/rt.o" "$T/ring-test.c" \
  && gcc -pthread -o "$T/ring-test" "$T/rt.o" "$T/sb.o" && "$T/ring-test" > "$T/ring.out" 2>&1 \
  && ok "2 kernel ring reader: 9 cases" || no "2 kernel ring reader: $(tr '\n' ' ' < "$T/ring.out" 2> /dev/null)"

# run NAME FAKE TICKS [receiver options...]: sender to stdout, receiver from stdin, 200 ms lines
run() {
  local name=$1 fake=$2 ticks=$3; shift 3
  ( SB_FAKE=$fake "$FB" -o -i 200ms -f "$T/$name.probe" -F 300ms -J 1 -k -n "$ticks"; echo $? > "$T/$name.rc" ) \
    | $RECV "$T/$name" --stdin --no-ping "$@" > "$T/$name.out" 2>&1
}

# ---- 3. a plain run --------------------------------------------------------------------------------
run plain "" 10
check "3a plain: START, 10 lines, END, exit 0" test "$(grep -c ' SB1 n=' "$T/plain/beacon.log")/$(grep -c ' SB1 START ' "$T/plain/beacon.log")/$(grep -c ' SB1 END n=10 reason=ticks0' "$T/plain/beacon.log")/$(cat "$T/plain.rc")" = 10/1/1/0
check "3b plain: no condition begun" hasnt "$T/plain/alerts.log" ' BEGIN '
check "3c plain: the probe file is removed" test ! -e "$T/plain.probe"
check "3d plain: lines under 480 bytes and with all fields" test "$(grep ' SB1 n=' "$T/plain/beacon.log" | tail -n +3 | awk 'length($0) < 480 && / vm=[0-9]/ && / ct=[0-9]/ && / sm=[0-9]/ && / fs=[0-9]/ && / ff=[0-9]/ && / load=/ && / pc=/ && / np=/ && / dk=[0-9]/ && / ki=[0-9]/' | wc -l)" = 8

# ---- 4. the six stall pictures ---------------------------------------------------------------------
run fsync "fsync_block=1" 20 --inflight-s 1.5
check "4a fsync never returns: FSYNC or FULLFSYNC begins, the line goes on" test "$(grep -cE ' BEGIN (FSYNC|FULLFSYNC) ' "$T/fsync/alerts.log")/$(grep -c ' SB1 n=' "$T/fsync/beacon.log")" = 1/20
check "4b fsync never returns: exit 3 and the probe file stays" test "$(cat "$T/fsync.rc")/$(ls "$T/fsync.probe" 2> /dev/null | wc -l)" = 3/1
run procs "procs_block=1" 20 --stuck-s 1.5
check "4c process scan never returns: SAMPLER names the step 'procs', the line goes on" test "$(grep -c "BEGIN SAMPLER in step 'procs'" "$T/procs/alerts.log")/$(grep -c ' SB1 n=' "$T/procs/beacon.log")" = 1/20
run cpu "cpu_stop=1" 16
check "4d a processor stops: TICKS and PROCESSOR1 begin, no other processor named" test "$(grep -c ' BEGIN TICKS' "$T/cpu/alerts.log")/$(grep -c ' BEGIN PROCESSOR1 ' "$T/cpu/alerts.log")/$(grep -c ' BEGIN PROCESSOR[02] ' "$T/cpu/alerts.log")" = 1/1/0
run mem "mem_drop=1" 16 --low-pages 30000
check "4e memory falls: MEMORY begins" has "$T/mem/alerts.log" ' BEGIN MEMORY '
run disk "disk_stop=0" 16 --wstop-s 1.5
check "4f the disk completes no write: WSTOP begins" has "$T/disk/alerts.log" ' BEGIN WSTOP '
run kmsg "kmsg=1" 12
check "4g kernel lines: two arrive, in order" test "$(grep -c . "$T/kmsg/kernel.log")/$(head -1 "$T/kmsg/kernel.log" | grep -c 'k=0 ')" = 2/1

# ---- 5. UDP, a silent sender, signals ----------------------------------------------------------------
P=${TEST_PORT:-47311}
$RECV "$T/udp" --port "$P" --bind 127.0.0.1 --for 16 --silence-extra 0.4 --ping-every 1 > "$T/udp.out" 2>&1 &
rp=$!; sleep 0.6
"$FB" -d 127.0.0.1 -p "$P" -i 200ms -f "$T/udp.probe" -F 300ms -J 1 -k -P "$T/udp.pid" & sp=$!
sleep 2; kill -STOP $sp; sleep 3; kill -CONT $sp; sleep 1.5
kill -USR1 $sp; sleep 2.5; kill -USR2 $sp; sleep 1.5
kill -TERM $sp; wait $sp; src=$?; wait $rp
check "5a silent sender: SILENT begins, the ping answers, SILENT ends" test "$(grep -c ' BEGIN SILENT' "$T/udp/alerts.log")/$(grep -c 'SILENT for .*ping answers' "$T/udp/alerts.log" | awk '{ print ($1 > 0) }')/$(grep -c ' END SILENT after' "$T/udp/alerts.log")" = 1/1/1
check "5b after the stop the tick reports itself late" has "$T/udp/alerts.log" ' BEGIN LATE '
check "5c hold: lines with hold=1, the probe rests, no condition from it" test "$(grep -c ' hold=1 ' "$T/udp/beacon.log" | awk '{ print ($1 >= 8) }')/$(awk '/BEGIN LATE/ { seen = 1 } seen && / BEGIN (FSYNC|SAMPLER|WSTOP|SLOWFSYNC)/' "$T/udp/alerts.log" | wc -l)" = 1/0
check "5d SIGTERM: END line, exit 0, pid file and probe file removed" test "$(grep -c ' SB1 END .*reason=signal15' "$T/udp/beacon.log")/$src/$(ls "$T/udp.pid" "$T/udp.probe" 2> /dev/null | wc -l)" = 1/0/0
check "5e no line lost on the loopback" hasnt "$T/udp/alerts.log" ' LOST '
check "5f no address in the receiver's files" test "$(cat "$T"/udp/* | grep -c '127\.0\.0\.1')" = 0

# ---- 6. the receiver alone: lost lines, a hardware address in a kernel line ---------------------------
{ echo "SB1 START pid=1 interval_ms=5000 ncpu=3 hz=100 page=4096 boot=1 probe=off fsync_ms=0 full_ms=0 kmem=1 locked=1 lockfail=0 threads=10"
  echo "SB1 n=0 t=1.000 up=5 late=0 vm=20000/1/20000/9000 pg=1/1 ct=0/0 sm=1:0.1:idle:0.1 fs=off ff=off pe=0 se=0 hold=0 | load=0.10,0.10,0.10"
  echo "SB1 n=1 t=6.000 up=10 late=0 vm=20000/1/20000/9000 pg=1/1 ct=1500/9 sm=2:0.1:idle:0.1 fs=off ff=off pe=0 se=0 hold=0 | load=0.10,0.10,0.10"
  echo "SB1 n=5 t=26.000 up=30 late=0 vm=20000/1/20000/9000 pg=1/1 ct=1500/9 sm=6:0.1:idle:0.1 fs=off ff=off pe=0 se=0 hold=0 | load=0.10,0.10,0.10"
  echo "SB1 K k=0 Ethernet address 00:11:22:aa:bb:cc and 00-11-22-AA-BB-CC, time 12:34:56"
  echo "SB1 K k=1 exec of /Users/somebody/bin/tool failed; /Users/somebody: ok"
  echo "SB1 END n=6 reason=signal15"; } | $RECV "$T/craft" --stdin --no-ping > "$T/craft.out" 2>&1
check "6a lost lines are counted" has "$T/craft/alerts.log" 'LOST n=2..4 (3 lines)'
check "6b a hardware address is replaced in every file, a clock time is not" test "$(cat "$T"/craft/* | grep -ci '00.11.22.aa.bb.cc')/$(grep -c '(hw-address) and (hw-address), time 12:34:56' "$T/craft/kernel.log")" = 0/1
check "6c a home folder's name is replaced in every file" test "$(cat "$T"/craft/* | grep -c somebody)/$(grep -c '/Users/(user)/bin/tool failed; /Users/(user): ok' "$T/craft/kernel.log")" = 0/1
printf '#!/bin/bash\necho "$*" >> "%s"\n' "$T/notes.txt" > "$T/note-cmd"; chmod 755 "$T/note-cmd"
{ echo "SB1 START pid=1 interval_ms=5000 ncpu=3 hz=100 page=4096 boot=1 probe=on fsync_ms=10000 full_ms=60000 kmem=1 locked=1 lockfail=0 threads=11"
  for k in 0 1 2 3 4; do pe=0; [ $k = 1 ] || [ $k = 3 ] && pe=5
    echo "SB1 n=$k t=$((k * 5)).000 up=$((k * 5)) late=0 vm=20000/1/20000/9000 pg=1/1 ct=1500/9 sm=$((k + 1)):0.1:idle:0.1 fs=1:1.0:1.0:0.0 ff=0:0.0:-:0.0 pe=$pe se=0 hold=0 | load=0.10,0.10,0.10"; done
  echo "SB1 END n=5 reason=signal15"; } | $RECV "$T/noted" --stdin --no-ping --note-cmd "$T/note-cmd platform" > "$T/noted.out" 2>&1
check "6d an alarm is noted once (the same alarm again within the gap is not), with the receiver's words" test "$(grep -c 'BEGIN PROBE' "$T/noted/alerts.log")/$(grep -c . "$T/notes.txt")/$(grep -c '^platform ALARM stallbeacon: PROBE errno 5' "$T/notes.txt")" = 2/1/1

# ---- 7. the control script behind a fake ssh, a fake scp and a fake desk -------------------------------
F=$T/fake; mkdir -p "$F/bin" "$F/home" "$F/tmp"
cat > "$F/ssh" <<'EOS'
#!/bin/bash
# fake ssh: every call is logged; the command runs here with a sandbox home and fake sudo, md5 and top
echo "ssh $*" >> "$FAKE_LOG"
[ "$1" = -G ] && { echo "hostname 127.0.0.1"; exit 0; }
n=0; while [ $# -gt 0 ]; do case $1 in -o) shift 2;; -n) n=1; shift;; -*) shift;; *) break;; esac; done
[ $n = 1 ] || { echo "fake ssh: a command without -n" >&2; exit 98; }
shift
# As sshd does, the call returns only when nothing started by the command holds its output any more.
{ { cd "$FAKE_HOME" && HOME=$FAKE_HOME PATH=$FAKE_BIN:$PATH bash -c "$*" < /dev/null 2>&1 1>&3 3>&- | cat >&2 3>&-; exit ${PIPESTATUS[0]}; } 3>&1; } | cat
exit ${PIPESTATUS[0]}
EOS
cat > "$F/scp" <<'EOS'
#!/bin/bash
# fake scp: logged; copies the next-to-last argument to the sandbox home
echo "scp $*" >> "$FAKE_LOG"
while [ $# -gt 2 ]; do case $1 in -o) shift 2;; *) shift;; esac; done
cp "$1" "$FAKE_HOME/${2#*:}"
EOS
cat > "$F/desk" <<'EOS'
#!/bin/bash
# fake desk: FAKE_HOLDER holds it (empty: free), FAKE_QUIET is its quiet word
case $1 in
  check) [ -n "$FAKE_HOLDER" ] && [ "$2" = "$FAKE_HOLDER" ];;
  status) [ -n "$FAKE_HOLDER" ] && printf '  thread=%s\n  quiet=%s\n' "$FAKE_HOLDER" "$FAKE_QUIET" || echo "The Xbox is free.";;
esac
EOS
printf '#!/bin/bash\nexec "$@"\n' > "$F/bin/sudo"
printf '#!/bin/bash\n# fake sh: bash, as on Tiger (it keeps a shell for a background list, where dash would not)\nexec bash "$@"\n' > "$F/bin/sh"
printf '#!/bin/bash\n# fake ps: as on Tiger, exit 0 also when the process does not exist\n%s "$@"\nexit 0\n' "$(command -v ps)" > "$F/bin/ps"
printf '#!/bin/bash\n[ "$1" = -q ] && shift\nmd5sum < "$1" | cut -c1-32\n' > "$F/bin/md5"
cat > "$F/bin/top" <<'EOS'
#!/bin/bash
# fake top: the beacon's row with its real thread count
p=$(cat "$FAKE_TMP/osx360-platform-stallbeacon.pid" 2> /dev/null)
echo "PID COMMAND %CPU TIME #TH #PRTS"
echo "$p stallbeacon 0.0% 0:00.01 $(awk '/^Threads:/ { print $2 }' /proc/$p/status 2> /dev/null) 20 32"
EOS
chmod 755 "$F/ssh" "$F/scp" "$F/desk" "$F/bin/"*
export FAKE_LOG=$F/calls.log FAKE_HOME=$F/home FAKE_BIN=$F/bin FAKE_TMP=$F/tmp FAKE_HOLDER="" FAKE_QUIET=no
sb() { SSH=$F/ssh SCP=$F/scp DESK=$F/desk BIN=$FB RTMP=$F/tmp PORT=${TEST_PORT2:-47312} INTERVAL=1 FSYNC=1 FULL=3 bash "$B/stall-beacon.sh" "$@"; }
calls() { grep -c . "$FAKE_LOG" 2> /dev/null || true; }
O=$F/out
: > "$FAKE_LOG"
for c in start stop status; do sb --dry $c "$O" > "$F/dry-$c.out" 2>&1; done
for c in hold resume pause cont; do sb --dry $c > "$F/dry-$c.out" 2>&1; done
check "7a --dry of the seven commands: 0 calls of ssh or scp, the commands printed" test "$(calls)/$(cat "$F"/dry-*.out | grep -c '^DRY xbox:' | awk '{ print ($1 >= 8) }')" = 0/1
: > "$FAKE_LOG"; sb start "$O" > "$F/noclaim.out" 2>&1; r1=$?; sb stop "$O" >> "$F/noclaim.out" 2>&1; r2=$?; sb hold >> "$F/noclaim.out" 2>&1; r3=$?
check "7b without the claim: start, stop and hold refuse (exit 3), 0 calls" test "$r1/$r2/$r3/$(calls)/$(grep -c '^REFUSED' "$F/noclaim.out")" = 3/3/3/0/3
: > "$FAKE_LOG"; FAKE_HOLDER=gpu FAKE_QUIET=yes sb status "$O" > "$F/quiet.out" 2>&1; r1=$?
check "7c another thread's quiet claim: status refuses, 0 calls" test "$r1/$(calls)" = 3/0
export FAKE_HOLDER=platform
BIN_MD5=00000000000000000000000000000000 sb start "$O" > "$F/md5.out" 2>&1; r1=$?
check "7d a program with another MD5 is refused before any call" test "$r1/$(calls)/$(grep -c '^STOP: the program is' "$F/md5.out")" = 1/0/1
sb start "$O" > "$F/start.out" 2>&1; r1=$?
check "7e start under the claim: PASS, the program copied by MD5, the lines arrive" test "$r1/$(grep -c 'PASS start' "$F/start.out")/$(md5sum < "$F/home/osx360-platform/stallbeacon/stallbeacon" | cut -c1-32)" = "0/1/$(md5sum < "$FB" | cut -c1-32)"
sb start "$O" > "$F/start2.out" 2>&1; r1=$?
check "7f a second start refuses: already running" test "$r1/$(grep -c 'already running on the Xbox' "$F/start2.out")" = 1/1
sleep 3; FAKE_HOLDER=gpu FAKE_QUIET=no sb status "$O" > "$F/status.out" 2>&1; r1=$?
check "7g status as a look (another holder, not quiet): the process and the counts" test "$r1/$(grep -c 'beacon: pid [0-9]* cpu' "$F/status.out")/$(grep -c '^lines=[0-9]' "$F/status.out")" = 0/1/1
sb hold > "$F/hold.out" 2>&1; sleep 3; h=$(tail -1 "$O/beacon.log" | grep -c ' hold=1 '); sb resume >> "$F/hold.out" 2>&1; sleep 3
check "7h hold and resume reach the program" test "$h/$(tail -1 "$O/beacon.log" | grep -c ' hold=0 ')/$(grep -c ': ok' "$F/hold.out")" = 1/1/2
sb stop "$O" > "$F/stop.out" 2>&1; r1=$?
check "7i stop: PASS, END line, nothing left on the fake Xbox, the receiver gone" test "$r1/$(grep -c 'PASS stop' "$F/stop.out")/$(ls "$F/tmp" | wc -l)/$(ls "$O/receiver.pid" 2> /dev/null | wc -l)" = 0/1/0/0
check "7j the run's files hold no address" test "$(cat "$O"/* "$F"/*.out | grep -c '127\.0\.0\.1')" = 0
sb stop "$O" > "$F/stop2.out" 2>&1; r1=$?
check "7k a stop with nothing running says so and fails" test "$r1/$(grep -c 'not-running' "$F/stop2.out")" = 1/1

# ---- 8. the console test's script behind the same fakes, with short times ---------------------------------
ct() { SSH=$F/ssh SCP=$F/scp DESK=$F/desk BIN=$FB RTMP=$F/tmp PORT=${TEST_PORT2:-47312} INTERVAL=1 FSYNC=1 FULL=3 KMEM_NOTE=kmem=on LOGFILE=$FB \
       FIRST_S=3 IDLE_S=8 HOLD_S=6 PAUSE_S=8 SETTLE_S=6 PASSIVE_S=6 bash "$B/console-test.sh" "$@"; }
: > "$FAKE_LOG"; ct --dry "$F/ct-dry" > "$F/ct-dry.out" 2>&1
check "8a console-test --dry: 0 calls, the eleven steps printed" test "$(calls)/$(grep -c '^DRY xbox:' "$F/ct-dry.out" | awk '{ print ($1 >= 11) }')" = 0/1
export FAKE_HOLDER=""; : > "$FAKE_LOG"; ct "$F/ct-noclaim" > "$F/ct-noclaim.out" 2>&1; r1=$?
check "8b console-test without the claim: ends at the start, 0 calls" test "$r1/$(calls)/$(grep -c 'FAIL C1 the start' "$F/ct-noclaim.out")" = 1/0/1
export FAKE_HOLDER=platform; ct "$F/ct" > "$F/ct.out" 2>&1; r1=$?
check "8c console-test under the claim: 9 PASS, 0 FAIL (the passive mode among them), nothing left" test "$r1/$(grep -c 'END console-test: 9 PASS, 0 FAIL' "$F/ct.out")/$(ls "$F/tmp" | wc -l)" = 0/1/0
[ "$r1" = 0 ] || grep -E 'FAIL|summary' "$F/ct.out" | cut -c1-300

echo "host tests: $pass passed, $fail failed"
[ $fail = 0 ]
