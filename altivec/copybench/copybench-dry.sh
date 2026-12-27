#!/bin/bash
# copybench-dry.sh: copybench-run.sh xbox behind a fake ssh that sends "xbox" to the G5 and answers the state
# command with an Xbox-like state from a file; copybench runs in its quick form (-q).
# Nothing reaches the Xbox: the fake ssh refuses any call without the host "xbox".
#   CB_MD5=<md5> copybench-dry.sh SCRATCH_DIR
# Adapted from altivec/bench/bench-dry.sh (altivec/q3-bench).
set -u
here=$(cd "$(dirname "$0")" && pwd)
T=${1:?usage: CB_MD5=<md5> copybench-dry.sh SCRATCH_DIR}
: "${CB_MD5:?set CB_MD5}"
rm -rf "$T"; mkdir -p "$T/bin"
G5HOME=$(ssh -o IgnoreUnknown=UseKeychain g5 'echo $HOME')

state() {   # kernel_task %, WindowServer %, free pages; the layout is Tiger's own (12-14 21:50): a self line,
            # ps -axo pid,pcpu,ucomm; the look's own root sshd at 32.6 % must not count (the first try's stop)
  cat <<EOF
self 6447 6446 6444
Mon Dec 14 21:50:53 CET 2026
21:50  up 40 mins, 1 user, load averages: 0.01 0.20 0.21
hw.ncpu: 3
hw.availcpu = 3
hw.cpufrequency: 3200000000
Mach Virtual Memory Statistics: (page size of 4096 bytes)
Pages free:                    $3.
Pages active:                  16366.
Pages inactive:                20979.
Pages wired down:              10216.
"Translation faults":        2353736.
  PID %CPU UCOMM
 6444  32.6 sshd            
    0  $1 kernel_task     
  130  $2 WindowServer    
   89   0.7 lookupd         
 6448   0.6 ps              
 1204   0.3 python          
 6446   0.3 sshd            
 1206   0.2 python          
   39   0.0 syslogd         
   40   0.0 usbmuxd         
   42   0.0 configd         
EOF
}
state 30.0 3.0 22072 > "$T/state-ok"
state 30.0 25.0 22072 > "$T/state-busy"
state 2.0 1.0 5000 > "$T/state-nomem"

cat > "$T/bin/ssh" <<'EOF'
#!/bin/bash
echo "$*" >> "$FAKE_LOG"
args=(); seen=0
for a in "$@"; do
  if [ $seen = 0 ] && [ "$a" = xbox ]; then args+=(g5); seen=1; else args+=("$a"); fi
done
[ $seen = 1 ] || { echo "fake ssh: refused, no host xbox: $*" >&2; exit 255; }
case "$*" in
  *"ps -axc -o command"*) printf 'kernel_task\nWindowServer\nFinder\nDock\n%s' "${FAKE_PROC:-}"; exit 0 ;;
  *"vm_stat | head -6; ps -axo"*) cat "$FAKE_STATE"; exit 0 ;;
esac
exec /usr/bin/ssh "${args[@]}"
EOF
cat > "$T/bin/health-pass" <<'EOF'
#!/bin/bash
echo "stub health: $*" >> "$FAKE_LOG"; for a; do out=$a; done; echo "HEALTH PASS" > "$out"
EOF
chmod +x "$T/bin/"*
printf 'thread=altivec\nquiet=no\n' > "$T/holder-altivec"
printf 'thread=altivec\nquiet=yes\n' > "$T/holder-quiet"
printf 'thread=gpu\n' > "$T/holder-gpu"

run() {   # name, expected exit, then VAR=value pairs
  local name=$1 want=$2; shift 2
  export FAKE_LOG=$T/$name.ssh.log; : > "$FAKE_LOG"
  env SSH="$T/bin/ssh" WD="$G5HOME/osx360-build/altivec/copybench/dry-wd" HEALTH="$T/bin/health-pass" \
      HOLDER_FILE="$T/holder-altivec" FAKE_STATE="$T/state-ok" CB_ARGS="-q" COPYBENCH_GAME_PAT="second game" "$@" \
      bash "$T/copybench-run.sh" xbox "$T/$name" > /dev/null 2>&1
  local rc=$?
  echo "$name: exit $rc (want $want), ssh calls $(wc -l < "$FAKE_LOG"), copy: $(grep -c 'cat >' "$FAKE_LOG"), last: $(tail -1 "$T/$name/run.log")"
  [ "$rc" = "$want" ] || echo "$name: FAIL"
}
cp "$here/copybench-run.sh" "$T/copybench-run.sh"   # the frozen copy, as for the real run
run c1-pass 0
run c2-holder 1 HOLDER_FILE="$T/holder-gpu"
run c3-quiet 1 HOLDER_FILE="$T/holder-quiet"
run c4-saver 1 FAKE_PROC=ScreenSaverEngine
run c5-quake 1 FAKE_PROC=Quake3
run c6-game 1 FAKE_PROC="Second Game"
run c7-busy 1 FAKE_STATE="$T/state-busy"
run c8-nomem 1 FAKE_STATE="$T/state-nomem"
run c9-md5 1 CB_MD5=00000000000000000000000000000000
run c10-nopat 1 COPYBENCH_GAME_PAT=
grep -E '^(C	all|E)' "$T/c1-pass/out.tsv"
ssh -o IgnoreUnknown=UseKeychain g5 "ls -d '$G5HOME/osx360-build/altivec/copybench/dry-wd' 2>&1" | grep -q 'No such' && echo "the work folder is gone"
ls "$T"/*/copybench.ppc 2>/dev/null && echo "FAIL: a binary left" || echo "no binary left in the output folders"
