#!/bin/bash
# run-dry-run.sh WORKDIR (platform, 2026-12-27): ondisk-run.sh behind a fake ssh and scp that run on this PC in a
#   fake Xbox home, with the fake volume of run-dry.sh. Cases: clean (PASS), changed (FAIL), noclaim (exit 3, no
#   Xbox call), a wrong copy (exit 2, nothing run).
set -u; K=$(cd "$(dirname "$0")" && pwd); RUN=$K/../ondisk-run.sh; W=${1:?usage: run-dry-run.sh WORKDIR (new)}
[ -e "$W" ] && { echo "$W exists"; exit 2; }
bash "$K/run-dry.sh" "$W/vol" > /dev/null || { echo "the volume kit failed"; exit 2; }
mkdir -p "$W/bin" "$W/fakebin" "$W/home"; V=$W/vol
cat > "$W/bin/ssh" <<'EOF'
#!/bin/bash
echo "ssh $*" >> "$DRYW/calls.log"
while [ $# -gt 0 ]; do case $1 in -o) shift 2;; -n) shift;; xbox) shift; break;; *) shift;; esac; done
cd "$DRYW/home" && HOME="$DRYW/home" PATH="$DRYW/fakebin:$PATH" bash -c "$*"
EOF
cat > "$W/bin/scp" <<'EOF'
#!/bin/bash
echo "scp $*" >> "$DRYW/calls.log"
a=(); while [ $# -gt 0 ]; do case $1 in -o) shift 2;; -q|-O) shift;; *) a+=("$1"); shift;; esac; done
d=${a[1]#xbox:}; [ -n "${DRYBADCOPY:-}" ] && { echo junk > "$DRYW/home/$d"; exit 0; }; cp "${a[0]}" "$DRYW/home/$d"
EOF
printf '#!/bin/sh\n[ "$1" = -q ] && shift; md5sum < "$1" | cut -c1-32\n' > "$W/fakebin/md5"
printf '#!/bin/sh\necho "Filesystem 512-blocks Used Available Capacity Mounted on"\necho "/dev/disk9s1 100 50 50 50%% /"\n' > "$W/fakebin/df"
printf '#!/bin/sh\nfor a in "$@"; do [ "$a" = /dev/rdisk9s1 ] && a="$DRYVOL"; set -- "$@" "$a"; shift; done; exec "$@"\n' > "$W/fakebin/sudo"
printf '#!/bin/sh\n[ "$1" = status ] && { if [ -n "${DRYNOCLAIM:-}" ]; then echo free; else printf "held:\\n  thread=platform\\n"; fi; }\nexit 0\n' > "$W/desk.sh"
chmod +x "$W"/bin/* "$W"/fakebin/* "$W/desk.sh"
om=$(md5sum < "$V/orig" | cut -c1-32); sz=$(stat -c %s "$V/orig")
ok=0; bad=0; chk() { if eval "$2"; then echo "ok   $1"; ok=$((ok+1)); else echo "FAIL $1"; bad=$((bad+1)); fi; }
one() { # CASE VOLFILE [env...]
  local c=$1 vf=$2; shift 2
  env "$@" DRYW="$W" DRYVOL="$V/$vf" ONDISK_MAP="$V/map.txt" PATH="$W/bin:$PATH" DESK="$W/desk.sh" FILE="$V/cache" G5MD5=$om SIZE=$sz PAGES=8 ORIGP0=0 ORIGDCBZ=6 \
    bash "$RUN" "$W/out-$c" > "$W/$c.txt" 2>&1; echo $? > "$W/$c.rc"; }
: > "$W/calls.log"; one clean vol
chk "clean: exit 0 and RESULT PASS" '[ "$(cat $W/clean.rc)" = 0 ] && grep -q "RESULT ONDISK PASS" $W/clean.txt'
chk "clean: R1 R2 R3 PASS" 'grep -q "R1 PASS .* R2 PASS .* R3 PASS" $W/clean.txt'
one changed vol-changed
chk "changed: exit 1 and 2 words on the disk" '[ "$(cat $W/changed.rc)" = 1 ] && grep -q "RESULT ONDISK FAIL: 2 rewritten words" $W/changed.txt'
n0=$(wc -l < "$W/calls.log"); one noclaim vol DRYNOCLAIM=1
chk "noclaim: exit 3, no Xbox call" '[ "$(cat $W/noclaim.rc)" = 3 ] && [ "$(wc -l < $W/calls.log)" = "$n0" ]'
one badcopy vol DRYBADCOPY=1
chk "a wrong copy: exit 2, nothing run" '[ "$(cat $W/badcopy.rc)" = 2 ] && ! grep -q "^ONDISK" $W/out-badcopy/ondisk.txt 2>/dev/null && grep -q "nothing run" $W/badcopy.txt'
echo "DRY $( [ $bad = 0 ] && echo PASS || echo FAIL ): $ok ok, $bad failed"; [ $bad = 0 ]
