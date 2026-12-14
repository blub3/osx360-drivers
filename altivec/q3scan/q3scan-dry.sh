#!/bin/bash
# q3scan-dry.sh: q3scan-run.sh behind a fake ssh that sends "xbox" to the G5, on a test tree there
# (tt/Game X: a planted program, a fat one, a PEF, two "key" files with mode 000, a pk3, a link).
# Five cases; nothing reaches the Xbox: the fake ssh refuses any call without the host "xbox", and
# rewrites it to "g5"; the health check is a stub.
#   q3scan-dry.sh SCRATCH_DIR
set -u
here=$(cd "$(dirname "$0")" && pwd)
T=${1:?usage: q3scan-dry.sh SCRATCH_DIR}
rm -rf "$T"; mkdir -p "$T/bin"
G5HOME=$(ssh -o IgnoreUnknown=UseKeychain g5 'echo $HOME')
G5D=$G5HOME/osx360-build/altivec/q3scan

cat > "$T/bin/ssh" <<'EOF'
#!/bin/bash
echo "$*" >> "$FAKE_LOG"
args=(); seen=0
for a in "$@"; do
  if [ $seen = 0 ] && [ "$a" = xbox ]; then args+=(g5); seen=1; else args+=("$a"); fi
done
[ $seen = 1 ] || { echo "fake ssh: refused, no host xbox: $*" >&2; exit 255; }
if [ -n "${FAKE_QUAKE:-}" ] && [[ "$*" == *"ps -axc"* ]]; then printf 'WindowServer\nQuake3\n'; exit 0; fi
exec /usr/bin/ssh "${args[@]}"
EOF
cat > "$T/bin/health-pass" <<'EOF'
#!/bin/bash
echo "stub health: $*" >> "$FAKE_LOG"; for a; do out=$a; done; echo "HEALTH PASS" > "$out"
EOF
cat > "$T/bin/health-fail" <<'EOF'
#!/bin/bash
for a; do out=$a; done; echo "HEALTH FAIL: stub" > "$out"; exit 1
EOF
chmod +x "$T/bin/"*
printf 'thread=altivec\nquiet=no\n' > "$T/holder-altivec"
printf 'thread=gpu\nquiet=no\n' > "$T/holder-gpu"

run() {   # name, expected exit, then VAR=value pairs
  local name=$1 want=$2; shift 2
  export FAKE_LOG=$T/$name.ssh.log; : > "$FAKE_LOG"
  env DRY=1 SSH="$T/bin/ssh" GAME="$G5D/tt/Game X" WD="$G5D/dry-wd" HEALTH="$T/bin/health-pass" \
      HOLDER_FILE="$T/holder-altivec" "$@" "$here/q3scan-run.sh" "$T/$name" > /dev/null 2>&1
  local rc=$?
  echo "$name: exit $rc (want $want), ssh calls $(wc -l < "$FAKE_LOG"), last: $(tail -1 "$T/$name/run.log")"
  [ "$rc" = "$want" ] || echo "$name: FAIL"
}
run d1-pass 0
run d2-holder 1 HOLDER_FILE="$T/holder-gpu"
run d3-quake 1 FAKE_QUAKE=1
run d4-nogame 1 GAME="$G5D/tt/none"
run d5-health 1 HEALTH="$T/bin/health-fail"
ssh -o IgnoreUnknown=UseKeychain g5 "cat '$G5D/tt.out'" | grep -v '^Z' > "$T/tt.ref"
grep -v '^Z' "$T/d1-pass/out.tsv" | cmp - "$T/tt.ref" && echo "d1: out.tsv equals the direct run on the G5"
ssh -o IgnoreUnknown=UseKeychain g5 "ls -d '$G5D/dry-wd' 2>&1" | grep -q 'No such' && echo "d1..d5: the work folder is gone"
for n in d2-holder d3-quake d4-nogame; do
  grep -q "cat >" "$T/$n.ssh.log" && echo "$n: FAIL, a copy happened" || echo "$n: no copy"
done
[ -s "$T/d2-holder.ssh.log" ] && echo "d2: FAIL, ssh was called" || echo "d2: no ssh call"
ls "$T"/*/q3scan.ppc 2>/dev/null && echo "FAIL: a binary left" || echo "no binary left in the output folders"
