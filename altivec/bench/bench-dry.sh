#!/bin/bash
# bench-dry.sh: bench-run.sh xbox behind a fake ssh that sends "xbox" to the G5 and answers the state
# command with an Xbox-like state from a file; the benchmark runs in its quick form (-q, one repetition).
# Nothing reaches the Xbox: the fake ssh refuses any call without the host "xbox".
#   bench-dry.sh SCRATCH_DIR
set -u
here=$(cd "$(dirname "$0")" && pwd)
T=${1:?usage: bench-dry.sh SCRATCH_DIR}
rm -rf "$T"; mkdir -p "$T/bin"
G5HOME=$(ssh -o IgnoreUnknown=UseKeychain g5 'echo $HOME')

state() {   # kernel_task %, other %, free pages
  cat <<EOF
Mon Dec 14 21:00:00 CET 2026
21:00  up 4:02, 2 users, load averages: 0.40 0.45 0.50
hw.ncpu: 3
hw.availcpu: 3
hw.cpufrequency: 3200000000
Mach Virtual Memory Statistics: (page size of 4096 bytes)
Pages free:                    $3.
Pages active:                  40000.
Pages inactive:                10000.
Pages wired down:              13000.
"Translation faults":        1000000.
  %CPU COMMAND
 $1 kernel_task
 $2 /System/Library/Frameworks/ApplicationServices.framework/Frameworks/CoreGraphics.framework/Resources/WindowServer
  0.5 /usr/sbin/sshd
  0.1 /sbin/launchd
  0.0 /usr/sbin/syslogd
  0.0 /usr/sbin/mDNSResponder
  0.0 /usr/sbin/notifyd
EOF
}
state 30.0 3.0 30000 > "$T/state-ok"
state 30.0 25.0 30000 > "$T/state-busy"
state 2.0 1.0 10000 > "$T/state-nomem"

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
  *"vm_stat | head -6; ps -Ao"*) cat "$FAKE_STATE"; exit 0 ;;
esac
exec /usr/bin/ssh "${args[@]}"
EOF
cat > "$T/bin/health-pass" <<'EOF'
#!/bin/bash
echo "stub health: $*" >> "$FAKE_LOG"; for a; do out=$a; done; echo "HEALTH PASS" > "$out"
EOF
chmod +x "$T/bin/"*
printf 'thread=altivec\n' > "$T/holder-altivec"
printf 'thread=gpu\n' > "$T/holder-gpu"

run() {   # name, expected exit, then VAR=value pairs
  local name=$1 want=$2; shift 2
  export FAKE_LOG=$T/$name.ssh.log; : > "$FAKE_LOG"
  env DRY=1 SSH="$T/bin/ssh" WD="$G5HOME/osx360-build/altivec/bench/dry-wd" HEALTH="$T/bin/health-pass" \
      HOLDER_FILE="$T/holder-altivec" FAKE_STATE="$T/state-ok" SB_ARGS="-t 3 -r 1 -q" "$@" \
      "$here/bench-run.sh" xbox "$T/$name" > /dev/null 2>&1
  local rc=$?
  echo "$name: exit $rc (want $want), ssh calls $(wc -l < "$FAKE_LOG"), copy: $(grep -c 'cat >' "$FAKE_LOG"), last: $(tail -1 "$T/$name/run.log")"
  [ "$rc" = "$want" ] || echo "$name: FAIL"
}
run b1-pass 0
run b2-holder 1 HOLDER_FILE="$T/holder-gpu"
run b3-saver 1 FAKE_PROC=ScreenSaverEngine
run b4-quake 1 FAKE_PROC=Quake3
run b5-busy 1 FAKE_STATE="$T/state-busy"
run b6-nomem 1 FAKE_STATE="$T/state-nomem"
grep '^[SCZ]' "$T/b1-pass/out.tsv"
ssh -o IgnoreUnknown=UseKeychain g5 "ls -d '$G5HOME/osx360-build/altivec/bench/dry-wd' 2>&1" | grep -q 'No such' && echo "the work folder is gone"
ls "$T"/*/scalarbench.ppc 2>/dev/null && echo "FAIL: a binary left" || echo "no binary left in the output folders"
